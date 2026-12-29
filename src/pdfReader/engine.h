#ifndef PDF_ENGINE_H__
#define PDF_ENGINE_H__

// The pages of a PDF as pictures, drawn on the side by robcodedev's Poppler
// (with its quick JPEG 2000): the keys never wait for a page. The ones drawn
// are kept, up to 8 and 20 MB, as in robcodedev's Green before; fewer when
// the console has little memory left.

#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../pdflight/libs.h"

// More calls than pdflight needs (libs.h)
typedef struct _PopplerIndexIter PopplerIndexIter;
typedef struct {
    double x1, y1, x2, y2; // from the bottom left corner
} PopplerRectangle;
typedef struct {
    int type, page_num;
    double left, bottom, right, top, zoom;
    char *named_dest;
    unsigned int changes;
} PopplerDest;
typedef struct {
    int type;
    char *title;
    PopplerDest *dest; // of the kind that goes to a page
} PopplerAction;
typedef struct GList {
    void *data;
    struct GList *next, *prev;
} GList;
#define POPPLER_ACTION_GOTO_DEST 2
#define POPPLER_DEST_NAMED 9
char *poppler_page_get_text(PopplerPage *page);
GList *poppler_page_find_text(PopplerPage *page, const char *text);
void poppler_rectangle_free(PopplerRectangle *r);
void g_list_free(GList *l);
PopplerIndexIter *poppler_index_iter_new(PopplerDocument *d);
PopplerIndexIter *poppler_index_iter_get_child(PopplerIndexIter *i);
PopplerAction *poppler_index_iter_get_action(PopplerIndexIter *i);
int poppler_index_iter_next(PopplerIndexIter *i);
void poppler_index_iter_free(PopplerIndexIter *i);
void poppler_action_free(PopplerAction *a);
PopplerDest *poppler_document_find_dest(PopplerDocument *d, const char *name);
void poppler_dest_free(PopplerDest *d);
cairo_surface_t *cairo_image_surface_create_for_data(unsigned char *data, int format, int width, int height, int stride);
void cairo_translate(cairo_t *cr, double tx, double ty);
void cairo_rotate(cairo_t *cr, double angle);

#define EN_KEPT 8
#define EN_BYTES (20 * 1024 * 1024) // at most
#define EN_LEAST (6 * 1024 * 1024)  // a page as wide as the screen, and the next
#ifndef EN_MEMINFO
#define EN_MEMINFO "/proc/meminfo"
#endif
#define EN_WANTS 12
#define EN_THUMBS 40
#define EN_THUMB_W 100
#define EN_THUMB_H 142

typedef struct {
    int page, turn; // turn: quarters
    float scale;    // points of the screen each of the page's
    int w, h;
    uint32_t *px;
    unsigned used;
} EnPicture;

typedef struct {
    int page, w, h; // -1: empty
    uint32_t *px;
    unsigned used;
} EnThumb;

typedef struct {
    int page, turn;
    float scale; // 0: a thumb
} EnWant;

typedef struct {
    float w, h; // 0: not read yet
} EnSize;

static struct {
    PopplerDocument *doc;
    PopplerDocument *words; // of the PDF a light copy was made from: the copy has no text and no chapters
    char source[1024];      // where that is, "" when doc is the PDF itself
    int pages;
    EnSize *size;
    EnPicture kept[EN_KEPT];
    EnThumb thumb[EN_THUMBS];
    EnWant want[EN_WANTS];
    int wants;
    size_t bytes; // for the pictures
    unsigned clock, fresh; // fresh: goes up with each picture made
    bool stop, busy;
    pthread_t thread;
    pthread_mutex_t data, poppler; // poppler: one at a time in it
    pthread_cond_t more;
} en = {.bytes = EN_BYTES, .data = PTHREAD_MUTEX_INITIALIZER, .poppler = PTHREAD_MUTEX_INITIALIZER, .more = PTHREAD_COND_INITIALIZER};

// How large a page is on the paper, turned; the first one's until it is
// read. The caller has en.data.
static EnSize en_size(int page, int turn)
{
    EnSize s = en.size[page].w > 0 ? en.size[page] : en.size[0];
    return turn & 1 ? (EnSize){s.h, s.w} : s;
}

static EnSize en_page(int page, int turn)
{
    pthread_mutex_lock(&en.data);
    const EnSize s = en_size(page, turn);
    pthread_mutex_unlock(&en.data);
    return s;
}

static size_t en_bytes(const EnPicture *p)
{
    return p->px ? (size_t)p->w * p->h * 4 : 0;
}

// One screen on (dir 1) or back (-1) on a page h high, seen from off through
// view, of which only shown is not under the bar: where to, with some lines of
// before left on the screen. -1: all of that page has been shown
static int en_screen(int off, int h, int view, int shown, int dir)
{
    const int most = h > view ? h - view : 0;
    if (dir > 0)
        return off + shown >= h ? -1 : off + shown - 40 < most ? off + shown - 40 : most;
    return off <= 0 ? -1 : off > view - 40 ? off - view + 40 : 0;
}

// A place on the page as it is, on the page turned. s: the page not turned.
static PopplerRectangle en_turned(PopplerRectangle r, int turn, EnSize s)
{
    for (; turn > 0; turn--) { // a quarter to the right each
        r = (PopplerRectangle){.x1 = s.h - r.y2, .y1 = r.x1, .x2 = s.h - r.y1, .y2 = r.x2};
        s = (EnSize){s.h, s.w};
    }
    return r;
}

static EnPicture *en_find(int page, int turn, float scale) // scale 0: any, the largest
{
    EnPicture *is = NULL;
    for (int i = 0; i < EN_KEPT; i++) {
        EnPicture *p = &en.kept[i];
        if (!p->px || p->page != page || p->turn != turn)
            continue;
        if (scale > 0 && fabsf(p->scale - scale) < 0.001f)
            return p;
        if (scale == 0 && (!is || p->scale > is->scale))
            is = p;
    }
    return is;
}

static EnThumb *en_thumb(int page)
{
    for (int i = 0; i < EN_THUMBS; i++)
        if (en.thumb[i].px && en.thumb[i].page == page)
            return &en.thumb[i];
    return NULL;
}

// A page drawn. The caller has en.poppler. NULL: no memory, or damaged
static uint32_t *en_draw(int page, int turn, float scale, int *w, int *h, EnSize *size)
{
    double pw = 0, ph = 0;
    PopplerPage *p = poppler_document_get_page(en.doc, page);
    if (!p)
        return NULL;
    poppler_page_get_size(p, &pw, &ph);
    if (!(pw >= 1 && ph >= 1 && pw < 100000 && ph < 100000)) {
        g_object_unref(p);
        return NULL;
    }
    *size = (EnSize){pw, ph};
    const double tw = turn & 1 ? ph : pw, th = turn & 1 ? pw : ph;
    if (scale == 0)
        scale = EN_THUMB_W / tw < EN_THUMB_H / th ? EN_THUMB_W / tw : EN_THUMB_H / th;
    *w = tw * scale + 0.5;
    *h = th * scale + 0.5;
    *w = *w < 1 ? 1 : *w;
    *h = *h < 1 ? 1 : *h;
    // cairo's own limit first: the product stays in 32 bits
    uint32_t *px = *w <= 32767 && *h <= 32767 && (size_t)*w * *h <= en.bytes / 4 ? malloc((size_t)*w * *h * 4) : NULL;
    if (px) {
        memset(px, 0xFF, (size_t)*w * *h * 4);
        cairo_surface_t *s = cairo_image_surface_create_for_data((unsigned char *)px, CAIRO_FORMAT_RGB24, *w, *h, *w * 4);
        cairo_t *cr = cairo_create(s);
        cairo_scale(cr, *w / tw, *h / th);
        if (turn == 1)
            cairo_translate(cr, tw, 0);
        else if (turn == 2)
            cairo_translate(cr, tw, th);
        else if (turn == 3)
            cairo_translate(cr, 0, th);
        if (turn)
            cairo_rotate(cr, turn * M_PI / 2);
        poppler_page_render(p, cr);
        cairo_destroy(cr);
        cairo_surface_finish(s);
        cairo_surface_destroy(s);
    }
    g_object_unref(p);
    return px;
}

static void en_keep_thumb(int page, int w, int h, uint32_t *px)
{
    EnThumb *to = en_thumb(page);
    for (int i = 0; i < EN_THUMBS && !to; i++)
        if (!en.thumb[i].px)
            to = &en.thumb[i];
    if (!to) {
        to = &en.thumb[0];
        for (int i = 1; i < EN_THUMBS; i++)
            if (en.thumb[i].used < to->used)
                to = &en.thumb[i];
    }
    free(to->px);
    *to = (EnThumb){page, w, h, px, ++en.clock};
}

// Each point of the small one the average of what it covers
static uint32_t *en_smaller(const uint32_t *from, int fw, int fh, int w, int h)
{
    uint32_t *to = malloc((size_t)w * h * 4);
    for (int y = 0; to && y < h; y++) {
        const int sy = (int64_t)y * fh / h, ey = (int64_t)(y + 1) * fh / h > sy ? (int64_t)(y + 1) * fh / h : sy + 1;
        for (int x = 0; x < w; x++) {
            const int sx = (int64_t)x * fw / w, ex = (int64_t)(x + 1) * fw / w > sx ? (int64_t)(x + 1) * fw / w : sx + 1;
            uint32_t r = 0, g = 0, b = 0;
            const uint32_t n = (ex - sx) * (ey - sy);
            for (int v = sy; v < ey; v++)
                for (int u = sx; u < ex; u++) {
                    const uint32_t p = from[(size_t)v * fw + u];
                    r += p >> 16 & 255;
                    g += p >> 8 & 255;
                    b += p & 255;
                }
            to[(size_t)y * w + x] = 0xFF000000u | r / n << 16 | g / n << 8 | b / n;
        }
    }
    return to;
}

static void *en_work(void *unused)
{
    (void)unused;
    pthread_mutex_lock(&en.data);
    while (!en.stop) {
        // The first one asked for that is not there
        EnWant w = {-1, 0, 0};
        int nth = 0;
        for (int i = 0; i < en.wants && w.page < 0; i++)
            if (en.want[i].scale > 0 ? !en_find(en.want[i].page, en.want[i].turn, en.want[i].scale) : !en_thumb(en.want[i].page)) {
                w = en.want[i];
                nth = i;
            }
        if (w.page < 0) {
            en.busy = false;
            pthread_cond_wait(&en.more, &en.data);
            continue;
        }
        en.busy = true;
        if (w.scale > 0) { // room for it first: the memory is little
            const EnSize s = en_size(w.page, w.turn);
            const float room = (s.w * w.scale + 1) * (s.h * w.scale + 1) * 4;
            const size_t need = room < 1e9f ? (size_t)room : 1000000000;
            bool fits;
            for (;;) {
                size_t all = need;
                EnPicture *old = NULL;
                int n = 0;
                for (int i = 0; i < EN_KEPT; i++) {
                    EnPicture *p = &en.kept[i];
                    bool wanted = false;
                    if (!p->px)
                        continue;
                    n++;
                    all += en_bytes(p);
                    // The page on the screen stays until its new one is
                    // there, and the ones asked for before this one stay
                    for (int k = 0; k <= nth; k++)
                        wanted = wanted || (en.want[k].page == p->page && en.want[k].turn == p->turn && (k == nth ? k == 0 : fabsf(en.want[k].scale - p->scale) < 0.001f));
                    if (!wanted && (!old || p->used < old->used))
                        old = p;
                }
                fits = all <= en.bytes && n < EN_KEPT;
                if (fits || !old)
                    break;
                free(old->px);
                old->px = NULL;
            }
            if (!fits && nth > 0) { // not beside those: left out, with the rest
                en.wants = nth;
                continue;
            }
        }
        pthread_mutex_unlock(&en.data);
        int pw = 0, ph = 0;
        pthread_mutex_lock(&en.poppler);
        EnSize size = {0, 0};
        uint32_t *px = en_draw(w.page, w.turn, w.scale, &pw, &ph, &size);
        pthread_mutex_unlock(&en.poppler);
        uint32_t *small = NULL;
        int tw = 0, th = 0;
        if (px && w.scale > 0 && !w.turn) { // its thumb at once, while it is here
            const float by = (float)EN_THUMB_W / pw < (float)EN_THUMB_H / ph ? (float)EN_THUMB_W / pw : (float)EN_THUMB_H / ph;
            tw = pw * by < 1 ? 1 : pw * by;
            th = ph * by < 1 ? 1 : ph * by;
            pthread_mutex_lock(&en.data);
            const bool there = en_thumb(w.page) != NULL;
            pthread_mutex_unlock(&en.data);
            if (!there)
                small = en_smaller(px, pw, ph, tw, th);
        }
        pthread_mutex_lock(&en.data);
        if (size.w > 0)
            en.size[w.page] = size;
        if (!px) { // not tried for ever
            EnPicture *less = w.scale > 0 ? en_find(w.page, w.turn, 0) : NULL;
            if (less) { // no memory for it larger: the one there, less sharp
                less->scale = w.scale;
                en.fresh++;
                continue;
            }
            pw = ph = 1; // cannot be drawn at all: a white one
            px = malloc(4);
            if (!px)
                break;
            *px = 0xFFFFFFFF;
        }
        if (w.scale == 0)
            en_keep_thumb(w.page, pw, ph, px);
        else {
            EnPicture *to = NULL;
            for (int i = 0; i < EN_KEPT && !to; i++)
                if (!en.kept[i].px)
                    to = &en.kept[i];
            if (!to)
                to = &en.kept[EN_KEPT - 1];
            // The same page at another size is no longer of use
            for (int i = 0; i < EN_KEPT; i++)
                if (en.kept[i].px && en.kept[i].page == w.page) {
                    free(en.kept[i].px);
                    en.kept[i].px = NULL;
                    to = &en.kept[i];
                }
            free(to->px);
            *to = (EnPicture){w.page, w.turn, w.scale, pw, ph, px, ++en.clock};
            if (small)
                en_keep_thumb(w.page, tw, th, small);
        }
        en.fresh++;
    }
    en.busy = false;
    pthread_mutex_unlock(&en.data);
    return NULL;
}

// What is wanted from now on, the first first. What was asked before and not
// begun is forgotten.
static void en_ask(const EnWant *w, int n)
{
    pthread_mutex_lock(&en.data);
    if (n)
        memcpy(en.want, w, n * sizeof(*w));
    en.wants = n;
    en.busy = n > 0; // until the thread has looked
    pthread_cond_signal(&en.more);
    pthread_mutex_unlock(&en.data);
}

// A third of what is free, between the two: next to MainUI, which waits for
// the manual to be closed, there can be 30 MB
static size_t en_room(void)
{
    char line[100];
    long kb = -1;
    FILE *f = fopen(EN_MEMINFO, "r");
    while (f && kb < 0 && fgets(line, sizeof(line), f))
        sscanf(line, "MemAvailable: %ld", &kb);
    if (f)
        fclose(f);
    if (kb < 0 || kb / 3 >= EN_BYTES / 1024)
        return EN_BYTES;
    return kb / 3 <= EN_LEAST / 1024 ? EN_LEAST : (size_t)kb / 3 * 1024;
}

static PopplerDocument *en_document(const char *path)
{
    char full[4096];
    if (!realpath(path, full))
        return NULL;
    char *uri = g_filename_to_uri(full, NULL, NULL);
    PopplerDocument *d = uri ? poppler_document_new_from_file(uri, NULL, NULL) : NULL;
    g_free(uri);
    return d;
}

// Where the words and the chapters are, opened when they are asked for. The
// caller has en.poppler.
static PopplerDocument *en_words(void)
{
    if (!en.words && en.source[0]) {
        en.words = en_document(en.source);
        if (en.words && poppler_document_get_n_pages(en.words) != en.pages) {
            g_object_unref(en.words);
            en.words = NULL;
        }
        en.source[0] = 0; // once
    }
    return en.words ? en.words : en.doc;
}

// source: the PDF that path is a light copy of, or NULL
static bool en_open(const char *path, const char *source)
{
    double w = 0, h = 0;
    if (!(en.doc = en_document(path)))
        return false;
    pdf_fonts();
    en.words = NULL;
    en.source[0] = 0;
    if (source && strlen(source) < sizeof(en.source))
        strcpy(en.source, source);
    en.pages = poppler_document_get_n_pages(en.doc);
    en.size = en.pages > 0 && en.pages < 100000 ? calloc(en.pages, sizeof(EnSize)) : NULL;
    PopplerPage *p = en.size ? poppler_document_get_page(en.doc, 0) : NULL;
    if (p) {
        poppler_page_get_size(p, &w, &h);
        g_object_unref(p);
    }
    if (en.size)
        en.size[0] = w >= 1 && h >= 1 ? (EnSize){w, h} : (EnSize){595, 842};
    en.stop = en.busy = false;
    en.wants = 0;
    en.bytes = en_room();
    if (en.size && pthread_create(&en.thread, NULL, en_work, NULL) == 0)
        return true;
    free(en.size);
    en.size = NULL;
    g_object_unref(en.doc);
    en.doc = NULL;
    return false;
}

static void en_close(void)
{
    if (!en.doc)
        return;
    pthread_mutex_lock(&en.data);
    en.stop = true;
    pthread_cond_signal(&en.more);
    pthread_mutex_unlock(&en.data);
    pthread_join(en.thread, NULL);
    for (int i = 0; i < EN_KEPT; i++)
        free(en.kept[i].px);
    for (int i = 0; i < EN_THUMBS; i++)
        free(en.thumb[i].px);
    memset(en.kept, 0, sizeof(en.kept));
    memset(en.thumb, 0, sizeof(en.thumb));
    free(en.size);
    en.size = NULL;
    if (en.words)
        g_object_unref(en.words);
    en.words = NULL;
    g_object_unref(en.doc);
    en.doc = NULL;
}

// ---- Chapters ----

typedef struct {
    char title[120];
    int page, level;
} EnChapter;

static void en_chapters_of(PopplerIndexIter *i, int level, EnChapter **list, int *n, int *room)
{
    do {
        PopplerAction *a = poppler_index_iter_get_action(i);
        if (a && a->type == POPPLER_ACTION_GOTO_DEST && a->dest && a->title && *n < 3000) {
            int page = a->dest->page_num;
            if (a->dest->type == POPPLER_DEST_NAMED && a->dest->named_dest) {
                PopplerDest *d = poppler_document_find_dest(en_words(), a->dest->named_dest);
                page = d ? d->page_num : 0;
                if (d)
                    poppler_dest_free(d);
            }
            if (*n == *room) {
                const int more = *room ? *room * 2 : 64;
                EnChapter *l = realloc(*list, more * sizeof(EnChapter));
                if (l) {
                    *list = l;
                    *room = more;
                }
            }
            if (page >= 1 && page <= en.pages && *n < *room) {
                EnChapter *c = &(*list)[(*n)++];
                snprintf(c->title, sizeof(c->title), "%s", a->title);
                c->page = page - 1;
                c->level = level;
            }
        }
        if (a)
            poppler_action_free(a);
        PopplerIndexIter *child = level < 6 ? poppler_index_iter_get_child(i) : NULL;
        if (child) {
            en_chapters_of(child, level + 1, list, n, room);
            poppler_index_iter_free(child);
        }
    } while (*n < 3000 && poppler_index_iter_next(i));
}

static EnChapter *en_chapters(int *n)
{
    EnChapter *list = NULL;
    int room = 0;
    *n = 0;
    pthread_mutex_lock(&en.poppler);
    PopplerIndexIter *i = poppler_index_iter_new(en_words());
    if (i) {
        en_chapters_of(i, 0, &list, n, &room);
        poppler_index_iter_free(i);
    }
    pthread_mutex_unlock(&en.poppler);
    return list;
}

// ---- Text ----

static char *en_text(int page) // g_free it
{
    pthread_mutex_lock(&en.poppler);
    PopplerPage *p = poppler_document_get_page(en_words(), page);
    char *s = p ? poppler_page_get_text(p) : NULL;
    if (p)
        g_object_unref(p);
    pthread_mutex_unlock(&en.poppler);
    return s;
}

// Where words are on a page, from its top left corner, in its points
static int en_places(int page, const char *what, PopplerRectangle *r, int most)
{
    int n = 0;
    pthread_mutex_lock(&en.poppler);
    PopplerPage *p = poppler_document_get_page(en_words(), page);
    if (p) {
        double w, h;
        poppler_page_get_size(p, &w, &h);
        GList *l = poppler_page_find_text(p, what);
        for (GList *i = l; i; i = i->next) {
            const PopplerRectangle *f = i->data;
            if (n < most)
                r[n++] = (PopplerRectangle){f->x1, h - f->y2, f->x2, h - f->y1};
            poppler_rectangle_free(i->data);
        }
        g_list_free(l);
        g_object_unref(p);
    }
    pthread_mutex_unlock(&en.poppler);
    return n;
}

#endif // PDF_ENGINE_H__
