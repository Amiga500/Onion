// PDF Reader, made for RedOnion on robcodedev's Poppler: engine.h draws the
// pages, light.h makes the light copies of the scanned ones, shelf.h
// remembers where each was left.
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>

#include "theme/render/canvas_app.h"

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function" // the books' own
#include "../ebookReader/shelf.h"
#pragma GCC diagnostic pop
#include "../fileExplorer/files.h"
#include "engine.h"
#include "light.h"
#include "utils/back_key.h"
#include "utils/text_find.h"

#ifndef PDF_DIR
#define PDF_DIR "/mnt/SDCARD/Media/PDF"
#endif
#ifndef STATES_DIR // of who is playing
#define STATES_DIR "/mnt/SDCARD/Saves/CurrentProfile/states"
#endif
#ifndef PDFLIGHT
#define PDFLIGHT "/mnt/SDCARD/.tmp_update/bin/green/pdflight"
#endif
#ifndef NO_LIGHT
#define NO_LIGHT "/mnt/SDCARD/.tmp_update/config/.noPdfLight"
#endif
#define HOME_DIR STATES_DIR "/PdfReader"
#define MARKS_MAX 200
#define FOUND_MAX 200
#define STEP 60
#define BAR_SHOWN 376 // of the page, with the bar over it

static Shelf shelf;
static const char *head_title = "PDF Reader";

// ---- Look ----

static const float zooms[] = {0, 1, 1.25f, 1.5f, 2, 2.5f, 3}; // times the width; 0: the whole page
static const char *const zoom_names[] = {"Whole page", "Page width", "125%", "150%", "200%", "250%", "300%"};
#define ZOOMS 7
static const struct {
    const char *name;
    uint32_t paper, ink;
} colours[] = {{"As they are", CUI_RGB(255, 255, 255), CUI_RGB(0, 0, 0)},
               {"Dark", CUI_RGB(24, 24, 26), CUI_RGB(226, 226, 222)},
               {"Paper", CUI_RGB(241, 230, 208), CUI_RGB(58, 46, 34)}};
static struct {
    int zoom, colour;
} look = {1, 0};
static int turned; // quarters, of this PDF
static uint8_t tint[3][256];

static void look_ready(void)
{
    for (int k = 0; k < 3; k++) {
        const int sh = 16 - 8 * k, ink = colours[look.colour].ink >> sh & 255, paper = colours[look.colour].paper >> sh & 255;
        for (int v = 0; v < 256; v++)
            tint[k][v] = ink + (paper - ink) * v / 255;
    }
}

static inline uint32_t tinted(uint32_t p)
{
    if (look.colour == 1) { // light and dark changed over, red stays red
        const int r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
        const int max = r > g ? (r > b ? r : b) : (g > b ? g : b), min = r < g ? (r < b ? r : b) : (g < b ? g : b);
        return (uint32_t)tint[0][max + min - r] << 16 | (uint32_t)tint[1][max + min - g] << 8 | tint[2][max + min - b];
    }
    return (uint32_t)tint[0][p >> 16 & 255] << 16 | (uint32_t)tint[1][p >> 8 & 255] << 8 | tint[2][p & 255];
}

static void look_read(void)
{
    FILE *f = fopen(HOME_DIR "/look", "r");
    if (f) {
        if (fscanf(f, "%d %d", &look.zoom, &look.colour) != 2 || look.zoom < 0 || look.zoom >= ZOOMS || look.colour < 0 || look.colour > 2)
            look.zoom = 1, look.colour = 0;
        fclose(f);
    }
    look_ready();
}

static void look_write(void)
{
    FILE *f = fopen(HOME_DIR "/look.tmp", "w");
    if (!f)
        return;
    fprintf(f, "%d %d\n", look.zoom, look.colour);
    sh_put_in_place(f, HOME_DIR "/look.tmp", HOME_DIR "/look");
}

// ---- Head ----

static void draw_pdf_sign(float x, float y, float k, uint32_t color, uint32_t line)
{
    cui_rrect(c, x, y, 18 * k, 22 * k, 3 * k, color);
    for (int j = 0; j < 3; j++)
        cui_rrect(c, x + 4 * k, y + (6 + 5 * j) * k, (j == 2 ? 6 : 10) * k, 2 * k, 1, line);
}

static void draw_head(void)
{
    char s[200];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, " ", fit(head_title, 25, 470, s, sizeof(s)), NULL, cui_batteryLevel());
    draw_pdf_sign(23, 19, 1, CUI_WHITE, CUI_ACCENT);
}

static void message(const char *line, const char *small)
{
    char s[300];
    draw_head();
    cui_text(c, 320, 225, line, 23, CUI_WHITE, CUI_CENTER);
    cui_text(c, 320, 262, fit(small, 17, 560, s, sizeof(s)), 17, CUI_GREY, CUI_CENTER);
    show();
}

// ---- The page on the screen ----

static int at_page, off_x, off_y; // off: the point of the page at the top left
static PopplerRectangle seen[60];
static int nseen, seen_page = -1;

static float scale_for(EnSize s)
{
    const float wide = W / s.w, whole = wide < H / s.h ? wide : H / s.h;
    float k = zooms[look.zoom] > 0 ? wide * zooms[look.zoom] : whole;
    // A page so tall that it would not stay in the memory: less sharp
    const float most = sqrtf((en.bytes / 4 - 8192) / (s.w * s.h));
    return k > most ? most : k;
}

static float scale_of(int page)
{
    return scale_for(en_page(page, turned));
}

static void page_box(int page, int *w, int *h)
{
    const EnSize s = en_page(page, turned);
    const float wide = W / s.w, whole = wide < H / s.h ? wide : H / s.h;
    const float k = zooms[look.zoom] > 0 ? wide * zooms[look.zoom] : whole;
    *w = s.w * k + 0.5f;
    *h = s.h * k + 0.5f;
    *w = *w < 1 ? 1 : *w; // a page that is a line
    *h = *h < 1 ? 1 : *h;
}

static void keep_in(void)
{
    int w, h;
    page_box(at_page, &w, &h);
    off_x = off_x > w - W ? w - W : off_x;
    off_y = off_y > h - H ? h - H : off_y;
    off_x = off_x < 0 ? 0 : off_x;
    off_y = off_y < 0 ? 0 : off_y;
}

static EnSize asked; // what this page's size was thought to be then

// This page, then the ones likely to come
static void ask_pages(void)
{
    const int order[] = {0, 1, -1};
    EnWant w[3];
    int n = 0;
    for (int i = 0; i < 3; i++) {
        const int p = at_page + order[i];
        if (p >= 0 && p < en.pages)
            w[n++] = (EnWant){p, turned, scale_of(p)};
    }
    // Large ones: only this and the next, or they push each other out
    const EnSize s = asked = en_page(at_page, turned);
    const float k = scale_of(at_page);
    const int most = en.bytes / (s.w * k * s.h * k * 4 + 1);
    en_ask(w, most < 1 ? 1 : most < n ? most : n);
}

// px, w x h, drawn as large as bw x bh with its point sx,sy at the corner
static void put_picture(const uint32_t *px, int w, int h, int bw, int bh, int sx, int sy)
{
    const int left = bw < W ? (W - bw) / 2 : 0, top = bh < H ? (H - bh) / 2 : 0;
    const int nw = bw < W ? bw : W, nh = bh < H ? bh : H;
    const uint32_t fx = ((uint64_t)w << 16) / bw, fy = ((uint64_t)h << 16) / bh;
    for (int y = 0; y < nh; y++) {
        const int v = w == bw && h == bh ? y + sy : (int)((uint64_t)(y + sy) * fy >> 16);
        const uint32_t *from = px + (size_t)(v < h ? v : h - 1) * w;
        uint32_t *to = page + (top + y) * W + left;
        if (w == bw && look.colour == 0)
            memcpy(to, from + sx, nw * 4);
        else if (w == bw)
            for (int x = 0; x < nw; x++)
                to[x] = tinted(from[x + sx]);
        else
            for (int x = 0; x < nw; x++) {
                const int u = (uint64_t)(x + sx) * fx >> 16;
                to[x] = tinted(from[u < w ? u : w - 1]);
            }
    }
}

// true: this page as it should be; false: something in its place meanwhile
static bool draw_pdf_page(void)
{
    int bw, bh;
    page_box(at_page, &bw, &bh);
    cui_rect(c, 0, 0, W, H, look.colour == 1 ? CUI_RGB(0, 0, 0) : CUI_BG);
    pthread_mutex_lock(&en.data);
    EnPicture *p = en_find(at_page, turned, scale_for(en_size(at_page, turned)));
    const bool right = p != NULL;
    if (!p)
        p = en_find(at_page, turned, 0);
    if (p) {
        p->used = ++en.clock;
        put_picture(p->px, p->w, p->h, bw, bh, off_x, off_y);
    }
    else {
        EnThumb *t = turned ? NULL : en_thumb(at_page);
        if (t)
            put_picture(t->px, t->w, t->h, bw, bh, off_x, off_y);
        else
            cui_rect(c, bw < W ? (W - bw) / 2 : 0, bh < H ? (H - bh) / 2 : 0, bw < W ? bw : W, bh < H ? bh : H, colours[look.colour].paper);
    }
    pthread_mutex_unlock(&en.data);
    if (seen_page == at_page) { // the words looked for
        const float k = bw / en_page(at_page, turned).w;
        for (int i = 0; i < nseen; i++) {
            const PopplerRectangle r = en_turned(seen[i], turned, en_page(at_page, 0));
            const int x0 = r.x1 * k - off_x + (bw < W ? (W - bw) / 2 : 0), y0 = r.y1 * k - off_y + (bh < H ? (H - bh) / 2 : 0);
            const int x1 = x0 + (r.x2 - r.x1) * k + 1, y1 = y0 + (r.y2 - r.y1) * k + 1;
            for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++)
                for (int x = x0 < 0 ? 0 : x0; x < x1 && x < W; x++)
                    page[y * W + x] = cui_mix(page[y * W + x], CUI_ACCENT, 0.4f);
        }
    }
    return right;
}

static void draw_number(bool waiting)
{
    char s[40];
    snprintf(s, sizeof(s), "%d / %d", at_page + 1, en.pages);
    const int w = cui_text_width(s, 16) + 24;
    cui_rrect(c, W - w - 10, H - 36, w, 26, 13, waiting ? CUI_ACCENT : CUI_HEAD);
    cui_text(c, W - 10 - w / 2, H - 23, s, 16, CUI_WHITE, CUI_CENTER);
}

static bool go_page(int p, bool bottom)
{
    int w, h;
    if (p < 0 || p >= en.pages)
        return false;
    at_page = p;
    page_box(p, &w, &h);
    off_y = bottom ? h - H : 0;
    keep_in();
    ask_pages();
    return true;
}

static void zoom_to(int to)
{
    int w0, h0, w1, h1;
    if (to < 0 || to >= ZOOMS)
        return;
    page_box(at_page, &w0, &h0);
    // The middle of the screen stays in the middle
    const float mx = (off_x + (w0 < W ? w0 : W) / 2.0f) / w0, my = (off_y + (h0 < H ? h0 : H) / 2.0f) / h0;
    look.zoom = to;
    page_box(at_page, &w1, &h1);
    off_x = mx * w1 - W / 2.0f;
    off_y = my * h1 - H / 2.0f;
    keep_in();
    ask_pages();
}

// ---- Bookmarks, chapters, words ----

static ShMark marks[MARKS_MAX];
static int nmarks;
static char marks_path[SH_PATH];
static EnChapter *chapters;
static int nchapters;
static bool chapters_read;

typedef struct {
    int page;
    char text[110];
} Found;
static Found found[FOUND_MAX];
static int nfound;
static char wanted[80];

static int mark_of(int p)
{
    for (int i = 0; i < nmarks; i++)
        if (marks[i].part == p)
            return i;
    return -1;
}

static void mark_toggle(int p)
{
    const int i = mark_of(p);
    if (i >= 0) {
        memmove(&marks[i], &marks[i + 1], (nmarks - i - 1) * sizeof(ShMark));
        nmarks--;
    }
    else if (nmarks < MARKS_MAX) {
        int to = nmarks++;
        for (; to > 0 && marks[to - 1].part > p; to--)
            marks[to] = marks[to - 1];
        marks[to] = (ShMark){.part = p, .done = (p + 1.0f) / en.pages};
    }
    if (!sh_marks_write(marks_path, marks, nmarks))
        tell("Not saved", "The bookmark could not be written on the card.");
}

static const char *chapter_name(int p)
{
    const char *s = NULL;
    for (int i = 0; i < nchapters && chapters[i].page <= p; i++)
        s = chapters[i].title;
    return s;
}

static void find_all(void)
{
    char what[80];
    Uint32 last = 0;
    snprintf(what, sizeof(what), "%s", wanted);
    fold(what);
    nfound = 0;
    en_ask(NULL, 0);
    for (int p = 0; p < en.pages && nfound < FOUND_MAX && what[0]; p++) {
        if (SDL_GetTicks() - last > 120) {
            char s[60];
            last = SDL_GetTicks();
            draw_head();
            cui_text(c, 320, 210, "Looking in the PDF", 22, CUI_WHITE, CUI_CENTER);
            cui_progress(c, 170, 240, 300, 10, (float)p / en.pages);
            snprintf(s, sizeof(s), nfound == 1 ? "%d page" : "%d pages", nfound);
            cui_text(c, 320, 275, s, 17, CUI_GREY, CUI_CENTER);
            FOOT("B", "Stop");
            show();
            const SDLKey k = wait_key(0);
            if (k == SW_BTN_B || k == SW_BTN_MENU || quit)
                break;
        }
        char *t = en_text(p), *low = t ? strdup(t) : NULL;
        if (low) {
            fold(low);
            const int at = find_from(low, 0, what, NULL);
            if (at >= 0) { // a page once, with its first words
                Found *f = &found[nfound++];
                int from = at > 28 ? at - 28 : 0, n = 0;
                while (from > 0 && from < at && t[from - 1] != ' ' && t[from - 1] != '\n')
                    from++;
                f->page = p;
                for (const char *q = t + from; *q && n < 104; q++)
                    if ((*q != '\n' && *q != ' ') || (n && f->text[n - 1] != ' '))
                        f->text[n++] = *q == '\n' ? ' ' : *q;
                f->text[n] = 0;
                f->text[dialog_cutAt(f->text, n)] = 0;
            }
            free(low);
        }
        g_free(t);
    }
}

// ---- Go to: pages, chapters, bookmarks, words ----

static void draw_thumb(int p, int x, int y, bool sel)
{
    char s[12];
    const EnSize z = en_page(p, 0);
    const float by = EN_THUMB_W / z.w < EN_THUMB_H / z.h ? EN_THUMB_W / z.w : EN_THUMB_H / z.h;
    int w = z.w * by, h = z.h * by;
    pthread_mutex_lock(&en.data);
    EnThumb *t = en_thumb(p);
    if (t) {
        w = t->w;
        h = t->h;
        t->used = ++en.clock;
    }
    const int left = x + (EN_THUMB_W - w) / 2, top = y + (EN_THUMB_H - h) / 2;
    if (sel)
        cui_rrect(c, x - 7, y - 7, EN_THUMB_W + 14, EN_THUMB_H + 44, 10, CUI_ACCENT);
    if (t)
        for (int j = 0; j < h; j++)
            memcpy(page + (top + j) * W + left, t->px + j * w, w * 4);
    else
        cui_rect(c, left, top, w < 1 ? 1 : w, h < 1 ? 1 : h, CUI_TRACK);
    pthread_mutex_unlock(&en.data);
    if (mark_of(p) >= 0)
        cui_rect(c, left + w - 18, top, 10, 18, CUI_ACCENT_LIGHT);
    snprintf(s, sizeof(s), "%d", p + 1);
    cui_text(c, x + EN_THUMB_W / 2, y + EN_THUMB_H + 19, s, 17, sel ? CUI_WHITE : CUI_GREY, CUI_CENTER);
}

static SDLKey wait_picture(int ms) // a key, or SDLK_UNKNOWN when a picture is ready too
{
    static unsigned had;
    const Uint32 from = SDL_GetTicks();
    while (!quit) {
        pthread_mutex_lock(&en.data);
        const bool fresh = had != en.fresh, busy = en.busy;
        had = en.fresh;
        pthread_mutex_unlock(&en.data);
        if (fresh)
            return SDLK_UNKNOWN;
        if (!busy) { // none on its way: asleep until a key
            const int left = ms - (int)(SDL_GetTicks() - from);
            return wait_key(ms < 0 ? -1 : left > 0 ? left : 0);
        }
        const SDLKey k = wait_key(8);
        if (k != SDLK_UNKNOWN || (ms >= 0 && SDL_GetTicks() - from >= (Uint32)ms))
            return k;
    }
    return SDLK_UNKNOWN;
}

static bool go_to(int tab) // true: to another page
{
    static const char *const names[] = {"Pages", "Chapters", "Bookmarks", "Find"};
    int at[4] = {at_page, 0, 0, 0}, first[4] = {0, 0, 0, 0};
    bool look_for = false, gone = false;
    if (!chapters_read) {
        chapters = en_chapters(&nchapters);
        chapters_read = true;
    }
    for (int i = 0; i < nchapters && chapters[i].page <= at_page; i++)
        at[1] = i;
    first[1] = at[1] - 3;
    const int now = at[1];
    while (!quit && !gone) {
        if (look_for) {
            char s[80];
            look_for = false;
            snprintf(s, sizeof(s), "%s", wanted);
            if (keyboard("Find in the PDF", s, sizeof(s), strlen(s), NULL) && s[0]) {
                strcpy(wanted, s);
                find_all();
                at[3] = first[3] = 0;
            }
        }
        const int n = tab == 0 ? en.pages : tab == 1 ? nchapters : tab == 2 ? nmarks : nfound, shown = tab == 3 ? 4 : 8;
        int *a = &at[tab], *f = &first[tab];
        char s[300], v[20];
        if (*a >= n)
            *a = n ? n - 1 : 0;
        draw_head();
        for (int i = 0; i < 4; i++) {
            if (i == tab)
                cui_rrect(c, 20 + i * 151, 72, 147, 36, 10, CUI_ACCENT);
            cui_text(c, 93 + i * 151, 90, names[i], 19, i == tab ? CUI_WHITE : CUI_GREY, CUI_CENTER);
        }
        cui_rrect(c, 20, 118, 600, 306, 14, CUI_PANEL);
        if (tab == 0) {
            EnWant w[7];
            int k = 0, from = *a - 2;
            from = from > n - 5 ? n - 5 : from;
            from = from < 0 ? 0 : from;
            w[k++] = (EnWant){*a, 0, 0};
            for (int i = 0; i < 5 && from + i < n; i++)
                if (from + i != *a)
                    w[k++] = (EnWant){from + i, 0, 0};
            en_ask(w, k);
            snprintf(s, sizeof(s), "Page %d of %d", *a + 1, n);
            const int used = cui_text(c, 40, 148, s, 22, CUI_WHITE, CUI_LEFT);
            const char *ch = chapter_name(*a);
            if (ch)
                cui_text(c, 600, 148, fit(ch, 17, 530 - used, s, sizeof(s)), 17, CUI_GREY, CUI_RIGHT);
            for (int i = 0; i < 5 && from + i < n; i++)
                draw_thumb(from + i, 38 + i * 116, 182, from + i == *a);
            cui_rrect(c, 40, 390, 560, 8, 4, CUI_TRACK);
            cui_rrect(c, 40, 390, n > 1 ? 8 + 552.0f * *a / (n - 1) : 560, 8, 4, CUI_ACCENT);
        }
        else {
            scroll_to(*a, f, shown, n);
            if (!n) {
                cui_text(c, 320, 250, tab == 1 ? "This PDF has no list of chapters" : tab == 2 ? "No bookmarks yet" : wanted[0] ? "Not in this PDF" : "What are you looking for?", 21, CUI_WHITE, CUI_CENTER);
                cui_text(c, 320, 282, tab == 2 ? "SELECT puts one on the page you are reading" : tab == 3 ? "START opens the keyboard" : "", 17, CUI_GREY, CUI_CENTER);
            }
            for (int i = 0; i < shown && *f + i < n; i++) {
                const int k = *f + i, p = tab == 1 ? chapters[k].page : tab == 2 ? marks[k].part : found[k].page;
                const bool sel = k == *a;
                const uint32_t soft = sel ? CUI_WHITE : CUI_GREY;
                snprintf(v, sizeof(v), "%d", p + 1);
                if (tab == 3) {
                    const int cy = 156 + i * 74;
                    if (sel)
                        cui_rrect(c, 24, cy - 35, 592, 70, 10, CUI_ACCENT);
                    snprintf(s, sizeof(s), "Page %d", p + 1);
                    cui_text(c, 42, cy - 14, s, 16, soft, CUI_LEFT);
                    cui_text(c, 42, cy + 13, fit(found[k].text, 20, 560, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
                    continue;
                }
                const int cy = 139 + i * 37, in = 42 + (tab == 1 ? (chapters[k].level > 3 ? 3 : chapters[k].level) * 18 : 0);
                if (sel)
                    cui_rrect(c, 24, cy - 17, 592, 35, 10, CUI_ACCENT);
                int w = cui_text(c, 600, cy, v, 16, soft, CUI_RIGHT);
                w = w < 40 ? 40 : w;
                if (tab == 1 && k == now && p <= at_page)
                    w += 14 + cui_text(c, 588 - w, cy, "You are here", 16, sel ? CUI_WHITE : CUI_ACCENT_LIGHT, CUI_RIGHT);
                char line[160];
                const char *ch = chapter_name(p);
                snprintf(line, sizeof(line), tab == 1 ? "%.0s%s" : ch ? "Page %s, %s" : "Page %s", v, tab == 1 ? chapters[k].title : ch ? ch : "");
                cui_text(c, in, cy, fit(line, 20, 584 - w - in, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
            }
            draw_scroll(*f, shown, n, 126, 290);
        }
        if (tab == 0)
            FOOT("A", "Open", "SELECT", "Bookmark", "L/R", "Tabs", "B", "Back");
        else if (!n && tab == 3)
            FOOT("START", "Find", "L/R", "Tabs", "B", "Back");
        else if (!n)
            FOOT("L/R", "Tabs", "B", "Back");
        else if (tab == 2)
            FOOT("A", "Open", "X", "Remove", "L/R", "Tabs", "B", "Back");
        else if (tab == 1)
            FOOT("A", "Open", "L/R", "Tabs", "B", "Back");
        else
            FOOT("A", "Go there", "START", "Find", "L/R", "Tabs", "B", "Back");
        show();
        const SDLKey k = tab ? wait_key(-1) : wait_picture(-1);
        if (k == SDLK_UNKNOWN)
            continue;
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_L1 || k == SW_BTN_R1)
            tab = (tab + (k == SW_BTN_L1 ? 3 : 1)) % 4;
        else if (k == SW_BTN_START) {
            tab = 3;
            look_for = true;
        }
        else if (k == SW_BTN_SELECT && tab == 0)
            mark_toggle(*a);
        else if (k == SW_BTN_X && tab == 2 && n)
            mark_toggle(marks[*a].part);
        else if (k == SW_BTN_A && n) {
            const int to = tab == 0 ? *a : tab == 1 ? chapters[*a].page : tab == 2 ? marks[*a].part : found[*a].page;
            nseen = 0;
            if (tab == 3) {
                nseen = en_places(to, wanted, seen, 60);
                seen_page = to;
            }
            off_x = 0;
            go_page(to, false);
            if (nseen) { // the first of them in the upper half
                int w, h;
                page_box(to, &w, &h);
                const float z = w / en_page(to, turned).w;
                const PopplerRectangle r = en_turned(seen[0], turned, en_page(to, 0));
                off_y = r.y1 * z - H / 3;
                off_x = r.x1 * z > W * 0.8f ? r.x1 * z - W / 2 : 0;
                keep_in();
            }
            gone = true;
        }
        else if (tab == 0) {
            const int d = k == SW_BTN_LEFT ? -1 : k == SW_BTN_RIGHT ? 1 : k == SW_BTN_UP ? -10 : k == SW_BTN_DOWN ? 10 : 0;
            *a = *a + d < 0 ? 0 : *a + d >= n ? n - 1 : *a + d;
        }
        else
            move(k, a, n, shown);
    }
    ask_pages();
    return gone;
}

static void draw_bar(const char *title)
{
    char s[300];
    memmove(page + 56 * W, page, BAR_SHOWN * W * sizeof(uint32_t));
    cui_rect(c, 0, 0, W, 56, CUI_HEAD);
    snprintf(s, sizeof(s), "%d / %d", at_page + 1, en.pages);
    cui_battery(c, W - 18, cui_batteryLevel());
    const int w = cui_text(c, W - 110, 28, s, 17, CUI_GREY, CUI_RIGHT);
    cui_text(c, 24, 28, fit(title, 22, W - 150 - w, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);
    FOOT("L/R", "Pages", "A/Y", "Zoom", "X", "Go to", "START", "View", "B", "Close");
}

static void view_menu(void)
{
    int at = 0;
    while (!quit) {
        const Choice l[] = {{.label = "Size", .right = zoom_names[look.zoom]}, {.label = "Colours", .right = colours[look.colour].name}, {.label = "Turn the page", .right = turned == 0 ? "No" : turned == 1 ? "Right" : turned == 2 ? "Upside down" : "Left"}};
        draw_pdf_page();
        draw_bar(head_title);
        const SDLKey k = menu_key("View", NULL, l, 3, &at, (const char *const[]){"A", "Change", "B", "Close", NULL});
        if (k != SW_BTN_A)
            break;
        if (at == 0)
            zoom_to((look.zoom + 1) % ZOOMS);
        else if (at == 1) {
            look.colour = (look.colour + 1) % 3;
            look_ready();
        }
        else {
            turned = (turned + 1) % 4;
            off_x = off_y = 0;
            keep_in();
            ask_pages();
        }
        for (Uint32 t = SDL_GetTicks(); !quit && !draw_pdf_page() && SDL_GetTicks() - t < 400;)
            SDL_Delay(10);
    }
    look_write();
}

// ---- Reading ----

static void cover_file(const ShBook *b, char *out, size_t room)
{
    char s[SH_PATH];
    sh_marks_file(HOME_DIR "/covers", b, s, sizeof(s));
    snprintf(out, room, "%.*s", (int)strlen(s) - 6, s); // without ".marks"
}

static void cover_save(const ShBook *b) // the first page, small, for the shelf
{
    char file[SH_PATH], tmp[SH_PATH + 4];
    cover_file(b, file, sizeof(file));
    if (access(file, F_OK) == 0)
        return;
    snprintf(tmp, sizeof(tmp), "%s.t", file);
    pthread_mutex_lock(&en.data);
    const EnThumb *t = en_thumb(0);
    FILE *f = t ? fopen(tmp, "wb") : NULL;
    if (f) {
        const int32_t size[2] = {t->w, t->h};
        fwrite(size, 4, 2, f);
        fwrite(t->px, 4, (size_t)t->w * t->h, f);
        sh_put_in_place(f, tmp, file); // whole or not at all
    }
    pthread_mutex_unlock(&en.data);
}

// The place, the size and the turn of each PDF are its own: at holds how far
// down the page (0-9999), then the turn; author the size and how far right
static bool save_place(ShBook *b)
{
    int w, h;
    page_box(at_page, &w, &h);
    b->part = at_page;
    b->at = (int)(9999.0f * off_y / h) * 10 + turned;
    snprintf(b->author, sizeof(b->author), "%d %d", look.zoom, (int)(9999.0f * off_x / w)); // a PDF has none here
    b->done = (at_page + 1.0f) / en.pages;
    b->finished = b->finished || at_page == en.pages - 1;
    return sh_write(&shelf, HOME_DIR "/library");
}

static bool light_page(const char *title, Light *l, bool *leave)
{
    const Uint32 from = SDL_GetTicks();
    Uint32 drawn = 0;
    while (lg_goes_on(l)) {
        if (l->pages && SDL_GetTicks() - drawn > 200) {
            char s[80];
            drawn = SDL_GetTicks();
            draw_head();
            cui_text(c, 320, 190, "Making this PDF lighter", 23, CUI_WHITE, CUI_CENTER);
            cui_text(c, 320, 222, "Only the first time: then its pages turn quickly", 17, CUI_GREY, CUI_CENTER);
            cui_progress(c, 140, 256, 360, 10, (float)l->done / l->pages);
            const int left = l->done ? (int)((drawn - from) / 1000) * (l->pages - l->done) / l->done : -1;
            if (left < 0)
                snprintf(s, sizeof(s), "%d pages", l->pages);
            else if (left < 60)
                snprintf(s, sizeof(s), "Page %d of %d, less than a minute left", l->done, l->pages);
            else
                snprintf(s, sizeof(s), "Page %d of %d, about %d min left", l->done, l->pages, (left + 30) / 60);
            cui_text(c, 320, 292, s, 18, CUI_WHITE, CUI_CENTER);
            FOOT("B", "Open it now");
            show();
        }
        const SDLKey k = wait_key(30);
        *leave = k == SW_BTN_MENU || quit;
        if (k == SW_BTN_B || *leave) {
            message(*leave ? "Closing" : "Opening", title);
            return lg_end(l, true);
        }
    }
    return lg_end(l, quit); // turned off: pdflight was stopped too, it did not fail
}

static void read_pdf(ShBook *b)
{
    Light l;
    const char *file = b->path;
    bool leave = false; // MENU
    message("Opening", b->title);
    lg_clean(b->path);
    const LgState st = lg_state(&l, b->path, NO_LIGHT, PDFLIGHT);
    if (st == LG_READY || (st == LG_TO_MAKE && lg_start(&l, b->path, PDFLIGHT) && light_page(b->title, &l, &leave)))
        file = l.copy;
    if (quit || leave)
        return;
    if (!en_open(file, file == b->path ? NULL : b->path) && (file == b->path || !en_open(b->path, NULL))) {
        tell("Not opened", "This PDF cannot be read: it is damaged, or it has a password.");
        return;
    }
    turned = b->at % 10 & 3;
    at_page = b->part < en.pages ? b->part : 0;
    sh_marks_file(HOME_DIR "/marks", b, marks_path, sizeof(marks_path));
    nmarks = sh_marks_read(marks_path, marks, MARKS_MAX);
    chapters_read = false;
    wanted[0] = nfound = nseen = 0;
    int w, h;
    int zoom, right_of = 0; // a new one: the size used last
    if (sscanf(b->author, "%d %d", &zoom, &right_of) == 2 && zoom >= 0 && zoom < ZOOMS)
        look.zoom = zoom;
    page_box(at_page, &w, &h);
    off_x = (int64_t)right_of * w / 9999;
    off_y = (int64_t)(b->at / 10) * h / 9999;
    keep_in();
    ask_pages();
    if (b->read != shelf.last || !b->read)
        b->read = ++shelf.last;
    head_title = b->title;
    bool bar = true, save = true;
    Uint32 moved = SDL_GetTicks();
    while (!quit) {
        const bool right = draw_pdf_page();
        if (bar)
            draw_bar(b->title);
        else if (!right || SDL_GetTicks() - moved < 1500)
            draw_number(!right);
        if (!bar && mark_of(at_page) >= 0)
            cui_rect(c, 604, 0, 14, 28, CUI_ACCENT);
        show();
        SDLKey k = wait_picture((save || !bar) && SDL_GetTicks() - moved < 1500 ? 1500 - (int)(SDL_GetTicks() - moved) : -1);
        if (k == SDLK_UNKNOWN) {
            const EnSize is = en_page(at_page, turned);
            if (is.w != asked.w || is.h != asked.h) { // its true size, now known
                keep_in();
                ask_pages();
            }
            if (save && SDL_GetTicks() - moved >= 1500) {
                save_place(b);
                cover_save(b);
                save = false;
            }
            continue;
        }
        const bool was_bar = bar;
        int bh;
        page_box(at_page, &w, &bh);
        bar = false;
        moved = SDL_GetTicks();
        save = true;
        if (k == SW_BTN_DOWN) {
            if (off_y < bh - H) {
                off_y += STEP;
                keep_in();
            }
            else if (!go_page(at_page + 1, false))
                tell("The end", "This is the last page.");
        }
        else if (k == SW_BTN_UP) {
            if (off_y > 0) {
                off_y -= STEP;
                keep_in();
            }
            else
                go_page(at_page - 1, true);
        }
        else if ((k == SW_BTN_LEFT || k == SW_BTN_RIGHT) && w > W) {
            off_x += k == SW_BTN_LEFT ? -STEP : STEP;
            keep_in();
        }
        else if (k == SW_BTN_R1 || k == SW_BTN_L1) { // a screen, as the page of a book (Guigacmt)
            const int to = en_screen(off_y, bh, H, was_bar ? BAR_SHOWN : H, k == SW_BTN_R1 ? 1 : -1);
            if (to >= 0) {
                off_y = to;
                keep_in();
            }
            else if (k == SW_BTN_L1)
                go_page(at_page - 1, true);
            else if (!go_page(at_page + 1, false))
                tell("The end", "This is the last page.");
        }
        else if (k == SW_BTN_RIGHT) {
            if (!go_page(at_page + 1, false))
                tell("The end", "This is the last page.");
        }
        else if (k == SW_BTN_LEFT)
            go_page(at_page - 1, false);
        else if (k == SW_BTN_R2)
            go_page(at_page + 10 < en.pages ? at_page + 10 : en.pages - 1, false);
        else if (k == SW_BTN_L2)
            go_page(at_page > 10 ? at_page - 10 : 0, false);
        else if (k == SW_BTN_A)
            zoom_to(look.zoom + 1);
        else if (k == SW_BTN_Y)
            zoom_to(look.zoom - 1);
        else if (k == SW_BTN_X)
            go_to(0);
        else if (k == SW_BTN_SELECT)
            mark_toggle(at_page);
        else if (k == SW_BTN_START) {
            if (was_bar)
                view_menu();
            else
                bar = true;
        }
        else if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
    }
    const bool saved = save_place(b);
    look_write();
    cover_save(b);
    if (!saved && !quit)
        tell("Not saved", "Your place in the PDF could not be written: the card may be full.");
    en_close();
    free(chapters);
    chapters = NULL;
    nchapters = 0;
    head_title = "PDF Reader";
}

// ---- The shelf: the last one, then the folder ----

static char cwd[FE_PATH] = PDF_DIR;
static FeList list;
static char filter[60];
static uint32_t *cover_px;
static int cover_w, cover_h;
static char cover_of[SH_PATH];

static bool is_pdf(const char *name)
{
    const char *dot = strrchr(name, '.');
    return dot && !strcasecmp(dot, ".pdf");
}

static void find_moved(void);

// Written at once: what is named after a PDF is already under its new name
static void known_moved(void)
{
    if (shelf.changed)
        shelf.changed = !sh_write(&shelf, HOME_DIR "/library");
}

static void folder_read(void)
{
    char want[60], low[300];
    int n = 0;
    snprintf(want, sizeof(want), "%s", filter);
    fold(want);
    fe_list_read(&list, cwd, false, FE_BY_NAME);
    for (int i = 0; i < list.n; i++) {
        snprintf(low, sizeof(low), "%s", list.item[i].name);
        fold(low);
        if ((list.item[i].dir || is_pdf(list.item[i].name)) && (!want[0] || find_from(low, 0, want, NULL) >= 0))
            list.item[n++] = list.item[i];
        else
            free(list.item[i].name);
    }
    list.n = n;
    if (!want[0])
        find_moved();
}

static ShBook *book_of(const char *path)
{
    struct stat st;
    int i = sh_find(&shelf, path);
    if (stat(path, &st) != 0)
        return NULL;
    ShBook *b = i >= 0 ? &shelf.book[i] : NULL, was = {.size = 0};
    if (!b || b->size != st.st_size) {
        const char *base = strrchr(path, '/') + 1;
        char title[200];
        snprintf(title, sizeof(title), "%.*s", (int)strlen(base) - 4, base);
        // Moved, or with another name: the same size, and its place is empty
        for (int k = 0; k < shelf.n && !b; k++)
            if (shelf.book[k].size == st.st_size && access(shelf.book[k].path, F_OK) != 0 && strlen(path) < SH_PATH) {
                b = &shelf.book[k];
                was = *b;
                strcpy(b->path, path);
            }
        if (!b && !(b = sh_new(&shelf, path)))
            return NULL;
        if (b->size && b->size != st.st_size)
            b->part = b->at = b->done = b->finished = 0;
        b->size = st.st_size;
        strcpy(b->title, title);
        sh_clean(b->title);
        if (was.size) { // what is named after it follows
            sh_marks_follow(&was, b);
            lg_follow(was.path, b->path);
            shelf.changed = true;
        }
    }
    b->here = true;
    return b;
}

// The ones read that have another name or folder now, among those listed:
// known at once, not only once opened
static void find_moved(void)
{
    bool lost = false;
    for (int i = 0; i < shelf.n && !lost; i++)
        lost = shelf.book[i].read && access(shelf.book[i].path, F_OK) != 0;
    for (int i = 0; i < list.n && lost; i++) {
        char path[FE_PATH];
        struct stat st;
        if (list.item[i].dir || !fe_join(path, cwd, list.item[i].name) || sh_find(&shelf, path) >= 0 || stat(path, &st) != 0)
            continue;
        for (int k = 0; k < shelf.n; k++)
            if (shelf.book[k].read && shelf.book[k].size == st.st_size && access(shelf.book[k].path, F_OK) != 0) {
                book_of(path);
                break;
            }
    }
    known_moved();
}

static int last_read(void)
{
    int is = -1;
    for (int i = 0; i < shelf.n; i++)
        if (shelf.book[i].read && (is < 0 || shelf.book[i].read > shelf.book[is].read) && access(shelf.book[i].path, F_OK) == 0)
            is = i;
    return is;
}

static void cover_read(const ShBook *b)
{
    char file[SH_PATH];
    int32_t size[2];
    if (!strcmp(cover_of, b->path) && cover_px)
        return;
    free(cover_px);
    cover_px = NULL;
    snprintf(cover_of, sizeof(cover_of), "%s", b->path);
    cover_file(b, file, sizeof(file));
    FILE *f = fopen(file, "rb");
    if (!f)
        return;
    if (fread(size, 4, 2, f) == 2 && size[0] > 0 && size[0] <= EN_THUMB_W && size[1] > 0 && size[1] <= EN_THUMB_H && (cover_px = malloc(size[0] * size[1] * 4))) {
        if (fread(cover_px, 4, size[0] * size[1], f) != (size_t)(size[0] * size[1])) {
            free(cover_px);
            cover_px = NULL;
        }
        cover_w = size[0];
        cover_h = size[1];
    }
    fclose(f);
}

static void draw_card(const ShBook *b, bool sel)
{
    char s[300];
    const uint32_t soft = sel ? CUI_WHITE : CUI_GREY;
    cui_rrect(c, 20, 72, 600, 172, 14, sel ? CUI_ACCENT : CUI_PANEL);
    cover_read(b);
    if (cover_px)
        for (int j = 0; j < cover_h; j++)
            memcpy(page + (158 - cover_h / 2 + j) * W + 90 - cover_w / 2, cover_px + j * cover_w, cover_w * 4);
    else
        draw_pdf_sign(54, 114, 4, sel ? CUI_WHITE : CUI_GREY, sel ? CUI_ACCENT : CUI_PANEL);
    cui_text(c, 164, 106, "Go on reading", 16, soft, CUI_LEFT);
    cui_text(c, 164, 138, fit(b->title, 25, 434, s, sizeof(s)), 25, CUI_WHITE, CUI_LEFT);
    snprintf(s, sizeof(s), "Page %d", b->part + 1);
    cui_text(c, 164, 170, s, 18, soft, CUI_LEFT);
    cui_rrect(c, 164, 200, 370, 8, 4, sel ? cui_mix(CUI_ACCENT, CUI_BG, 0.45f) : CUI_TRACK);
    cui_rrect(c, 164, 200, b->done * 370 < 10 ? 10 : b->done * 370, 8, 4, sel ? CUI_WHITE : CUI_ACCENT);
    snprintf(s, sizeof(s), "%d%%", (int)(b->done * 100 + 0.5f));
    cui_text(c, 600, 204, s, 18, CUI_WHITE, CUI_RIGHT);
}

static void draw_row(const FeItem *it, int cy, bool sel)
{
    char s[300], v[40], path[FE_PATH];
    const uint32_t soft = sel ? CUI_WHITE : CUI_GREY;
    if (sel)
        cui_rrect(c, 24, cy - 18, 592, 36, 10, CUI_ACCENT);
    if (it->dir) {
        cui_rrect(c, 40, cy - 9, 11, 7, 2.5f, sel ? CUI_WHITE : CUI_ACCENT_LIGHT);
        cui_rrect(c, 40, cy - 6, 22, 15, 3, sel ? CUI_WHITE : CUI_ACCENT_LIGHT);
        cui_text(c, 78, cy, fit(it->name, 20, 510, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
        return;
    }
    draw_pdf_sign(43, cy - 11, 1, sel ? CUI_WHITE : CUI_GREY, sel ? CUI_ACCENT : CUI_PANEL);
    const int i = fe_join(path, cwd, it->name) ? sh_find(&shelf, path) : -1;
    const ShBook *b = i >= 0 ? &shelf.book[i] : NULL;
    if (!b || !b->read)
        strcpy(v, b && b->finished ? "Finished" : "New");
    else if (b->finished)
        strcpy(v, "Finished");
    else
        snprintf(v, sizeof(v), "Page %d, %d%%", b->part + 1, (int)(b->done * 100 + 0.5f));
    const int w = cui_text(c, 600, cy, v, 16, soft, CUI_RIGHT);
    snprintf(path, sizeof(path), "%.*s", (int)strlen(it->name) - 4, it->name);
    cui_text(c, 78, cy, fit(path, 20, 504 - w, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
}

static void actions(ShBook *b)
{
    const Choice l[] = {{.label = "Read"}, {.label = "Read from the start"}, {.label = b->finished ? "Not finished yet" : "Mark as finished"}, {.label = "As if never opened", .off = !b->read && !b->finished}};
    const int a = menu(b->title, NULL, l, 4, 0);
    if (a == 2)
        b->finished = !b->finished;
    if (a == 1 || a == 3)
        b->part = b->at = b->done = b->finished = 0;
    if (a == 3)
        b->read = 0;
    if (a == 0 || a == 1)
        read_pdf(b);
    else if (a > 0)
        sh_write(&shelf, HOME_DIR "/library");
}

static void shelf_page(void)
{
    int at = 0, first = 0;
    BackKey back = {0};
    folder_read();
    while (!quit) {
        const bool root = !strcmp(cwd, PDF_DIR);
        const int last = root && !filter[0] ? last_read() : -1;
        const bool card = last >= 0;
        const int n = list.n + card;
        at = at >= n ? n ? n - 1 : 0 : at;
        const bool top = card && at < 5; // the card, and four rows under it
        const int shown = top ? 4 : 9, y = top ? 256 : 72;
        int row = at - card;
        row = row < 0 ? 0 : row;
        scroll_to(row, &first, shown, list.n);
        first = top ? 0 : first;
        draw_head();
        if (top)
            draw_card(&shelf.book[last], at == 0);
        if (list.n) {
            cui_rrect(c, 20, y, 600, shown * 38 + 14, 14, CUI_PANEL);
            for (int i = 0; i < shown && first + i < list.n; i++)
                draw_row(&list.item[first + i], y + 26 + i * 38, first + i == row && !(card && at == 0));
            draw_scroll(first, shown, list.n, y + 10, shown * 38 - 6);
        }
        else if (!card) {
            cui_text(c, 320, 215, filter[0] ? "No PDF has that in its name" : root ? "No PDF files yet" : "Nothing in this folder", 23, CUI_WHITE, CUI_CENTER);
            if (root && !filter[0])
                cui_text(c, 320, 250, "Put them in the folder Media/PDF of the card", 18, CUI_GREY, CUI_CENTER);
        }
        const bool dir = n && !(card && at == 0) && list.item[row].dir;
        if (!n)
            FOOT("B", filter[0] ? "All" : root ? "Exit" : "Back");
        else if (dir)
            FOOT("A", "Open", "START", "Find", "B", filter[0] ? "All" : root ? "Exit" : "Back");
        else
            FOOT("A", "Read", "X", "Actions", "START", "Find", "B", filter[0] ? "All" : root ? "Exit" : "Back");
        show();
        const SDLKey k = wait_key(-1);
        if (k == SW_BTN_MENU || (k == SW_BTN_B && back_leaves(&back, SDL_GetTicks(), root && !filter[0])))
            return;
        if (k == SW_BTN_B && root && !filter[0])
            continue;
        if (k == SW_BTN_B && !filter[0]) { // up a folder, on the one left
            char was[300];
            char *cut = strrchr(cwd, '/');
            snprintf(was, sizeof(was), "%s", cut + 1);
            *cut = 0;
            folder_read();
            for (int i = at = first = 0; i < list.n; i++)
                if (!strcmp(list.item[i].name, was))
                    at = i + (!strcmp(cwd, PDF_DIR) && last_read() >= 0);
        }
        else if (k == SW_BTN_B || (k == SW_BTN_START && n)) {
            char s[60];
            snprintf(s, sizeof(s), "%s", filter);
            if (k == SW_BTN_B)
                filter[0] = 0;
            else if (keyboard("Find a name", s, sizeof(s), strlen(s), NULL))
                strcpy(filter, s);
            folder_read();
            at = first = 0;
        }
        else if ((k == SW_BTN_A || k == SW_BTN_X) && n) {
            char path[FE_PATH];
            if (dir) {
                if (k == SW_BTN_A && fe_join(path, cwd, list.item[row].name)) {
                    strcpy(cwd, path);
                    filter[0] = 0;
                    folder_read();
                    at = first = 0;
                }
                continue;
            }
            ShBook *b = card && at == 0 ? &shelf.book[last] : fe_join(path, cwd, list.item[row].name) ? book_of(path) : NULL;
            if (b && k == SW_BTN_A)
                read_pdf(b);
            else if (b)
                actions(b);
            back_leaves(&back, SDL_GetTicks(), false); // the B that closed it
            cover_of[0] = 0;
            if (root && k == SW_BTN_A)
                at = first = 0; // on the card, which is this one now
        }
        else if (n)
            move(k, &at, n, shown);
    }
}

int main(int argc, char *argv[])
{
    static const char *const dirs[] = {STATES_DIR, HOME_DIR, HOME_DIR "/covers", HOME_DIR "/marks", PDF_DIR};
    char path[4096];
    for (int i = 0; i < 5; i++)
        mkdir(dirs[i], 0755);
    // robcodedev's settings for this Poppler: JPEG 2000 pictures at a lower
    // size, no threads for them (one core)
    setenv("GREEN_JPX_REDUCE", "2", 1);
    unsetenv("GREEN_JPX_THREADS");
    unsetenv("GREEN_JPX_DEBUG");
    if (!app_open())
        return 1;
    look_read();
    sh_read(&shelf, HOME_DIR "/library");
    sh_marks = HOME_DIR "/marks";
    if (argc > 1) { // one asked for: it alone
        static ShBook one; // a name the list cannot hold: its place is not kept
        const bool there = realpath(argv[1], path) && strlen(path) < SH_PATH;
        ShBook *b = there && is_pdf(path) ? book_of(path) : NULL;
        known_moved();
        if (!b && there) {
            strcpy(one.path, path);
            snprintf(one.title, sizeof(one.title), "%s", strrchr(path, '/') + 1);
            sh_clean(one.title);
            b = &one;
        }
        if (b)
            read_pdf(b);
        else
            tell("Not opened", "This PDF is no longer there.");
    }
    else
        shelf_page();
    fe_list_free(&list);
    free(cover_px);
    sh_free(&shelf);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
