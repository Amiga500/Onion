#ifndef EBOOK_BOOK_H__
#define EBOOK_BOOK_H__

// A book: title, author, cover, chapters, and the text of one part at a time
// (a file of the epub, a piece of a long .txt). A place in a book is the part
// and a byte of its text, so it stays right with any letter size.

#include <ctype.h>

#include "markup.h"
#include "zip.h"

#define BK_BOLD 1
#define BK_ITALIC 2
#define BK_CODE 4

enum { BK_TEXT, BK_HEAD, BK_QUOTE, BK_ITEM, BK_PRE, BK_RULE, BK_IMAGE };
enum { BK_JUSTIFY, BK_CENTER, BK_RIGHT };

typedef struct {
    int at, len;
    uint8_t kind, align, level; // level: of a heading (1-6), or of a list
    bool space;                 // some room before it
} BkPara;

typedef struct {
    int at;
    uint8_t style; // from here on
} BkRun;

typedef struct {
    int at, name; // name: in names
} BkMark;

typedef struct {
    char *text;
    int len, room;
    BkPara *paras;
    int paras_n, paras_room;
    BkRun *runs;
    int runs_n, runs_room;
    BkMark *marks;
    int marks_n, marks_room;
    char *names;
    int names_len, names_room;
} BkText;

typedef struct {
    char *title;
    char *place; // "text/ch1.html#c2" as in the archive, or NULL
    int part, at; // at: -1 until its part is read
    int level;
} BkChapter;

typedef struct {
    char *file;    // in the archive; NULL for a piece of a plain text
    int zip;       // its number there
    long from, len; // of a plain text; of an epub, len is the size
} BkPart;

enum { BK_EPUB, BK_TXT, BK_MARKDOWN, BK_HTML };

typedef struct {
    int kind;
    char title[200], author[200];
    Zip zip;
    char *opf; // its list of files, in the archive
    char *plain; // the whole of a .txt, in UTF-8
    long plain_len;
    BkPart *parts;
    int parts_n;
    BkChapter *chapters;
    int chapters_n;
    int cover; // in the archive, or -1
    struct BkStyle *styles;
    int styles_n;
} Book;

// ---- Text being put together ----

static bool bk_grow(void **p, int *room, int need, size_t each)
{
    if (need <= *room)
        return true;
    int to = *room ? *room : 64;
    while (to < need)
        to *= 2;
    void *more = realloc(*p, (size_t)to * each);
    if (!more)
        return false;
    *p = more;
    *room = to;
    return true;
}

static void bk_text_free(BkText *t)
{
    free(t->text);
    free(t->paras);
    free(t->runs);
    free(t->marks);
    free(t->names);
    memset(t, 0, sizeof(*t));
}

static void bk_add(BkText *t, const char *s, int n)
{
    if (!bk_grow((void **)&t->text, &t->room, t->len + n + 1, 1))
        return;
    memcpy(t->text + t->len, s, n);
    t->len += n;
    t->text[t->len] = 0;
}

static void bk_style(BkText *t, uint8_t style)
{
    if (t->runs_n && t->runs[t->runs_n - 1].at == t->len) {
        t->runs[t->runs_n - 1].style = style;
        return;
    }
    if ((t->runs_n ? t->runs[t->runs_n - 1].style : 0) == style || !bk_grow((void **)&t->runs, &t->runs_room, t->runs_n + 1, sizeof(BkRun)))
        return;
    t->runs[t->runs_n++] = (BkRun){t->len, style};
}

static void bk_mark(BkText *t, const char *name)
{
    const int n = strlen(name) + 1;
    if (n < 2 || !bk_grow((void **)&t->marks, &t->marks_room, t->marks_n + 1, sizeof(BkMark)) || !bk_grow((void **)&t->names, &t->names_room, t->names_len + n, 1))
        return;
    t->marks[t->marks_n++] = (BkMark){t->len, t->names_len};
    memcpy(t->names + t->names_len, name, n);
    t->names_len += n;
}

static int bk_mark_at(const BkText *t, const char *name)
{
    for (int i = 0; i < t->marks_n; i++)
        if (!strcmp(t->names + t->marks[i].name, name))
            return t->marks[i].at;
    return -1;
}

// ---- Styles: the few a page of a book needs ----

#define BKS_BOLD 1
#define BKS_ITALIC 2
#define BKS_CENTER 4
#define BKS_RIGHT 8
#define BKS_HIDDEN 16
#define BKS_PLAIN 32   // font-weight: normal
#define BKS_UPRIGHT 64 // font-style: normal
#define BKS_LEFT 128
#define BK_STYLES 4000

struct BkStyle {
    char tag[12], name[40]; // of a class; "" any
    uint8_t does;
};

static const char *bk_word(const char *s, const char *end, const char *word)
{
    const size_t n = strlen(word);
    for (; s + n <= end; s++)
        if (!strncasecmp(s, word, n))
            return s;
    return NULL;
}

// "font-style: italic; text-align: center"
static uint8_t bk_declared(const char *s, const char *end)
{
    uint8_t does = 0;
    while (s < end) {
        const char *next = memchr(s, ';', end - s);
        next = next ? next : end;
        const char *colon = memchr(s, ':', next - s);
        if (colon) {
            if (bk_word(s, colon, "font-style"))
                does |= bk_word(colon, next, "italic") || bk_word(colon, next, "oblique") ? BKS_ITALIC : BKS_UPRIGHT;
            else if (bk_word(s, colon, "font-weight"))
                does |= bk_word(colon, next, "bold") || bk_word(colon, next, "700") || bk_word(colon, next, "800") || bk_word(colon, next, "900") ? BKS_BOLD : BKS_PLAIN;
            else if (bk_word(s, colon, "text-align"))
                does |= bk_word(colon, next, "center") ? BKS_CENTER : bk_word(colon, next, "right") ? BKS_RIGHT : BKS_LEFT;
            else if (bk_word(s, colon, "display") && bk_word(colon, next, "none"))
                does |= BKS_HIDDEN;
        }
        s = next + 1;
    }
    return does;
}

static void bk_read_css(Book *b, const char *s, size_t len)
{
    const char *end = s + len;
    while (s < end) {
        const char *open = memchr(s, '{', end - s);
        if (!open)
            return;
        const char *note = mk_look(s, open, "/*");
        if (note) { // a comment, perhaps with a { in it
            const char *close = mk_look(note + 2, end, "*/");
            if (!close)
                return;
            if (close > open) {
                s = close + 2;
                continue;
            }
            s = close + 2;
        }
        const char *close = memchr(open, '}', end - open);
        if (!close)
            return;
        for (const char *p = s; p < open; p++) // after "@charset ...;", or the } of a @media
            if (*p == ';' || *p == '}')
                s = p + 1;
        if (memchr(s, '@', open - s)) { // @media: what is inside is read alone
            s = open + 1;
            continue;
        }
        const uint8_t does = bk_declared(open + 1, close);
        for (const char *p = s; does && p < open;) {
            const char *stop = memchr(p, ',', open - p);
            stop = stop ? stop : open;
            while (p < stop && isspace((unsigned char)*p))
                p++;
            const char *last = stop;
            while (last > p && isspace((unsigned char)last[-1]))
                last--;
            struct BkStyle one = {.does = does};
            const char *dot = memchr(p, '.', last - p);
            const size_t tag = (dot ? dot : last) - p, name = dot ? last - dot - 1 : 0;
            bool simple = tag < sizeof(one.tag) && name < sizeof(one.name) && tag + name > 0;
            for (const char *c = p; c < last; c++) // "p.a b", "a:hover": not these
                simple = simple && (isalnum((unsigned char)*c) || *c == '-' || *c == '_' || c == dot);
            if (simple && b->styles_n < BK_STYLES) {
                if (b->styles_n % 64 == 0) {
                    struct BkStyle *more = realloc(b->styles, sizeof(*more) * (b->styles_n + 64));
                    if (!more)
                        return;
                    b->styles = more;
                }
                for (size_t i = 0; i < tag; i++)
                    one.tag[i] = tolower((unsigned char)p[i]);
                memcpy(one.name, dot ? dot + 1 : "", name);
                b->styles[b->styles_n++] = one;
            }
            p = stop + 1;
        }
        s = close + 1;
    }
}

static uint8_t bk_over(uint8_t was, uint8_t does)
{
    if (does & (BKS_BOLD | BKS_PLAIN))
        was &= ~(BKS_BOLD | BKS_PLAIN);
    if (does & (BKS_ITALIC | BKS_UPRIGHT))
        was &= ~(BKS_ITALIC | BKS_UPRIGHT);
    if (does & (BKS_CENTER | BKS_RIGHT | BKS_LEFT))
        was &= ~(BKS_CENTER | BKS_RIGHT | BKS_LEFT);
    return was | does;
}

static uint8_t bk_looks(const Book *b, const Piece *p)
{
    char names[256], s[256];
    uint8_t does = 0;
    if (!p->len)
        names[0] = 0;
    else
        mk_attr(p, "class", names, sizeof(names));
    for (int named = 0; named < 2; named++) // the tag alone first, then the class
        for (int i = 0; i < b->styles_n; i++) {
            const struct BkStyle *k = &b->styles[i];
            if ((k->name[0] != 0) != named || (k->tag[0] && strcmp(k->tag, p->name)))
                continue;
            const size_t n = strlen(k->name);
            bool has = !named;
            for (const char *at = names; !has && (at = strstr(at, k->name)); at++)
                has = (at == names || at[-1] == ' ') && (at[n] == 0 || at[n] == ' ');
            if (has)
                does = bk_over(does, k->does);
        }
    if (p->len && mk_attr(p, "style", s, sizeof(s)))
        does = bk_over(does, bk_declared(s, s + strlen(s)));
    if (p->len && mk_attr(p, "align", s, sizeof(s)))
        does = bk_over(does, !strcasecmp(s, "center") ? BKS_CENTER : !strcasecmp(s, "right") ? BKS_RIGHT : 0);
    return does;
}

// ---- A page of HTML to text ----

#define BK_DEEP 64

typedef struct {
    char tag[12];
    uint8_t style, align, kind, level;
    bool hidden, block;
} BkOpen;

typedef struct {
    BkText *t;
    const char *folder;
    BkOpen open[BK_DEEP];
    int deep, lost; // lost: opened too deep to be kept
    bool para, blank, gap;
    int number[8];
} BkMaker;

static void bk_end_para(BkMaker *m)
{
    BkText *t = m->t;
    if (!m->para)
        return;
    BkPara *p = &t->paras[t->paras_n - 1];
    if (p->kind != BK_PRE)
        while (t->len > p->at && t->text[t->len - 1] == ' ')
            t->text[--t->len] = 0;
    p->len = t->len - p->at;
    if (!p->len && p->kind != BK_RULE)
        t->paras_n--;
    else
        bk_add(t, "\n", 1);
    m->para = m->blank = false;
}

static void bk_start_para(BkMaker *m)
{
    BkText *t = m->t;
    const BkOpen *o = &m->open[m->deep];
    if (m->para || !bk_grow((void **)&t->paras, &t->paras_room, t->paras_n + 1, sizeof(BkPara)))
        return;
    t->paras[t->paras_n++] = (BkPara){t->len, 0, o->kind, o->align, o->level, m->gap};
    m->para = true;
    m->gap = m->blank = false;
}

static void bk_put_text(BkMaker *m, const char *s, size_t len, bool raw)
{
    const BkOpen *o = &m->open[m->deep];
    const char *end = s + len;
    char out[8];
    while (s < end) {
        size_t n = 1, used = !raw && *s == '&' ? mk_entity(s, end, out, &n) : 0;
        if (!used) {
            if (*s == '\xC2' && s + 1 < end && s[1] == '\xAD') { // where a word may be cut
                s += 2;
                continue;
            }
            out[0] = *s;
            used = n = 1;
        }
        s += used;
        if (n == 1 && (unsigned char)out[0] < 33) {
            if (o->kind == BK_PRE) { // as it is written, the spaces too
                if (!m->para && out[0] != '\n' && out[0] != '\r')
                    bk_start_para(m);
                if (!m->para)
                    m->gap = true;
                else if (out[0] == '\n')
                    bk_end_para(m);
                else if (out[0] != '\r')
                    bk_add(m->t, out[0] == '\t' ? "    " : " ", out[0] == '\t' ? 4 : 1);
            }
            else
                m->blank = m->para;
            continue;
        }
        if (n == 2 && out[0] == '\xC2' && out[1] == '\xAD') // the same, as &shy;
            continue;
        if (!m->para)
            bk_start_para(m);
        if (m->blank)
            bk_add(m->t, " ", 1);
        m->blank = false;
        bk_style(m->t, o->style);
        bk_add(m->t, out, n);
    }
}

static bool bk_is(const char *name, const char *list) // " p div "
{
    char s[28];
    snprintf(s, sizeof(s), " %s ", name);
    return strstr(list, s) != NULL;
}

// "../images/a%20b.jpg" as seen from the folder of a file
static void bk_path(const char *folder, const char *href, char *out, size_t room)
{
    char s[600];
    size_t n = 0;
    snprintf(s, sizeof(s), "%s%s", href[0] == '/' ? "" : folder, href[0] == '/' ? href + 1 : href);
    for (char *p = s; *p && *p != '#' && n + 1 < room;) {
        if (p[0] == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
            const char hex[3] = {p[1], p[2], 0};
            out[n++] = strtol(hex, NULL, 16);
            p += 3;
        }
        else
            out[n++] = *p++;
    }
    out[n] = 0;
    for (char *up; (up = strstr(out, "../"));) { // "a/b/../c"
        char *before = up;
        if (before > out)
            before--;
        while (before > out && before[-1] != '/')
            before--;
        memmove(before, up + 3, strlen(up + 3) + 1);
    }
    for (char *here; (here = strstr(out, "./")) && (here == out || here[-1] == '/');)
        memmove(here, here + 2, strlen(here + 2) + 1);
}

static void bk_from_html(const Book *b, const char *s, size_t len, const char *folder, BkText *t)
{
    static const char blocks[] = " p div h1 h2 h3 h4 h5 h6 li ul ol dl dt dd blockquote pre section article aside header footer nav figure figcaption table tr center address main hgroup body html caption form fieldset ";
    static const char alone[] = " br hr img image meta link input col wbr base area source ";
    static const char skipped[] = " head script style title template math object audio video rp rt noscript iframe ";
    BkMaker *m = calloc(1, sizeof(*m));
    Markup k = {s, s + len};
    Piece p;
    if (!m)
        return;
    m->t = t;
    m->folder = folder;
    while (mk_next(&k, &p) != MK_END) {
        BkOpen *o = &m->open[m->deep];
        if (p.kind == MK_TEXT) {
            if (!o->hidden)
                bk_put_text(m, p.from, p.len, p.raw);
            continue;
        }
        if (p.kind == MK_CLOSE) {
            if (bk_is(p.name, alone))
                continue;
            if (m->lost) {
                m->lost--;
                continue;
            }
            int to = m->deep;
            while (to > 0 && strncmp(m->open[to].tag, p.name, sizeof(o->tag) - 1))
                to--;
            if (!to) { // never opened
                if (!strcmp(p.name, "p"))
                    bk_end_para(m);
                continue;
            }
            // </div> closes the <b> left open in it; </b> does not close a <div>
            bool over = false;
            for (int i = to + 1; i <= m->deep; i++)
                over = over || (m->open[i].block && !m->open[to].block);
            if (over)
                continue;
            bool block = false;
            for (int i = to; i <= m->deep; i++)
                block = block || m->open[i].block;
            if (block)
                bk_end_para(m);
            if (bk_is(p.name, " h1 h2 h3 h4 h5 h6 blockquote ul ol pre table figure "))
                m->gap = true;
            m->deep = to - 1;
            continue;
        }

        char id[128];
        if (!o->hidden && p.len && mk_attr(&p, "id", id, sizeof(id))) {
            bk_mark(t, id);
        }
        const bool block = bk_is(p.name, blocks);
        if (!o->hidden && block)
            bk_end_para(m);
        if (!strcmp(p.name, "br")) {
            if (!o->hidden) {
                if (m->para)
                    bk_end_para(m);
                else
                    m->gap = true;
            }
            continue;
        }
        if (!strcmp(p.name, "hr")) {
            if (!o->hidden) {
                bk_end_para(m);
                bk_start_para(m);
                if (m->para) {
                    t->paras[t->paras_n - 1].kind = BK_RULE;
                    bk_end_para(m);
                }
            }
            continue;
        }
        if (!strcmp(p.name, "img") || !strcmp(p.name, "image")) {
            char href[400], path[400];
            if (!o->hidden && (mk_attr(&p, "src", href, sizeof(href)) || mk_attr(&p, "href", href, sizeof(href))) && strncasecmp(href, "data:", 5) && strncasecmp(href, "http", 4)) {
                bk_path(folder, href, path, sizeof(path));
                bk_end_para(m);
                bk_start_para(m);
                if (m->para) {
                    t->paras[t->paras_n - 1].kind = BK_IMAGE;
                    bk_add(t, path, strlen(path));
                    bk_end_para(m);
                }
            }
            continue;
        }
        if (bk_is(p.name, alone) || p.alone)
            continue;
        if (m->deep == BK_DEEP - 1) {
            m->lost++;
            continue;
        }
        BkOpen n = *o;
        const uint8_t does = bk_looks(b, &p);
        snprintf(n.tag, sizeof(n.tag), "%.*s", (int)sizeof(n.tag) - 1, p.name);
        n.block = block;
        n.hidden = o->hidden || (does & BKS_HIDDEN) || bk_is(p.name, skipped);
        if (bk_is(p.name, " b strong th dt "))
            n.style |= BK_BOLD;
        if (bk_is(p.name, " i em cite var dfn "))
            n.style |= BK_ITALIC;
        if (bk_is(p.name, " code tt kbd samp pre "))
            n.style |= BK_CODE;
        if (p.name[0] == 'h' && p.name[1] >= '1' && p.name[1] <= '6' && !p.name[2]) {
            n.kind = BK_HEAD;
            n.level = p.name[1] - '0';
            n.style |= BK_BOLD;
            n.align = BK_CENTER;
            m->gap = true;
        }
        else if (!strcmp(p.name, "blockquote")) {
            n.kind = BK_QUOTE;
            m->gap = true;
        }
        else if (!strcmp(p.name, "pre")) {
            n.kind = BK_PRE;
            m->gap = true;
        }
        else if (bk_is(p.name, " ul ol ")) {
            n.level = o->kind == BK_ITEM && o->level < 7 ? o->level + 1 : 1;
            n.kind = BK_ITEM;
            m->number[n.level] = !strcmp(p.name, "ol") ? 1 : 0;
        }
        else if (!strcmp(p.name, "center"))
            n.align = BK_CENTER;
        if (does & BKS_BOLD)
            n.style |= BK_BOLD;
        if (does & BKS_PLAIN)
            n.style &= ~BK_BOLD;
        if (does & BKS_ITALIC)
            n.style |= BK_ITALIC;
        if (does & BKS_UPRIGHT)
            n.style &= ~BK_ITALIC;
        if (does & (BKS_CENTER | BKS_RIGHT | BKS_LEFT))
            n.align = does & BKS_CENTER ? BK_CENTER : does & BKS_RIGHT ? BK_RIGHT : BK_JUSTIFY;
        m->open[++m->deep] = n;
        if (!strcmp(p.name, "li") && !n.hidden) {
            char dot[16] = "\xE2\x80\xA2 ";
            const int level = n.level < 8 ? n.level : 7;
            if (m->number[level])
                snprintf(dot, sizeof(dot), "%d. ", m->number[level]++);
            bk_start_para(m);
            if (m->para) {
                t->paras[t->paras_n - 1].kind = BK_ITEM;
                bk_style(t, 0);
                bk_add(t, dot, strlen(dot));
            }
        }
        else if (bk_is(p.name, " td th ") && m->para)
            bk_add(t, "   ", 3);
    }
    bk_end_para(m);
    free(m);
}

// ---- Plain text ----

// The bytes of the UTF-8 letter at i, or minus the ones of a damaged one
static int bk_letter(const unsigned char *u, long i, long len)
{
    const int more = u[i] < 0x80 ? 0 : u[i] >= 0xC2 && u[i] < 0xE0 ? 1 : (u[i] & 0xF0) == 0xE0 ? 2 : u[i] >= 0xF0 && u[i] < 0xF5 ? 3 : -1;
    int k = 1;
    while (k <= more && i + k < len && (u[i + k] & 0xC0) == 0x80)
        k++;
    return more >= 0 && k > more ? k : -k;
}

// Not UTF-8: Windows' Western letters, as old .txt files have
static char *bk_to_utf8(char *s, long *len)
{
    const unsigned char *u = (const unsigned char *)s;
    if (*len >= 2 && ((u[0] == 0xFF && u[1] == 0xFE) || (u[0] == 0xFE && u[1] == 0xFF))) { // UTF-16
        const int low = u[0] == 0xFF ? 0 : 1;
        char *out = malloc(*len / 2 * 3 + 5);
        long n = 0;
        if (!out)
            return s;
        for (long i = 2; i + 1 < *len; i += 2) {
            uint32_t c = u[i + low] | u[i + 1 - low] << 8;
            if (c >= 0xD800 && c < 0xDC00 && i + 3 < *len) {
                const uint32_t d = u[i + 2 + low] | u[i + 3 - low] << 8;
                if (d >= 0xDC00 && d < 0xE000) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
                    i += 2;
                }
            }
            n += mk_utf8(c, out + n);
        }
        out[n] = 0;
        *len = n;
        free(s);
        return out;
    }
    if (*len >= 3 && !memcmp(s, "\xEF\xBB\xBF", 3)) {
        memmove(s, s + 3, *len - 2);
        *len -= 3;
    }
    long i, good = 0, wrong = 0;
    for (int k, at = 0; at < *len; at += abs(k)) {
        k = bk_letter(u, at, *len);
        good += k > 1;
        wrong += k < 0;
    }
    if (good >= wrong) { // a few damaged do not make it another alphabet
        for (int k, at = 0; wrong && at < *len; at += abs(k))
            if ((k = bk_letter(u, at, *len)) < 0)
                memset(s + at, '?', -k);
        return s;
    }
    char *out = malloc(*len * 3 + 1);
    long n = 0;
    if (!out)
        return s;
    for (i = 0; i < *len; i++) {
        char number[24];
        size_t w = 0;
        if (u[i] >= 0x80 && u[i] < 0xA0) { // the same table as &#150;
            snprintf(number, sizeof(number), "&#%d;", u[i]);
            mk_entity(number, number + strlen(number), out + n, &w);
            n += w;
        }
        else
            n += u[i] ? mk_utf8(u[i], out + n) : 0;
    }
    out[n] = 0;
    *len = n;
    free(s);
    return out;
}

static long bk_line(const char *s, long at, long len)
{
    const char *nl = memchr(s + at, '\n', len - at);
    return nl ? nl - s : len;
}

static bool bk_blank_line(const char *s, long from, long to)
{
    while (from < to && isspace((unsigned char)s[from]))
        from++;
    return from >= to;
}

static bool bk_is_chapter(const char *s, long len)
{
    static const char *const words[] = {"chapter ", "capitolo ", "chapitre ", "kapitel ", "cap\xC3\xADtulo ", "part ", "parte ", "prologue", "epilogue", "prologo", "epilogo", "introduction", "preface"};
    while (len && isspace((unsigned char)*s))
        s++, len--;
    for (size_t i = 0; len < 80 && i < sizeof(words) / sizeof(*words); i++) {
        const long n = strlen(words[i]);
        if (len >= n && !strncasecmp(s, words[i], n))
            return true;
    }
    return false;
}

// Lines of about the same length, cut by hand: they go on one after the
// other. Otherwise each line is a paragraph. Only the lines with another
// under them tell.
static bool bk_is_wrapped(const char *s, long len)
{
    long lines = 0, middle = 0;
    for (long at = 0; at < len && lines < 400;) {
        const long end = bk_line(s, at, len), next = end + 1;
        if (next < len && !bk_blank_line(s, at, end) && !bk_blank_line(s, next, bk_line(s, next, len))) {
            lines++;
            middle += end - at >= 40 && end - at <= 100;
        }
        at = next;
    }
    return lines > 2 && middle * 10 > lines * 6;
}

// [words](address) from at: where the words end, and after all of it; false
// for any other bracket
static bool bk_link(const char *s, long at, long end, long *words, long *after)
{
    int deep = 0;
    long i = at;
    for (; i < end; i++) {
        deep += s[i] == '[' ? 1 : s[i] == ']' ? -1 : 0;
        if (!deep)
            break;
    }
    if (i + 1 >= end || s[i + 1] != '(')
        return false;
    const long close = i++;
    for (; i < end; i++) {
        deep += s[i] == '(' ? 1 : s[i] == ')' ? -1 : 0;
        if (!deep) {
            *words = close;
            *after = i + 1;
            return true;
        }
    }
    return false;
}

static void bk_from_plain(const char *s, long len, bool markdown, bool wrapped, BkText *t)
{
    BkMaker *m = calloc(1, sizeof(*m));
    bool code = false;
    if (!m)
        return;
    m->t = t;
    BkOpen *o = &m->open[0];
    for (long at = 0; at < len;) {
        long end = bk_line(s, at, len), from = at;
        const long next = end + 1;
        if (end > at && s[end - 1] == '\r')
            end--;
        o->kind = code ? BK_PRE : BK_TEXT;
        o->style = code ? BK_CODE : 0;
        o->align = BK_JUSTIFY;
        o->level = 0;
        if (markdown && end - at >= 3 && !strncmp(s + at, "```", 3)) {
            bk_end_para(m);
            code = !code;
        }
        else if (code) {
            bk_start_para(m);
            for (; from < end; from++)
                bk_style(t, BK_CODE), bk_add(t, s + from, 1);
            bk_end_para(m);
        }
        else if (bk_blank_line(s, at, end)) {
            bk_end_para(m);
            m->gap = true;
        }
        else {
            const bool chapter = !markdown && bk_is_chapter(s + at, end - at);
            int marks = 0;
            while (markdown && from + marks < end && s[from + marks] == '#')
                marks++;
            if (chapter || (marks && marks < 7 && s[from + marks] == ' ')) {
                bk_end_para(m);
                o->kind = BK_HEAD;
                o->level = chapter ? 2 : marks;
                o->style = BK_BOLD;
                o->align = BK_CENTER;
                m->gap = true;
                bk_put_text(m, s + from + marks, end - from - marks, true);
                bk_end_para(m);
                m->gap = true;
            }
            else {
                while (from < end && isspace((unsigned char)s[from]))
                    from++;
                long number = from;
                while (markdown && number < end && number < from + 4 && isdigit((unsigned char)s[number]))
                    number++;
                const bool numbered = number > from && number + 2 < end && strchr(".)", s[number]) && s[number + 1] == ' ';
                const bool item = numbered || (markdown && end - from > 2 && strchr("-*+", s[from]) && s[from + 1] == ' ');
                const bool quote = markdown && s[from] == '>';
                bool rule = markdown && end - from >= 3;
                for (long i = from; rule && i < end; i++)
                    rule = s[i] == s[from] && strchr("-*_", s[i]);
                if (item || quote || rule || !wrapped)
                    bk_end_para(m);
                if (rule) {
                    bk_start_para(m);
                    if (m->para)
                        t->paras[t->paras_n - 1].kind = BK_RULE;
                    bk_end_para(m);
                    at = next;
                    continue;
                }
                if (item) {
                    o->kind = BK_ITEM;
                    o->level = 1;
                    bk_start_para(m);
                    if (numbered)
                        bk_add(t, s + from, number + 2 - from);
                    else
                        bk_add(t, "\xE2\x80\xA2 ", 4);
                    from = numbered ? number + 2 : from + 2;
                }
                if (quote) {
                    o->kind = BK_QUOTE;
                    from++;
                }
                if (m->para)
                    m->blank = !item;
                if (!markdown)
                    bk_put_text(m, s + from, end - from, true);
                else {
                    long words = -1, after = 0;
                    for (long i = from; i < end;) { // **bold**, *italic*, `code`, [a link](to)
                        if (i == words) {
                            i = after;
                            words = -1;
                            continue;
                        }
                        const bool picture = s[i] == '!' && i + 1 < end && s[i + 1] == '[';
                        if (words < 0 && (s[i] == '[' || picture) && bk_link(s, i + picture, end, &words, &after)) {
                            i += 1 + picture;
                            continue;
                        }
                        const bool two = i + 1 < end && s[i] == s[i + 1];
                        const unsigned char before = i > from ? s[i - 1] : ' ', after = i + 1 + two < end ? s[i + 1 + two] : ' ';
                        const bool sign = (s[i] == '*' || s[i] == '_') && !(isalnum(before) && isalnum(after)) && !(isspace(before) && isspace(after));
                        if (sign)
                            o->style ^= two ? BK_BOLD : BK_ITALIC, i += 1 + two;
                        else if (s[i] == '`')
                            o->style ^= BK_CODE, i++;
                        else {
                            const bool escaped = s[i] == '\\' && i + 1 < end && ispunct((unsigned char)s[i + 1]);
                            bk_put_text(m, s + i + escaped, 1, true);
                            i += 1 + escaped;
                        }
                    }
                }
                if (!wrapped)
                    bk_end_para(m);
            }
        }
        at = next;
    }
    bk_end_para(m);
    free(m);
}

// ---- The book ----

static void book_close(Book *b)
{
    zip_close(&b->zip);
    free(b->opf);
    free(b->plain);
    for (int i = 0; i < b->parts_n; i++)
        free(b->parts[i].file);
    for (int i = 0; i < b->chapters_n; i++) {
        free(b->chapters[i].title);
        free(b->chapters[i].place);
    }
    free(b->parts);
    free(b->chapters);
    free(b->styles);
    memset(b, 0, sizeof(*b));
}

static void bk_folder(const char *path, char *out, size_t room)
{
    const char *slash = strrchr(path, '/');
    snprintf(out, room, "%.*s", slash ? (int)(slash - path + 1) : 0, path);
}

static bool bk_new_part(Book *b, const char *file, int zip, long from, long len)
{
    if (b->parts_n % 32 == 0) {
        BkPart *more = realloc(b->parts, sizeof(*more) * (b->parts_n + 32));
        if (!more)
            return false;
        b->parts = more;
    }
    b->parts[b->parts_n++] = (BkPart){file ? strdup(file) : NULL, zip, from, len};
    return true;
}

static void bk_new_chapter(Book *b, const char *title, const char *place, int part, int at, int level)
{
    char s[200];
    size_t n = 0;
    for (const char *p = title; *p && n + 1 < sizeof(s); p++) { // on one line
        const bool blank = (unsigned char)*p < 33;
        if (!blank || (n && s[n - 1] != ' '))
            s[n++] = blank ? ' ' : *p;
    }
    while (n && (s[n - 1] == ' ' || (s[n - 1] & 0xC0) == 0x80) && title[n])
        n--;
    while (n && s[n - 1] == ' ')
        n--;
    s[n] = 0;
    if (!n || part < 0 || part >= b->parts_n || b->chapters_n >= 5000)
        return;
    if (b->chapters_n % 32 == 0) {
        BkChapter *more = realloc(b->chapters, sizeof(*more) * (b->chapters_n + 32));
        if (!more)
            return;
        b->chapters = more;
    }
    b->chapters[b->chapters_n++] = (BkChapter){strdup(s), place ? strdup(place) : NULL, part, at, level};
}

static int bk_part_of(const Book *b, const char *file)
{
    for (int i = 0; i < b->parts_n; i++)
        if (b->parts[i].file && !strcmp(b->parts[i].file, file))
            return i;
    return -1;
}

typedef struct {
    char id[100], href[400], type[60], props[60];
} BkItem;

// The text between a tag and its closing one
static void bk_inside(Markup *k, const char *name, char *out, size_t room)
{
    Piece p;
    size_t n = strlen(out);
    while (mk_next(k, &p) != MK_END && !(p.kind == MK_CLOSE && !strcmp(p.name, name)))
        if (p.kind == MK_TEXT && n + 1 < room) {
            if (p.raw)
                n += snprintf(out + n, room - n, "%.*s", (int)p.len, p.from);
            else
                n += mk_plain(p.from, p.len, out + n, room - n);
            n = n < room ? n : room - 1;
        }
}

static void bk_toc_entry(Book *b, const char *folder, const char *title, const char *href, int level)
{
    char path[500];
    bk_path(folder, href, path, sizeof(path));
    const char *hash = strchr(href, '#');
    bk_new_chapter(b, title, hash && hash[1] ? hash + 1 : NULL, bk_part_of(b, path), hash && hash[1] ? -1 : 0, level);
}

static void bk_read_ncx(Book *b, const char *s, size_t len, const char *folder)
{
    Markup k = {s, s + len};
    Piece p;
    char title[300] = "";
    int level = 0;
    while (mk_next(&k, &p) != MK_END) {
        if (!strcmp(p.name, "navpoint")) {
            level += p.kind == MK_OPEN ? 1 : -1;
            title[0] = 0;
        }
        else if (p.kind == MK_OPEN && level > 0 && !strcmp(p.name, "text")) {
            title[0] = 0;
            bk_inside(&k, "text", title, sizeof(title));
        }
        else if (p.kind == MK_OPEN && level > 0 && !strcmp(p.name, "content")) {
            char href[400];
            if (mk_attr(&p, "src", href, sizeof(href)))
                bk_toc_entry(b, folder, title, href, level - 1);
        }
    }
}

static void bk_read_nav(Book *b, const char *s, size_t len, const char *folder)
{
    Markup k = {s, s + len};
    Piece p;
    bool in = false;
    int level = 0;
    while (mk_next(&k, &p) != MK_END) {
        char v[400];
        if (!strcmp(p.name, "nav")) {
            in = p.kind == MK_OPEN && mk_attr(&p, "type", v, sizeof(v)) && !strcmp(v, "toc");
            level = 0;
        }
        else if (in && !strcmp(p.name, "ol"))
            level += p.kind == MK_OPEN ? 1 : -1;
        else if (in && p.kind == MK_OPEN && !strcmp(p.name, "a") && mk_attr(&p, "href", v, sizeof(v))) {
            char title[300] = "";
            bk_inside(&k, "a", title, sizeof(title));
            bk_toc_entry(b, folder, title, v, level > 0 ? level - 1 : 0);
        }
    }
}

// A chapter that only the shop's own program can read. Fonts alone are often
// changed the same way, in free books too: those do not matter.
static bool bk_locked(Book *b)
{
    char href[400], file[500];
    size_t len;
    Piece p;
    bool locked = false;
    char *s = zip_get(&b->zip, zip_find(&b->zip, "META-INF/encryption.xml"), &len);
    if (!s)
        return false;
    Markup k = {s, s + len};
    while (!locked && mk_next(&k, &p) != MK_END) {
        if (p.kind != MK_OPEN || strcmp(p.name, "cipherreference") || !mk_attr(&p, "uri", href, sizeof(href)))
            continue;
        bk_path("", href, file, sizeof(file));
        const int zip = zip_find(&b->zip, file);
        for (int i = 0; zip >= 0 && i < b->parts_n && !locked; i++)
            locked = b->parts[i].zip == zip;
    }
    free(s);
    return locked;
}

static bool bk_open_epub(Book *b, const char *path)
{
    char opf[400] = "", folder[400], cover_id[100] = "", toc_id[100] = "", v[400], file[500];
    size_t len;
    Piece p;
    if (!zip_open(&b->zip, path))
        return false;
    char *s = zip_get(&b->zip, zip_find(&b->zip, "META-INF/container.xml"), &len);
    if (s) {
        Markup k = {s, s + len};
        while (!opf[0] && mk_next(&k, &p) != MK_END)
            if (p.kind == MK_OPEN && !strcmp(p.name, "rootfile"))
                mk_attr(&p, "full-path", opf, sizeof(opf));
        free(s);
    }
    for (int i = 0; i < b->zip.n && zip_find(&b->zip, opf) < 0; i++) { // no container: the first .opf
        const size_t n = strlen(b->zip.files[i].name);
        if (n > 4 && n < sizeof(opf) && !strcasecmp(b->zip.files[i].name + n - 4, ".opf"))
            strcpy(opf, b->zip.files[i].name);
    }
    if (!(s = zip_get(&b->zip, zip_find(&b->zip, opf), &len)))
        return false;
    b->opf = strdup(opf);
    bk_folder(opf, folder, sizeof(folder));

    BkItem *items = NULL;
    int n = 0, *spine = NULL, spine_n = 0;
    Markup k = {s, s + len};
    while (mk_next(&k, &p) != MK_END) {
        if (p.kind != MK_OPEN)
            continue;
        if (!strcmp(p.name, "title") && !b->title[0])
            bk_inside(&k, "title", b->title, sizeof(b->title));
        else if (!strcmp(p.name, "creator") && !b->author[0])
            bk_inside(&k, "creator", b->author, sizeof(b->author));
        else if (!strcmp(p.name, "meta") && mk_attr(&p, "name", v, sizeof(v)) && !strcmp(v, "cover"))
            mk_attr(&p, "content", cover_id, sizeof(cover_id));
        else if (!strcmp(p.name, "item") && n < ZIP_FILES) {
            if (n % 64 == 0) {
                BkItem *more = realloc(items, sizeof(*more) * (n + 64));
                if (!more)
                    break;
                items = more;
            }
            BkItem *it = &items[n++];
            mk_attr(&p, "id", it->id, sizeof(it->id));
            mk_attr(&p, "href", it->href, sizeof(it->href));
            mk_attr(&p, "media-type", it->type, sizeof(it->type));
            mk_attr(&p, "properties", it->props, sizeof(it->props));
        }
        else if (!strcmp(p.name, "spine"))
            mk_attr(&p, "toc", toc_id, sizeof(toc_id));
        else if (!strcmp(p.name, "itemref") && spine_n < ZIP_FILES && mk_attr(&p, "idref", v, sizeof(v))) {
            if (spine_n % 64 == 0) {
                int *more = realloc(spine, sizeof(*more) * (spine_n + 64));
                if (!more)
                    break;
                spine = more;
            }
            spine[spine_n] = -1;
            for (int i = 0; i < n && spine[spine_n] < 0; i++)
                if (!strcmp(items[i].id, v))
                    spine[spine_n] = i;
            spine_n++;
        }
    }
    free(s);
    // Every line of the spine is a part, also one that cannot be read: the
    // old reader's places count them so
    for (int i = 0; i < spine_n; i++) {
        int zip = -1;
        file[0] = 0;
        if (spine[i] >= 0) {
            bk_path(folder, items[spine[i]].href, file, sizeof(file));
            zip = zip_find(&b->zip, file);
        }
        bk_new_part(b, file, zip, 0, zip >= 0 ? b->zip.files[zip].size : 0);
    }
    b->cover = -1;
    for (int i = 0; i < n; i++) {
        bk_path(folder, items[i].href, file, sizeof(file));
        const bool image = !strncmp(items[i].type, "image/", 6);
        const int zip = zip_find(&b->zip, file);
        if (image && (strstr(items[i].props, "cover-image") || (cover_id[0] && !strcmp(items[i].id, cover_id))))
            b->cover = zip;
        else if (image && b->cover < 0 && bk_word(file, file + strlen(file), "cover"))
            b->cover = zip;
        if (!strcmp(items[i].type, "text/css") && (s = zip_get(&b->zip, zip, &len))) {
            bk_read_css(b, s, len);
            free(s);
        }
    }
    // The chapters: the list of an epub 3, else of an epub 2
    for (int pass = 0; pass < 2 && !b->chapters_n; pass++)
        for (int i = 0; i < n && !b->chapters_n; i++) {
            const bool nav = strstr(items[i].props, "nav") != NULL;
            const bool ncx = !strcmp(items[i].type, "application/x-dtbncx+xml") || (toc_id[0] && !strcmp(items[i].id, toc_id));
            if (pass ? !ncx : !nav)
                continue;
            char where[500];
            bk_path(folder, items[i].href, file, sizeof(file));
            bk_folder(file, where, sizeof(where));
            if ((s = zip_get(&b->zip, zip_find(&b->zip, file), &len))) {
                if (pass)
                    bk_read_ncx(b, s, len, where);
                else
                    bk_read_nav(b, s, len, where);
                free(s);
            }
        }
    free(items);
    free(spine);
    int readable = 0;
    for (int i = 0; i < b->parts_n; i++)
        readable += b->parts[i].zip >= 0;
    return readable > 0 && !bk_locked(b);
}

#define BK_PIECE 60000 // a .txt is read in pieces of about this size

static bool bk_open_plain(Book *b, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    rewind(f);
    char *s = len >= 0 && len <= (long)ZIP_MOST ? malloc(len + 1) : NULL;
    if (!s || fread(s, 1, len, f) != (size_t)len) {
        free(s);
        fclose(f);
        return false;
    }
    fclose(f);
    s[len] = 0;
    s = bk_to_utf8(s, &len);
    b->plain = s;
    b->plain_len = len;
    b->cover = -1;
    if (b->kind == BK_HTML) {
        const char *open = bk_word(s, s + len, "<title"), *from = open ? strchr(open, '>') : NULL, *to = from ? strchr(from, '<') : NULL;
        if (to)
            mk_plain(from + 1, to - from - 1, b->title, sizeof(b->title));
        return bk_new_part(b, NULL, -1, 0, len);
    }
    long from = 0;
    bool code = false;
    for (long at = 0; at < len;) {
        const long end = bk_line(s, at, len);
        code = code != (b->kind == BK_MARKDOWN && !strncmp(s + at, "```", 3));
        const bool head = !code && (b->kind == BK_MARKDOWN ? s[at] == '#' && (s[at + 1] == ' ' || s[at + 1] == '#') : bk_is_chapter(s + at, end - at));
        // A new piece at a chapter, or at an empty line of a long one
        if (at > from && ((head && at - from > 200) || (!code && at - from > BK_PIECE && bk_blank_line(s, at, end)) || at - from > BK_PIECE * 4)) {
            bk_new_part(b, NULL, -1, from, at - from);
            from = at;
        }
        if (head) {
            char title[200];
            long name = at;
            while (name < end && (s[name] == '#' || s[name] == ' '))
                name++;
            snprintf(title, sizeof(title), "%.*s", (int)(end - name < 199 ? end - name : 199), s + name);
            b->parts_n++; // the part being made, not there yet
            if (b->parts_n % 32 == 1) {
                BkPart *more = realloc(b->parts, sizeof(*more) * (b->parts_n + 32));
                if (more)
                    b->parts = more;
            }
            const int part = --b->parts_n;
            b->parts_n = part + 1;
            // Its place in the text: found when the part is read
            char place[24];
            snprintf(place, sizeof(place), "=%ld", at - from);
            bk_new_chapter(b, title, place, part, at == from ? 0 : -1, 0);
            b->parts_n = part;
        }
        at = end + 1;
    }
    if (from < len || !b->parts_n)
        bk_new_part(b, NULL, -1, from, len - from);
    return len > 0;
}

static int book_kind(const char *path) // -1: not one of ours
{
    static const struct {
        const char *end;
        int kind;
    } ends[] = {{".epub", BK_EPUB}, {".txt", BK_TXT}, {".md", BK_MARKDOWN}, {".markdown", BK_MARKDOWN}, {".html", BK_HTML}, {".htm", BK_HTML}, {".xhtml", BK_HTML}};
    const size_t n = strlen(path);
    for (size_t i = 0; i < sizeof(ends) / sizeof(*ends); i++)
        if (n > strlen(ends[i].end) && !strcasecmp(path + n - strlen(ends[i].end), ends[i].end))
            return ends[i].kind;
    return -1;
}

// A text cut at the size of its room: not in the middle of a letter
static void bk_cut_letter(char *s)
{
    size_t n = strlen(s), at = n;
    while (at && ((unsigned char)s[at - 1] & 0xC0) == 0x80)
        at--;
    if (!at || (unsigned char)s[at - 1] < 0xC0)
        return;
    const unsigned char c = s[at - 1];
    if (n - at < (c >= 0xF0 ? 3u : c >= 0xE0 ? 2u : 1u))
        s[at - 1] = 0;
}

static bool book_open(Book *b, const char *path)
{
    memset(b, 0, sizeof(*b));
    b->kind = book_kind(path);
    if (b->kind < 0 || !(b->kind == BK_EPUB ? bk_open_epub(b, path) : bk_open_plain(b, path))) {
        book_close(b);
        return false;
    }
    for (int i = 0; i < 2; i++) { // on one line, nothing around
        char *s = i ? b->author : b->title;
        size_t n = 0;
        for (const char *p = s; *p; p++)
            if ((unsigned char)*p >= 33 || (n && s[n - 1] != ' '))
                s[n++] = (unsigned char)*p < 33 ? ' ' : *p;
        while (n && s[n - 1] == ' ')
            n--;
        s[n] = 0;
    }
    if (!b->title[0]) { // the name of the file
        const char *slash = strrchr(path, '/');
        snprintf(b->title, sizeof(b->title), "%s", slash ? slash + 1 : path);
        char *dot = strrchr(b->title, '.');
        if (dot && dot != b->title) // a long name is cut before it
            *dot = 0;
        bk_cut_letter(b->title);
    }
    if (!b->chapters_n && b->parts_n > 1)
        for (int i = 0; i < b->parts_n; i++) {
            char s[32];
            snprintf(s, sizeof(s), "Part %d", i + 1);
            bk_new_chapter(b, s, NULL, i, 0, 0);
        }
    return true;
}

// The text of a part. Also puts in place the chapters that start in it.
static bool book_read(Book *b, int part, BkText *t)
{
    memset(t, 0, sizeof(*t));
    if (part < 0 || part >= b->parts_n)
        return false;
    const BkPart *p = &b->parts[part];
    if (b->kind == BK_EPUB) {
        char folder[500];
        size_t len;
        char *s = zip_get(&b->zip, p->zip, &len);
        if (s) {
            long n = len;
            bk_folder(p->file, folder, sizeof(folder));
            s = bk_to_utf8(s, &n);
            bk_from_html(b, s, n, folder, t);
            free(s);
        }
    }
    else if (b->kind == BK_HTML)
        bk_from_html(b, b->plain + p->from, p->len, "", t);
    else
        bk_from_plain(b->plain + p->from, p->len, b->kind == BK_MARKDOWN, b->kind == BK_MARKDOWN || bk_is_wrapped(b->plain, b->plain_len), t);
    bk_add(t, "", 0); // never NULL
    int heads = 0;
    for (int i = 0; i < b->chapters_n; i++) {
        BkChapter *c = &b->chapters[i];
        if (c->part != part || c->at >= 0)
            continue;
        if (b->kind == BK_EPUB)
            c->at = bk_mark_at(t, c->place);
        else // the headings of a plain text, one after the other
            for (int found = 0, k = 0; k < t->paras_n && c->at < 0; k++)
                if (t->paras[k].kind == BK_HEAD && found++ == heads + (i > 0 && b->chapters[i - 1].part == part && heads == 0))
                    c->at = t->paras[k].at;
        heads++;
        if (c->at < 0)
            c->at = 0;
    }
    return t->text != NULL;
}

// The last part with a letter or a picture in it. A small file is read to know:
// it can be a short last chapter, or only the frame of an empty page.
static int book_last_part(Book *b)
{
    int p = b->parts_n - 1;
    for (; p > 0 && b->parts[p].len <= 1500; p--) {
        BkText t;
        bool any = false;
        if (!book_read(b, p, &t))
            continue;
        for (int i = 0; i < t.paras_n && !any; i++) {
            any = t.paras[i].kind == BK_IMAGE;
            const char *c = t.text + t.paras[i].at, *end = c + t.paras[i].len;
            while (c < end && !any)
                if (end - c > 1 && !memcmp(c, "\xC2\xA0", 2)) // &nbsp;
                    c += 2;
                else
                    any = (unsigned char)*c++ > ' ';
        }
        bk_text_free(&t);
        if (any)
            break;
    }
    return p;
}

// How far in the whole book, 0 to 1
static float book_progress(const Book *b, int part, int at, int len)
{
    double all = 0, before = 0;
    for (int i = 0; i < b->parts_n; i++) {
        all += b->parts[i].len;
        before += i < part ? b->parts[i].len : 0;
    }
    if (all <= 0 || part >= b->parts_n)
        return 0;
    if (len > 0)
        before += (double)b->parts[part].len * at / len;
    return before / all;
}

// The other way round: the part a share of the whole book falls in, and how
// far in it, 0 to 1. Never the empty parts at its end.
static int book_part_at(const Book *b, float done, float *in)
{
    double all = 0, before = 0;
    int is = 0;
    *in = 0;
    for (int i = 0; i < b->parts_n; i++)
        all += b->parts[i].len;
    const double want = all * (done < 0 ? 0 : done > 1 ? 1 : done);
    for (int i = 0; i < b->parts_n; i++) {
        const double len = b->parts[i].len;
        if (len <= 0)
            continue;
        is = i;
        *in = (want - before) / len;
        if (want < before + len)
            break;
        before += len;
    }
    *in = *in < 0 ? 0 : *in > 1 ? 1 : *in;
    return is;
}

// The place where the old reader (PixelReader) left: the letters that are
// not spaces, counted one by one, and a picture as one
static int book_place_of_old(const BkText *t, uint32_t count)
{
    uint32_t n = 0;
    for (int i = 0; i < t->paras_n; i++) {
        const BkPara *p = &t->paras[i];
        if (p->kind == BK_IMAGE) {
            if (n >= count)
                return p->at;
            n++;
            continue;
        }
        int at = p->at;
        if (p->kind == BK_ITEM) // the dot or the number is ours
            while (at < p->at + p->len && t->text[at++] != ' ')
                ;
        for (; at < p->at + p->len; at++) {
            const unsigned char c = t->text[at];
            if (c < 33 || (c & 0xC0) == 0x80)
                continue;
            if (n++ >= count)
                return at;
        }
    }
    return 0;
}

#endif // EBOOK_BOOK_H__
