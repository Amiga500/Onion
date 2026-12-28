#ifndef EBOOK_MARKUP_H__
#define EBOOK_MARKUP_H__

// XML and HTML a piece at a time: a tag, or the text up to the next one.
// Nothing is refused: what is wrong is taken as text, or skipped.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

typedef struct {
    const char *at, *end;
} Markup;

enum { MK_END, MK_TEXT, MK_OPEN, MK_CLOSE };

typedef struct {
    int kind;
    bool alone;          // <br/>
    char name[24];       // small letters, without "opf:"
    const char *from;    // text, or the inside of the tag after its name
    size_t len;
    bool raw;            // CDATA: no &amp; in it
} Piece;

static size_t mk_utf8(uint32_t u, char *s)
{
    if (u == 0 || u > 0x10FFFF || (u >= 0xD800 && u < 0xE000))
        u = 0xFFFD;
    if (u < 0x80) {
        s[0] = u;
        return 1;
    }
    if (u < 0x800) {
        s[0] = 0xC0 | u >> 6;
        s[1] = 0x80 | (u & 0x3F);
        return 2;
    }
    if (u < 0x10000) {
        s[0] = 0xE0 | u >> 12;
        s[1] = 0x80 | (u >> 6 & 0x3F);
        s[2] = 0x80 | (u & 0x3F);
        return 3;
    }
    s[0] = 0xF0 | u >> 18;
    s[1] = 0x80 | (u >> 12 & 0x3F);
    s[2] = 0x80 | (u >> 6 & 0x3F);
    s[3] = 0x80 | (u & 0x3F);
    return 4;
}

// "&eacute;" at s: its letter in out, the bytes read as the result. 0: it is
// an & and no more.
static size_t mk_entity(const char *s, const char *end, char *out, size_t *n)
{
    static const struct {
        const char *name;
        uint16_t u;
    } names[] = {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", 0xA0}, {"shy", 0xAD}, {"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026}, {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"sbquo", 0x201A}, {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"bdquo", 0x201E}, {"laquo", 0xAB}, {"raquo", 0xBB}, {"bull", 0x2022}, {"middot", 0xB7}, {"deg", 0xB0}, {"copy", 0xA9}, {"reg", 0xAE}, {"trade", 0x2122}, {"euro", 0x20AC}, {"pound", 0xA3}, {"sect", 0xA7}, {"para", 0xB6}, {"dagger", 0x2020}, {"times", 0xD7}, {"frac12", 0xBD}, {"frac14", 0xBC}, {"frac34", 0xBE}, {"iexcl", 0xA1}, {"iquest", 0xBF}, {"szlig", 0xDF}, {"OElig", 0x152}, {"oelig", 0x153}, {"thinsp", 0x2009}, {"ensp", 0x2002}, {"emsp", 0x2003}, {"zwnj", 0x200C}, {"zwj", 0x200D},
                 {"AElig", 0xC6}, {"aelig", 0xE6}, {"Oslash", 0xD8}, {"oslash", 0xF8}, {"Aring", 0xC5}, {"aring", 0xE5}, {"ETH", 0xD0}, {"eth", 0xF0}, {"THORN", 0xDE}, {"thorn", 0xFE}, {"Ccedil", 0xC7}, {"ccedil", 0xE7}, {"Ntilde", 0xD1}, {"ntilde", 0xF1}, {"Atilde", 0xC3}, {"atilde", 0xE3}, {"Otilde", 0xD5}, {"otilde", 0xF5}, {"Yacute", 0xDD}, {"yacute", 0xFD}, {"yuml", 0xFF}};
    const char *p = s + 1;
    while (p < end && p - s < 12 && *p != ';' && *p != ' ' && *p != '&' && *p != '<')
        p++;
    if (p >= end || *p != ';' || p == s + 1)
        return 0;
    const size_t len = p - s - 1;
    if (s[1] == '#') {
        char number[12] = "";
        memcpy(number, s + 2, len - 1);
        char *stop;
        const bool hex = number[0] == 'x' || number[0] == 'X';
        unsigned long u = strtoul(number + hex, &stop, hex ? 16 : 10);
        if (*stop || !number[hex])
            return 0;
        // Windows' own signs, written with their old numbers
        static const uint16_t windows[32] = {0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F, 0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178};
        if (u >= 0x80 && u < 0xA0)
            u = windows[u - 0x80];
        *n = mk_utf8(u > 0x10FFFF ? 0xFFFD : u, out);
        return len + 2;
    }
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); i++)
        if (strlen(names[i].name) == len && !memcmp(names[i].name, s + 1, len)) {
            *n = mk_utf8(names[i].u, out);
            return len + 2;
        }
    // The vowels: a letter and "grave", "acute", "circ", "uml"
    static const char vowels[] = "AEIOUaeiou";
    static const uint8_t first[] = {0xC0, 0xC8, 0xCC, 0xD2, 0xD9, 0xE0, 0xE8, 0xEC, 0xF2, 0xF9};
    static const char *const signs[] = {"grave", "acute", "circ", "uml"};
    const char *v = strchr(vowels, s[1]);
    for (int i = 0; v && *v && i < 4; i++)
        if (strlen(signs[i]) == len - 1 && !memcmp(signs[i], s + 2, len - 1)) {
            const int k = v - vowels;
            // A and O have a tilde between the third and the last
            *n = mk_utf8(first[k] + i + (i == 3 && (k % 5 == 0 || k % 5 == 3)), out);
            return len + 2;
        }
    return 0;
}

// len bytes with their entities read; always closed by a zero
static size_t mk_plain(const char *s, size_t len, char *out, size_t room)
{
    const char *end = s + len;
    size_t n = 0;
    while (s < end && n + 5 < room) {
        size_t letters = 0, used = *s == '&' ? mk_entity(s, end, out + n, &letters) : 0;
        if (used) {
            s += used;
            n += letters;
        }
        else
            out[n++] = *s++;
    }
    while (n && (out[n - 1] & 0xC0) == 0x80 && s < end && (*s & 0xC0) == 0x80)
        n--; // no room for the whole letter
    out[n] = 0;
    return n;
}

static const char *mk_look(const char *s, const char *end, const char *what)
{
    const size_t n = strlen(what);
    for (; s + n <= end && (s = memchr(s, *what, end - s - n + 1)); s++)
        if (!memcmp(s, what, n))
            return s;
    return NULL;
}

static bool mk_name_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ':' || c == '-' || c == '_' || c == '.' || (c & 0x80);
}

static int mk_next(Markup *m, Piece *p)
{
    memset(p, 0, sizeof(*p));
    while (m->at < m->end) {
        const char *s = m->at, *end = m->end;
        if (*s != '<') {
            const char *next = memchr(s, '<', end - s);
            p->from = s;
            p->len = (next ? next : end) - s;
            m->at = s + p->len;
            return p->kind = MK_TEXT;
        }
        if (end - s >= 4 && !memcmp(s, "<!--", 4)) {
            const char *close = mk_look(s + 4, end, "-->");
            m->at = close ? close + 3 : end;
            continue;
        }
        if (end - s >= 9 && !memcmp(s, "<![CDATA[", 9)) {
            const char *close = mk_look(s + 9, end, "]]>");
            p->from = s + 9;
            p->len = (close ? close : end) - p->from;
            p->raw = true;
            m->at = close ? close + 3 : end;
            return p->kind = MK_TEXT;
        }
        if (end - s >= 2 && (s[1] == '!' || s[1] == '?')) {
            // <!DOCTYPE ... [ ... ]>
            int deep = 0;
            for (s += 2; s < end && (*s != '>' || deep); s++)
                deep += *s == '[' ? 1 : *s == ']' && deep ? -1 : 0;
            m->at = s < end ? s + 1 : end;
            continue;
        }
        const bool closing = end - s >= 2 && s[1] == '/';
        const char *name = s + 1 + closing;
        if (name >= end || !mk_name_letter(*name)) { // "a < b"
            p->from = s;
            p->len = 1;
            m->at = s + 1;
            return p->kind = MK_TEXT;
        }
        const char *after = name;
        while (after < end && mk_name_letter(*after))
            after++;
        for (const char *c = name; c < after; c++)
            if (*c == ':')
                name = c + 1;
        size_t n = after - name;
        n = n < sizeof(p->name) ? n : sizeof(p->name) - 1;
        for (size_t i = 0; i < n; i++)
            p->name[i] = name[i] >= 'A' && name[i] <= 'Z' ? name[i] + 32 : name[i];
        char quote = 0;
        for (s = after; s < end && (quote || *s != '>'); s++) {
            if (quote ? *s == quote : *s == '"' || *s == '\'')
                quote = quote ? 0 : *s;
        }
        if (s >= end && quote) { // a quote never closed: the first >
            for (s = after; s < end && *s != '>'; s++)
                ;
        }
        p->from = after;
        p->len = s - after;
        p->alone = p->len && p->from[p->len - 1] == '/';
        m->at = s < end ? s + 1 : end;
        return p->kind = closing ? MK_CLOSE : MK_OPEN;
    }
    return p->kind = MK_END;
}

// The value of an attribute of a tag, its entities read. The name as it is
// written, or after a "xlink:".
static bool mk_attr(const Piece *p, const char *name, char *out, size_t room)
{
    const char *s = p->from, *end = s + p->len;
    const size_t want = strlen(name);
    out[0] = 0;
    while (s < end) {
        while (s < end && !mk_name_letter(*s))
            s++;
        const char *n = s;
        while (s < end && mk_name_letter(*s))
            s++;
        size_t len = s - n;
        const char *colon = memchr(n, ':', len);
        const bool this_one = (len == want && !strncasecmp(n, name, want)) || (colon && (size_t)(n + len - colon - 1) == want && !strncasecmp(colon + 1, name, want));
        while (s < end && (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t'))
            s++;
        if (s >= end || *s != '=')
            continue;
        for (s++; s < end && (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t');)
            s++;
        const char *v = s;
        if (s < end && (*s == '"' || *s == '\'')) {
            const char *close = memchr(s + 1, *s, end - s - 1);
            v = s + 1;
            s = close ? close : end;
        }
        else
            while (s < end && *s != ' ' && *s != '\n' && *s != '\t' && *s != '\r')
                s++;
        if (this_one) {
            mk_plain(v, s - v, out, room);
            return true;
        }
        if (s < end)
            s++;
    }
    return false;
}

#endif // EBOOK_MARKUP_H__
