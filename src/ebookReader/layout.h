#ifndef EBOOK_LAYOUT_H__
#define EBOOK_LAYOUT_H__

// The text of a part cut into lines and pages. It does not draw, nor know
// fonts: who uses it says how wide a letter is and how large a picture.

#include "book.h"

typedef struct {
    int width, height;      // of the page
    int size;               // of the letters
    float space;            // from a line to the next, times the size
    bool justify, indent;   // the first line of a paragraph a little inside
    float (*letter)(uint32_t u, int style, int size);
    bool (*picture)(const char *name, int *w, int *h); // NULL or false: left out
} LayLook;

typedef struct {
    int para, at, len; // of the text
    int x, y, height;  // on its page; y of the top
    int size;
    float w;           // of the letters, spaces included
    bool last;         // of its paragraph: not made wider
} LayLine;

typedef struct {
    LayLine *lines;
    int n, room;
    int *pages; // the first line of each
    int pages_n, pages_room;
} Layout;

static void lay_free(Layout *l)
{
    free(l->lines);
    free(l->pages);
    memset(l, 0, sizeof(*l));
}

static uint32_t lay_letter(const char *s, int *n)
{
    const unsigned char *p = (const unsigned char *)s;
    const int len = *p < 0x80 ? 1 : *p >= 0xC2 && *p < 0xE0 ? 2 : *p >= 0xE0 && *p < 0xF0 ? 3 : *p >= 0xF0 && *p < 0xF5 ? 4 : 0;
    uint32_t u = len == 1 ? *p : len ? *p & (0x3F >> (len - 1)) : 0xFFFD;
    for (int i = 1; i < len; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            *n = 1;
            return 0xFFFD;
        }
        u = u << 6 | (p[i] & 0x3F);
    }
    *n = len ? len : 1;
    return u;
}

// Chinese, Japanese, Korean: a line may end after any letter
static bool lay_is_asian(uint32_t u)
{
    return (u >= 0x2E80 && u <= 0x9FFF) || (u >= 0xAC00 && u <= 0xD7A3) || (u >= 0xF900 && u <= 0xFAFF) || (u >= 0xFF00 && u <= 0xFFEF) || (u >= 0x20000 && u <= 0x3FFFD);
}

static bool lay_ends(uint32_t u) // these stay with the letter before
{
    return u == 0x3001 || u == 0x3002 || u == 0xFF0C || u == 0xFF0E || u == 0xFF01 || u == 0xFF1F || u == 0x300D || u == 0x300F || u == 0xFF09 || u == 0x30FC;
}

static int lay_run(const BkText *t, int at) // the style in use there
{
    int low = 0, high = t->runs_n;
    while (low < high) {
        const int mid = (low + high) / 2;
        if (t->runs[mid].at <= at)
            low = mid + 1;
        else
            high = mid;
    }
    return low - 1;
}

static LayLine *lay_line(Layout *l)
{
    if (!bk_grow((void **)&l->lines, &l->room, l->n + 1, sizeof(LayLine)))
        return NULL;
    memset(&l->lines[l->n], 0, sizeof(LayLine));
    return &l->lines[l->n++];
}

static int lay_size(const BkPara *p, int size)
{
    static const int more[7] = {100, 145, 130, 118, 110, 105, 100};
    return p->kind == BK_HEAD ? size * more[p->level < 7 ? p->level : 0] / 100 : p->kind == BK_PRE ? size * 85 / 100 : size;
}

static void lay_out(Layout *l, const BkText *t, const LayLook *k)
{
    memset(l, 0, sizeof(*l));
    // The room each line wants above it, in y for now
    for (int i = 0; i < t->paras_n; i++) {
        const BkPara *p = &t->paras[i];
        const int size = lay_size(p, k->size), high = size * (p->kind == BK_PRE ? 1.3f : p->kind == BK_HEAD ? 1.3f : k->space) + 0.5f;
        const bool first = i == 0;
        int gap = p->space && !first ? k->size * 0.7f : 0;
        if (p->kind == BK_HEAD && !first)
            gap = t->paras[i - 1].kind == BK_HEAD ? k->size * 0.3f : k->size * 1.4f;
        if (p->kind == BK_IMAGE) {
            char name[500];
            int w = 0, h = 0;
            snprintf(name, sizeof(name), "%.*s", p->len, t->text + p->at);
            if (!k->picture || !k->picture(name, &w, &h) || w < 1 || h < 1)
                continue;
            float by = 1;
            if (w > k->width)
                by = (float)k->width / w;
            if (h * by > k->height)
                by = (float)k->height / h;
            // Small ones as large as twice, not lost in the page
            else if (w * 2 <= k->width * 0.6f && h * 2 <= k->height * 0.6f && w > 40)
                by = 2;
            LayLine *n = lay_line(l);
            if (!n)
                return;
            n->para = i;
            n->at = p->at;
            n->len = p->len;
            n->w = w * by;
            n->height = h * by + 0.5f;
            n->height = n->height < 1 ? 1 : n->height;
            n->x = (k->width - n->w) / 2;
            n->y = first ? 0 : k->size / 2;
            n->last = true;
            continue;
        }
        if (p->kind == BK_RULE) {
            LayLine *n = lay_line(l);
            if (!n)
                return;
            *n = (LayLine){.para = i, .at = p->at, .x = k->width / 3, .w = k->width / 3, .height = high, .size = size, .last = true};
            continue;
        }
        const int in = p->kind == BK_QUOTE ? k->size * 1.4f : p->kind == BK_ITEM ? k->size * (p->level > 1 ? 0.9f * (p->level - 1) : 0) : 0;
        const int hang = p->kind == BK_ITEM ? k->size : 0; // under the text, not under the dot
        const int width = k->width - in - (p->kind == BK_QUOTE ? k->size : 0);
        int at = p->at, run = lay_run(t, p->at);
        const int end = p->at + p->len;
        bool start = true;
        // A paragraph after another one, not after a heading or a space
        const bool inside = k->indent && p->kind == BK_TEXT && p->align == BK_JUSTIFY && !gap && i && t->paras[i - 1].kind == BK_TEXT;
        do {
            const int left = start ? (inside ? k->size * 1.3f : 0) : hang;
            float w = 0, w_cut = 0;
            int cut = -1, next = at, i2 = at;
            while (i2 < end) {
                int n;
                const uint32_t u = lay_letter(t->text + i2, &n);
                while (run + 1 < t->runs_n && t->runs[run + 1].at <= i2)
                    run++;
                const float a = k->letter(u, run >= 0 ? t->runs[run].style : 0, size);
                if (u == ' ' && p->kind != BK_PRE) {
                    cut = i2; // the line may end before a space, which is lost
                    w_cut = w;
                    next = i2 + n;
                }
                else if (w + a > width - left && i2 > at) {
                    if (cut < 0) { // one word longer than the line
                        cut = next = i2;
                        w_cut = w;
                    }
                    break;
                }
                w += a;
                i2 += n;
                int n2;
                const uint32_t after = i2 < end ? lay_letter(t->text + i2, &n2) : ' ';
                if ((u == '-' && i2 - n > at) || u == 0x2014 || u == 0x2010 || u == '/' || ((lay_is_asian(u) || lay_is_asian(after)) && !lay_ends(after)))
                    if (after != ' ' && w <= width - left) {
                        cut = next = i2;
                        w_cut = w;
                    }
            }
            LayLine *n = lay_line(l);
            if (!n)
                return;
            n->para = i;
            n->at = at;
            n->last = i2 >= end;
            n->len = (n->last ? end : cut) - at;
            n->w = n->last ? w : w_cut;
            n->size = size;
            n->height = high;
            n->x = in + left;
            if (p->align == BK_CENTER)
                n->x = in + (width - n->w) / 2;
            else if (p->align == BK_RIGHT)
                n->x = in + width - n->w;
            n->y = start ? gap : 0;
            at = n->last ? end : next;
            start = false;
            run = lay_run(t, at);
        } while (at < end);
    }

    // Lines into pages
    int y = 0;
    for (int i = 0; i < l->n; i++) {
        LayLine *n = &l->lines[i];
        const int gap = n->y;
        int from = l->pages_n ? l->pages[l->pages_n - 1] : -1;
        if (t->paras[n->para].kind == BK_RULE && (from < 0 || i + 1 == l->n || y + gap + n->height > k->height)) {
            // Between two pages, or before and after all: there is nothing
            // to divide
            n->y = y;
            n->height = 0;
            if (from >= 0)
                continue;
        }
        if (from < 0 || y + gap + n->height > k->height) {
            int start = i;
            // A heading does not stay alone at the bottom
            while (from >= 0 && start - 1 > from && t->paras[l->lines[start - 1].para].kind == BK_HEAD)
                start--;
            // unless the two do not fit in a page together
            if (start < i && l->lines[i - 1].y + l->lines[i - 1].height - l->lines[start].y + gap + n->height > k->height)
                start = i;
            if (!bk_grow((void **)&l->pages, &l->pages_room, l->pages_n + 1, sizeof(int)))
                return;
            l->pages[l->pages_n++] = start;
            y = 0;
            const int up = start < i ? l->lines[start].y : 0;
            for (int m = start; m < i; m++) { // the headings brought along
                l->lines[m].y -= up;
                y = l->lines[m].y + l->lines[m].height;
            }
            n->y = start == i ? 0 : y + gap;
        }
        else
            n->y = y + gap;
        y = n->y + n->height;
    }
    if (!l->pages_n && bk_grow((void **)&l->pages, &l->pages_room, 1, sizeof(int)))
        l->pages[l->pages_n++] = 0;
}

static int lay_page_end(const Layout *l, int page) // one after its last line
{
    return page + 1 < l->pages_n ? l->pages[page + 1] : l->n;
}

// The page where a byte of the text is
static int lay_page_of(const Layout *l, int at)
{
    int page = 0;
    while (page + 1 < l->pages_n && l->lines[l->pages[page + 1]].at <= at)
        page++;
    return page;
}

static int lay_page_at(const Layout *l, int page) // the first byte in it
{
    return l->n && page < l->pages_n ? l->lines[l->pages[page]].at : 0;
}

#endif // EBOOK_LAYOUT_H__
