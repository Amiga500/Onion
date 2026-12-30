// Ebook Reader, made for RedOnion: the books as a shelf, a page that is a
// page. book.h reads them, layout.h cuts the pages, shelf.h remembers where
// each was left.
#define _GNU_SOURCE
#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <errno.h>
#include <sys/stat.h>

#include "theme/render/canvas_app.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_NO_LINEAR
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 16384
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "../pngresize/stb_image.h"
#pragma GCC diagnostic pop

#include "utils/back_key.h"
#include "utils/text_find.h"

#include "fonts.h"
#include "shelf.h"

#ifndef BOOKS_DIR
#define BOOKS_DIR "/mnt/SDCARD/Media/Books"
#endif
#ifndef MEDIA_DIR
#define MEDIA_DIR "/mnt/SDCARD/Media"
#endif
#ifndef STATES_DIR // of who is playing: each has their own places
#define STATES_DIR "/mnt/SDCARD/Saves/CurrentProfile/states"
#endif
#define HOME_DIR STATES_DIR "/EbookReader"
#define OLD_DIR STATES_DIR "/PixelReader"

#define PICTURE_MAX (6 * 1024 * 1024) // points: about seven bytes each while it is read
#define COVER_W 102
#define COVER_H 152
#define PAGE_Y 20
#define PAGE_H 418
#define MARKS_MAX 200
#define FOUND_MAX 200

static Shelf shelf;

// ---- Look ----

static const int sizes[] = {15, 17, 19, 21, 23, 25, 28, 31, 35};
static const char *const face_names[] = {"Serif", "Sans", "Monospace"};
static const float spaces[] = {1.25f, 1.5f, 1.75f};
static const char *const space_names[] = {"Close", "Normal", "Wide"};
static const int margins[] = {24, 44, 68};
static const char *const margin_names[] = {"Narrow", "Normal", "Wide"};
static const struct {
    uint32_t paper, ink, soft;
} papers[] = {{CUI_RGB(24, 24, 26), CUI_RGB(226, 226, 222), CUI_RGB(140, 140, 140)},
              {CUI_RGB(0, 0, 0), CUI_RGB(176, 156, 126), CUI_RGB(110, 98, 80)},
              {CUI_RGB(241, 230, 208), CUI_RGB(58, 46, 34), CUI_RGB(135, 115, 92)},
              {CUI_RGB(248, 248, 246), CUI_RGB(30, 30, 30), CUI_RGB(120, 120, 120)}};

static struct {
    int face, size, space, margin, paper, list;
} look = {0, 3, 1, 1, 0, 0};

static int within(int v, int n)
{
    return v < 0 || v >= n ? 0 : v;
}

static void look_read(void)
{
    FILE *f = fopen(HOME_DIR "/look", "r");
    if (!f)
        return;
    char own[100] = "";
    if (fscanf(f, "%d %d %d %d %d %d", &look.face, &look.size, &look.space, &look.margin, &look.paper, &look.list) < 6)
        look.list = 0;
    if (look.face > 2 && fscanf(f, " %99[^\n]", own) == 1) { // by its name: others can have come
        look.face = 0;
        for (int i = 0; i < ft_own_n; i++)
            if (!strcmp(ft_own[i], own))
                look.face = 3 + i;
    }
    fclose(f);
    look.face = within(look.face, 3 + ft_own_n);
    look.size = look.size < 0 || look.size > 8 ? 3 : look.size;
    look.space = within(look.space, 3);
    look.margin = within(look.margin, 3);
    look.paper = within(look.paper, 4);
}

static void look_write(void)
{
    FILE *f = fopen(HOME_DIR "/look.tmp", "w");
    if (!f)
        return;
    fprintf(f, "%d %d %d %d %d %d\n", look.face, look.size, look.space, look.margin, look.paper, look.list);
    if (look.face > 2)
        fprintf(f, "%s\n", ft_own[look.face - 3]);
    sh_put_in_place(f, HOME_DIR "/look.tmp", HOME_DIR "/look");
}

// ---- Head ----

static const char *head_title = "Ebook Reader";

static void draw_book_sign(int x, int y, uint32_t color)
{
    cui_rrect(c, x, y, 9, 14, 2, color);
    cui_rrect(c, x + 11, y, 9, 14, 2, color);
}

static void draw_head(void)
{
    char s[200];
    cui_rect(c, 0, 0, W, H, CUI_BG);
    cui_header(c, " ", fit(head_title, 25, 470, s, sizeof(s)), NULL, cui_batteryLevel());
    draw_book_sign(22, 23, CUI_WHITE);
}

// ---- Covers ----

typedef struct {
    char path[SH_PATH];
    long size;
    bool tried;
    uint32_t *px; // COVER_W x COVER_H, NULL: it has none
} Cover;

static Cover covers[24];
static int covers_next;

// px, of four bytes a point, made w x h over a colour: the average of what
// each point covers
static void shrink(const stbi_uc *from, int fw, int fh, uint32_t *to, int w, int h, uint32_t over)
{
    for (int y = 0; y < h; y++) {
        const int sy = (int64_t)y * fh / h;
        int ey = (int64_t)(y + 1) * fh / h;
        ey = ey > sy ? ey : sy + 1;
        for (int x = 0; x < w; x++) {
            const int sx = (int64_t)x * fw / w;
            int ex = (int64_t)(x + 1) * fw / w;
            ex = ex > sx ? ex : sx + 1;
            uint32_t r = 0, g = 0, b = 0, a = 0;
            const uint32_t n = (ex - sx) * (ey - sy);
            for (int v = sy; v < ey; v++) {
                const stbi_uc *p = from + ((size_t)v * fw + sx) * 4;
                for (int u = sx; u < ex; u++, p += 4) {
                    r += p[0];
                    g += p[1];
                    b += p[2];
                    a += p[3];
                }
            }
            const uint32_t color = CUI_RGB(r / n, g / n, b / n);
            to[y * w + x] = a / n > 250 ? color : cui_mix(over, color, a / n / 255.0f);
        }
    }
}

// A picture of the archive: larger than the card can give it, NULL
static stbi_uc *picture_get(Book *b, int number, int *w, int *h)
{
    size_t len;
    int n;
    stbi_uc *s = (stbi_uc *)zip_get(&b->zip, number, &len), *px = NULL;
    if (s && len < 0x7FFFFFFF && stbi_info_from_memory(s, len, w, h, &n) && *w > 0 && *h > 0 && (int64_t)*w * *h <= PICTURE_MAX)
        px = stbi_load_from_memory(s, len, w, h, &n, 4);
    free(s);
    return px;
}

static void cover_file(const ShBook *b, char *out, size_t room)
{
    char marks[SH_PATH];
    sh_marks_file(HOME_DIR "/covers", b, marks, sizeof(marks));
    marks[strlen(marks) - 6] = 0; // ".marks"
    snprintf(out, room, "%s", marks);
}

// Read once from the book, then from a small copy. An empty copy: no cover.
static uint32_t *cover_load(const ShBook *b)
{
    char file[SH_PATH], tmp[SH_PATH + 4];
    const size_t all = COVER_W * COVER_H * 4;
    uint32_t *px = malloc(all);
    if (!px)
        return NULL;
    cover_file(b, file, sizeof(file));
    FILE *f = fopen(file, "rb");
    if (f) {
        const size_t n = fread(px, 1, all, f);
        fclose(f);
        if (n == all)
            return px;
        if (n == 1) {
            free(px);
            return NULL;
        }
    }
    Book one;
    bool there = false;
    if (book_open(&one, b->path)) {
        int w, h;
        stbi_uc *p = one.cover >= 0 ? picture_get(&one, one.cover, &w, &h) : NULL;
        if (p) {
            shrink(p, w, h, px, COVER_W, COVER_H, CUI_WHITE);
            stbi_image_free(p);
            there = true;
        }
        book_close(&one);
    }
    snprintf(tmp, sizeof(tmp), "%s.t", file);
    if ((f = fopen(tmp, "wb"))) {
        fwrite(px, 1, there ? all : 1, f);
        const bool ok = !ferror(f);
        if (fclose(f) != 0 || !ok || rename(tmp, file) != 0)
            unlink(tmp);
    }
    if (!there) {
        free(px);
        px = NULL;
    }
    return px;
}

static Cover *cover_find(const ShBook *b)
{
    for (int i = 0; i < 24; i++)
        if (covers[i].tried && covers[i].size == b->size && !strcmp(covers[i].path, b->path))
            return &covers[i];
    return NULL;
}

static void cover_get(const ShBook *b)
{
    Cover *v = &covers[covers_next];
    covers_next = (covers_next + 1) % 24;
    free(v->px);
    snprintf(v->path, sizeof(v->path), "%s", b->path);
    v->size = b->size;
    v->px = cover_load(b);
    v->tried = true;
}

// true: it is not known yet whether it has one
static bool draw_cover(const ShBook *b, int x, int y, int w, int h)
{
    const Cover *v = cover_find(b);
    if (v && v->px) {
        for (int j = 0; j < h; j++) // half a point aside when made smaller
            for (int i = 0; i < w; i++) {
                const int fx = i * (COVER_W - 1) * 256 / (w - 1), fy = j * (COVER_H - 1) * 256 / (h - 1);
                const int px = fx >> 8, py = fy >> 8;
                const uint32_t *p = v->px + py * COVER_W + px;
                const int r = px < COVER_W - 1, d = py < COVER_H - 1 ? COVER_W : 0;
                page[(y + j) * W + x + i] = w == COVER_W ? *p : cui_mix(cui_mix(p[0], p[r], (fx & 255) / 255.0f), cui_mix(p[d], p[d + r], (fx & 255) / 255.0f), (fy & 255) / 255.0f);
            }
        return false;
    }
    // One made here, in a shade of the accent colour
    static const float shade[] = {0.85f, 0.45f, 0.62f, 0.30f, 0.72f};
    char lines[4][128], s[200];
    unsigned k = 0;
    for (const char *p = b->title; *p; p++)
        k = k * 31 + (unsigned char)*p;
    const uint32_t cloth = cui_mix(CUI_BG, CUI_ACCENT, shade[k % 5]);
    const int size = 16, left = x + w / 7 + 4;
    cui_rrect(c, x, y, w, h, 6, cloth);
    cui_rect(c, x + w / 14 + 2, y + 2, 2, h - 4, cui_mix(cloth, CUI_BG, 0.35f));
    clean(b->title, 0, s, sizeof(s));
    if (w <= 95) { // too small for a title: its first letter
        int one = 1;
        while ((s[one] & 0xC0) == 0x80)
            one++;
        s[one] = 0;
        cui_text(c, x + w * 4 / 7, y + h * 0.45f, s, 40, CUI_WHITE, CUI_CENTER);
        return !v;
    }
    const int n = cui_wrap(s, size, w - w / 7 - 8, lines, 4);
    for (int i = 0; i < n; i++)
        cui_text(c, left, y + h * 0.16f + i * (size + 4), fit(lines[i], size, w - w / 7 - 8, s, sizeof(s)), size, CUI_WHITE, CUI_LEFT);
    cui_line(c, left, y + h * 0.76f, left + w * 0.3f, y + h * 0.76f, 2, CUI_ACCENT_LIGHT);
    cui_text(c, left, y + h * 0.87f, fit(b->author, size, w - w / 7 - 8, s, sizeof(s)), size, CUI_WHITE, CUI_LEFT);
    return !v;
}

// ---- The book being read ----

static Book book;
static BkText text;
static Layout lay;
static int part, at_page;
static int *part_len; // letters of the parts read so far, 0: not yet
static struct Seen {
    int w, h; // -1: cannot be shown
} *seen;      // the size of each picture

static bool picture_size(const char *name, int *w, int *h)
{
    const int i = zip_find(&book.zip, name);
    if (i < 0 || !seen)
        return false;
    if (!seen[i].w) {
        size_t len;
        int n;
        stbi_uc *s = (stbi_uc *)zip_get(&book.zip, i, &len);
        seen[i].w = -1;
        if (s && len < 0x7FFFFFFF && stbi_info_from_memory(s, len, w, h, &n) && *w > 0 && *h > 0 && (int64_t)*w * *h <= PICTURE_MAX) {
            seen[i].w = *w;
            seen[i].h = *h;
        }
        free(s);
    }
    *w = seen[i].w;
    *h = seen[i].h;
    return *w > 0;
}

static void lay_part(void)
{
    const int margin = margins[look.margin];
    const LayLook k = {W - 2 * margin, PAGE_H, sizes[look.size], spaces[look.space], true, true, ft_width, picture_size};
    lay_free(&lay);
    lay_out(&lay, &text, &k);
}

static bool go_part(int p)
{
    BkText t;
    if (!book_read(&book, p, &t))
        return false;
    bk_text_free(&text);
    text = t;
    part = p;
    part_len[p] = t.len + 1;
    lay_part();
    at_page = 0;
    return true;
}

// A page with nothing in it: the file of a cover not shown, a part missing
static bool is_empty(void)
{
    return lay.n == 0;
}

static bool turn(int d)
{
    const int was = part, was_page = at_page;
    ft_found = ft_found_end = -1;
    if (d > 0 ? at_page + 1 < lay.pages_n : at_page > 0) {
        at_page += d;
        return true;
    }
    for (int p = part + d; p >= 0 && p < book.parts_n; p += d) {
        if (!go_part(p) || is_empty())
            continue;
        at_page = d > 0 ? 0 : lay.pages_n - 1;
        return true;
    }
    if (part != was)
        go_part(was);
    at_page = was_page;
    return false;
}

static void go_place(int p, int at)
{
    if (p < 0 || p >= book.parts_n)
        p = at = 0;
    if (p == part && text.text ? true : go_part(p))
        at_page = lay_page_of(&lay, at);
    if (is_empty())
        turn(1);
}

static float place_done(int p, int at)
{
    return book_progress(&book, p, at, part_len[p] - 1);
}

static int last_part; // with something in it

static bool at_end(void)
{
    return at_page + 1 >= lay.pages_n && part >= last_part; // nothing but empty parts after it
}

static float page_done(void) // at its end: the last page is 100%
{
    const int next = at_page + 1 < lay.pages_n ? lay_page_at(&lay, at_page + 1) : text.len;
    return at_end() ? 1 : book_progress(&book, part, at_page ? next : lay_page_at(&lay, at_page), text.len);
}

static int percent(float done, bool end) // 100 only at the end, 1 as soon as begun
{
    const int p = done * 100 + 0.5f;
    return end ? 100 : p > 99 ? 99 : p < 1 && done > 0 ? 1 : p;
}

static int chapter_at(int p, int at) // -1: before the first
{
    int is = -1;
    for (int i = 0; i < book.chapters_n; i++)
        if (book.chapters[i].part < p || (book.chapters[i].part == p && book.chapters[i].at <= at))
            is = i;
    return is;
}

// ---- A page drawn ----

static void draw_text_page(void)
{
    const uint32_t paper = papers[look.paper].paper, ink = papers[look.paper].ink, soft = papers[look.paper].soft;
    const int margin = margins[look.margin];
    cui_rect(c, 0, 0, W, H, paper);
    if (is_empty()) {
        cui_text(c, W / 2, 220, "There is no text here", 20, soft, CUI_CENTER);
        return;
    }
    for (int i = lay.pages[at_page]; i < lay_page_end(&lay, at_page); i++) {
        const LayLine *l = &lay.lines[i];
        const BkPara *p = &text.paras[l->para];
        const int y = PAGE_Y + l->y, x = margin + l->x;
        if (p->kind == BK_IMAGE) {
            char name[500];
            int w, h;
            snprintf(name, sizeof(name), "%.*s", p->len, text.text + p->at);
            stbi_uc *px = picture_get(&book, zip_find(&book.zip, name), &w, &h);
            const int tw = l->w, th = l->height;
            uint32_t *to = px && tw > 0 && th > 0 ? malloc((size_t)tw * th * 4) : NULL;
            if (to) {
                shrink(px, w, h, to, tw, th, look.paper < 2 ? CUI_RGB(235, 235, 232) : paper); // drawings are black on nothing
                for (int j = 0; j < th && y + j < H; j++)
                    memcpy(page + (y + j) * W + x, to + j * tw, tw * 4);
            }
            else
                cui_text(c, W / 2, y + th / 2, "This picture cannot be shown", 16, soft, CUI_CENTER);
            free(to);
            stbi_image_free(px);
            continue;
        }
        if (p->kind == BK_RULE) {
            cui_rect(c, x, y + l->height / 2, l->w, 1, soft);
            continue;
        }
        if (p->kind == BK_QUOTE)
            cui_rect(c, margin + sizes[look.size] / 2, y, 2, l->height, cui_mix(paper, soft, 0.5f));
        ft_line(c, &text, l, p, margin, y, W - 2 * margin, true, ink, PAGE_Y + PAGE_H + 6);
    }
}

static void draw_strip(void)
{
    const uint32_t paper = papers[look.paper].paper, soft = papers[look.paper].soft;
    char s[200], right[80];
    const int here = lay_page_at(&lay, at_page), ch = chapter_at(part, here);
    // The pages of the chapter, as far as they are in this part
    int from = 0, to = lay.pages_n;
    if (ch >= 0 && book.chapters[ch].part == part)
        from = lay_page_of(&lay, book.chapters[ch].at);
    if (ch + 1 < book.chapters_n && book.chapters[ch + 1].part == part && book.chapters[ch + 1].at > here) {
        to = lay_page_of(&lay, book.chapters[ch + 1].at);
        to += lay_page_at(&lay, to) < book.chapters[ch + 1].at; // it starts in the middle of that page
    }
    if (to <= at_page)
        to = at_page + 1;
    const float done = page_done();
    cui_rect(c, 0, 444, W, 36, paper);
    cui_rect(c, 24, 448, 592, 2, cui_mix(paper, soft, 0.35f));
    cui_rect(c, 24, 448, (int)(592 * done), 2, CUI_ACCENT);
    if (to - from > 1)
        snprintf(right, sizeof(right), "%d of %d in the chapter, %d%%", at_page - from + 1, to - from, percent(done, at_end()));
    else
        snprintf(right, sizeof(right), "%d%%", percent(done, at_end()));
    const int w = cui_text(c, 616, 465, right, 16, soft, CUI_RIGHT);
    cui_text(c, 24, 465, fit(ch >= 0 ? book.chapters[ch].title : book.title, 16, 576 - w, s, sizeof(s)), 16, soft, CUI_LEFT);
}

// The page after this one, made ready while this one is read
static struct {
    bool ready;
    int part, page;
    uint32_t px[W * H];
} ahead;

static void draw_page(void)
{
    if (ahead.ready && ahead.part == part && ahead.page == at_page) {
        memcpy(page, ahead.px, sizeof(page));
        return;
    }
    draw_text_page();
    draw_strip();
}

static void make_ahead(void)
{
    ahead.ready = false;
    if (at_page + 1 >= lay.pages_n)
        return;
    memcpy(under, page, sizeof(page));
    at_page++;
    draw_text_page();
    draw_strip();
    memcpy(ahead.px, page, sizeof(page));
    ahead.part = part;
    ahead.page = at_page--;
    ahead.ready = true;
    memcpy(page, under, sizeof(page));
}

// ---- Bookmarks ----

static ShMark marks[MARKS_MAX];
static int nmarks;
static char marks_path[SH_PATH];

static int mark_here(void) // the bookmark in this page, or -1
{
    const int from = at_page ? lay_page_at(&lay, at_page) : 0;
    const int to = at_page + 1 < lay.pages_n ? lay_page_at(&lay, at_page + 1) : text.len + 1;
    for (int i = 0; i < nmarks; i++)
        if (marks[i].part == part && marks[i].at >= from && marks[i].at < to)
            return i;
    return -1;
}

static void words_at(const BkText *t, int at, char *out, size_t room)
{
    size_t n = 0;
    for (const char *p = t->text + at; *p && n + 5 < room; p++)
        if (*p != '\n' || (n && out[n - 1] != ' '))
            out[n++] = *p == '\n' ? ' ' : *p;
    while (n && (out[n - 1] & 0xC0) == 0x80) // not half a letter
        n--;
    if (n && (unsigned char)out[n - 1] >= 0xC0)
        n--;
    out[n] = 0;
}

static void mark_remove(int i)
{
    memmove(&marks[i], &marks[i + 1], (nmarks - i - 1) * sizeof(ShMark));
    nmarks--;
}

static void mark_toggle(void)
{
    const int i = mark_here();
    if (i >= 0)
        mark_remove(i);
    else {
        ShMark m = {.part = part, .at = lay_page_at(&lay, at_page)};
        if (nmarks == MARKS_MAX) {
            tell("Too many", "A book can have 200 bookmarks. Take one away first.");
            return;
        }
        m.done = place_done(part, m.at);
        // From the first text of the page, not from a picture
        int first = lay.pages[at_page];
        while (first < lay_page_end(&lay, at_page) - 1 && text.paras[lay.lines[first].para].kind == BK_IMAGE)
            first++;
        if (lay.n && text.paras[lay.lines[first].para].kind != BK_IMAGE)
            words_at(&text, lay.lines[first].at, m.text, sizeof(m.text));
        int to = nmarks;
        while (to > 0 && (marks[to - 1].part > m.part || (marks[to - 1].part == m.part && marks[to - 1].at > m.at))) {
            marks[to] = marks[to - 1];
            to--;
        }
        marks[to] = m;
        nmarks++;
    }
    if (!sh_marks_write(marks_path, marks, nmarks))
        tell("Not saved", "The bookmark could not be written on the card.");
}

static void draw_ribbon(void)
{
    cui_rect(c, 592, 0, 18, 26, CUI_ACCENT);
    for (int i = 0; i < 9; i++) // its cut end
        cui_rect(c, 592 + i, 26, 18 - 2 * i, 0, CUI_ACCENT), cui_rect(c, 592 + 8 - i, 26 - (9 - i), 2 * i + 2 > 18 ? 18 : 2 * i + 2, 1, CUI_ACCENT);
    for (int i = 0; i < 8; i++) {
        cui_rect(c, 592, 26 + i, 9 - i, 1, CUI_ACCENT);
        cui_rect(c, 601 + i, 26 + i, 9 - i, 1, CUI_ACCENT);
    }
}

// ---- Find in the book ----

typedef struct {
    int part, at, end;
    float done;
    char text[110];
    char chapter[80];
} Found;

static Found found[FOUND_MAX];
static int nfound;
static char wanted[80];

static void find_all(void)
{
    char what[80];
    snprintf(what, sizeof(what), "%s", wanted);
    fold(what);
    nfound = 0;
    Uint32 last = 0;
    for (int p = 0; p < book.parts_n && nfound < FOUND_MAX && what[0]; p++) {
        BkText t;
        if (SDL_GetTicks() - last > 120) {
            char s[60];
            last = SDL_GetTicks();
            draw_head();
            cui_text(c, 320, 210, "Looking in the book", 22, CUI_WHITE, CUI_CENTER);
            cui_progress(c, 170, 240, 300, 10, (float)p / book.parts_n);
            snprintf(s, sizeof(s), nfound == 1 ? "%d place" : "%d places", nfound);
            cui_text(c, 320, 275, s, 17, CUI_GREY, CUI_CENTER);
            FOOT("B", "Stop");
            show();
            if (wait_key(0) == SW_BTN_B || quit)
                break;
        }
        if (!book_read(&book, p, &t))
            continue;
        part_len[p] = t.len + 1;
        char *low = strdup(t.text);
        if (low) {
            fold(low);
            for (int at = 0, k = 0, end; nfound < FOUND_MAX && (at = find_from(low, at, what, &end)) >= 0; at++) {
                while (k + 1 < t.paras_n && t.paras[k + 1].at <= at)
                    k++;
                if (k < t.paras_n && t.paras[k].kind == BK_IMAGE)
                    continue;
                Found *f = &found[nfound++];
                int from = at > 28 ? at - 28 : 0;
                if (k < t.paras_n && from < t.paras[k].at)
                    from = t.paras[k].at;
                while (from < at && from > (k < t.paras_n ? t.paras[k].at : 0) && t.text[from - 1] != ' ')
                    from++;
                f->part = p;
                f->at = at;
                f->end = end;
                f->done = place_done(p, at);
                words_at(&t, from, f->text, sizeof(f->text));
                const int ch = chapter_at(p, at);
                snprintf(f->chapter, sizeof(f->chapter), "%.76s", ch >= 0 ? book.chapters[ch].title : book.title);
            }
            free(low);
        }
        bk_text_free(&t);
    }
}

// ---- Chapters, bookmarks, find ----

// The parts not read yet, whose chapters are not placed: one at a time, for
// the rows on the screen. true: something changed
static bool place_one(int first, int shown)
{
    for (int i = first; i < first + shown && i < book.chapters_n; i++) {
        const int p = book.chapters[i].part;
        BkText t;
        if (part_len[p])
            continue;
        part_len[p] = 1;
        if (book_read(&book, p, &t)) {
            part_len[p] = t.len + 1;
            bk_text_free(&t);
        }
        return true;
    }
    return false;
}

// Any place in the book by its percentage, seen while it is chosen: for the
// long ones with no chapters. true: stay there
static bool percent_page(void)
{
    const int was_part = part, was_at = lay_page_at(&lay, at_page);
    int now = percent(page_done(), at_end()), there = now;
    while (!quit) {
        char s[20];
        draw_text_page();
        cui_rect(c, 0, 318, W, FOOT_Y - 318, CUI_BG);
        cui_text(c, 34, 350, "Go to", 21, CUI_WHITE, CUI_LEFT);
        snprintf(s, sizeof(s), "%d%%", now);
        cui_text(c, 606, 350, s, 28, CUI_WHITE, CUI_RIGHT);
        const int ch = chapter_at(part, lay_page_at(&lay, at_page));
        char title[200];
        if (ch >= 0)
            cui_text(c, 320, 350, fit(book.chapters[ch].title, 18, 380, title, sizeof(title)), 18, CUI_GREY, CUI_CENTER);
        cui_rrect(c, 34, 382, 572, 10, 5, CUI_TRACK);
        if (now)
            cui_rrect(c, 34, 382, now < 2 ? 10 : 572 * now / 100, 10, 5, CUI_ACCENT);
        cui_disc(c, 34 + 572 * now / 100, 387, 11, CUI_WHITE);
        FOOT("L/R", "By 1%", "UP/DOWN", "By 10%", "A", "Go there", "B", "Back");
        show();
        // The page follows when the number stays: with a key held down, reading
        // each one would come after
        const SDLKey k = wait_key(there == now ? -1 : 150);
        if ((k == SDLK_UNKNOWN || k == SW_BTN_A) && there != now) {
            float in;
            const int p = book_part_at(&book, now / 100.0f, &in);
            if (now >= 100) {
                go_place(last_part, 0);
                at_page = lay.pages_n ? lay.pages_n - 1 : 0;
            }
            else if (p == part || go_part(p))
                go_place(p, in * text.len);
            there = now;
        }
        if (k == SW_BTN_A)
            return true;
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        now += k == SW_BTN_RIGHT || k == SW_BTN_R1 ? 1 : k == SW_BTN_LEFT || k == SW_BTN_L1 ? -1 : k == SW_BTN_UP ? 10 : k == SW_BTN_DOWN ? -10 : 0;
        now = now < 0 ? 0 : now > 100 ? 100 : now;
    }
    go_place(was_part, was_at);
    return false;
}

static void contents_page(int tab)
{
    static const char *const names[] = {"Chapters", "Bookmarks", "Find"};
    int at[3] = {0, 0, 0}, first[3] = {0, 0, 0};
    const int now = chapter_at(part, at_page + 1 < lay.pages_n ? lay_page_at(&lay, at_page + 1) - 1 : text.len);
    at[0] = now < 0 ? 0 : now;
    first[0] = at[0] - 3;
    head_title = book.title;
    bool look_for = tab == 2;
    while (!quit) {
        if (look_for) {
            look_for = false;
            char s[80];
            snprintf(s, sizeof(s), "%s", wanted);
            if (keyboard("Find in the book", s, sizeof(s), strlen(s), NULL) && s[0]) {
                strcpy(wanted, s);
                find_all();
                at[2] = first[2] = 0;
            }
        }
        const int n = tab == 0 ? book.chapters_n : tab == 1 ? nmarks : nfound, shown = tab ? 4 : 8;
        char s[300], v[20];
        int *a = &at[tab], *f = &first[tab];
        if (*a >= n)
            *a = n ? n - 1 : 0;
        scroll_to(*a, f, shown, n);
        draw_head();
        for (int i = 0; i < 3; i++) {
            if (i == tab)
                cui_rrect(c, 20 + i * 202, 72, 196, 36, 10, CUI_ACCENT);
            cui_text(c, 118 + i * 202, 90, names[i], 19, i == tab ? CUI_WHITE : CUI_GREY, CUI_CENTER);
        }
        cui_rrect(c, 20, 118, 600, 306, 14, CUI_PANEL);
        if (!n) {
            cui_text(c, 320, 250, tab == 0 ? "This book has no list of chapters" : tab == 1 ? "No bookmarks yet" : wanted[0] ? "Not in this book" : "What are you looking for?", 21, CUI_WHITE, CUI_CENTER);
            cui_text(c, 320, 282, tab == 1 ? "SELECT puts one on the page you are reading" : tab == 2 ? "START opens the keyboard" : "SELECT goes to a percentage of it", 17, CUI_GREY, CUI_CENTER);
        }
        for (int i = 0; i < shown && *f + i < n; i++) {
            const int k = *f + i;
            const bool sel = k == *a;
            const uint32_t soft = sel ? CUI_WHITE : CUI_GREY;
            if (tab == 0) {
                const BkChapter *ch = &book.chapters[k];
                const int cy = 139 + i * 37, in = 42 + (ch->level > 3 ? 3 : ch->level) * 18;
                if (sel)
                    cui_rrect(c, 24, cy - 17, 592, 35, 10, CUI_ACCENT);
                snprintf(v, sizeof(v), "%d%%", percent(place_done(ch->part, ch->at < 0 ? 0 : ch->at), false));
                int w = cui_text(c, 600, cy, v, 16, soft, CUI_RIGHT);
                w = w < 40 ? 40 : w;
                if (k == now)
                    w += 14 + cui_text(c, 588 - w, cy, "You are here", 16, sel ? CUI_WHITE : CUI_ACCENT_LIGHT, CUI_RIGHT);
                cui_text(c, in, cy, fit(ch->title, 20, 584 - w - in, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
                continue;
            }
            const int cy = 156 + i * 74;
            char chapter[90];
            if (sel)
                cui_rrect(c, 24, cy - 35, 592, 70, 10, CUI_ACCENT);
            const float done = tab == 1 ? marks[k].done : found[k].done;
            const int ch = tab == 1 ? chapter_at(marks[k].part, marks[k].at) : -1;
            snprintf(chapter, sizeof(chapter), "%.80s", tab == 2 ? found[k].chapter : ch >= 0 ? book.chapters[ch].title : book.title);
            snprintf(v, sizeof(v), "%d%%", percent(done, false));
            cui_text(c, 600, cy - 14, v, 16, soft, CUI_RIGHT);
            cui_text(c, 42, cy - 14, fit(chapter, 16, 490, s, sizeof(s)), 16, soft, CUI_LEFT);
            cui_text(c, 42, cy + 13, fit(tab == 1 ? marks[k].text : found[k].text, 20, 560, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
        }
        draw_scroll(*f, shown, n, 126, 290);
        if (tab == 0)
            FOOT("A", "Open", "L/R", "Tabs", "SELECT", "Go to %", "B", "Back");
        else if (tab == 1)
            FOOT("A", "Open", "X", "Remove", "L/R", "Tabs", "B", "Back");
        else
            FOOT("A", "Go there", "START", "Find", "L/R", "Tabs", "B", "Back");
        show();
        SDLKey k;
        do
            k = wait_key(tab == 0 ? 0 : -1);
        while (k == SDLK_UNKNOWN && tab == 0 && !quit && !place_one(*f, shown) && (k = wait_key(-1)) == SDLK_UNKNOWN);
        if (k == SDLK_UNKNOWN)
            continue;
        if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_L1 || k == SW_BTN_R1)
            tab = (tab + (k == SW_BTN_L1 ? 2 : 1)) % 3;
        else if (k == SW_BTN_START) {
            tab = 2;
            look_for = true;
        }
        else if (k == SW_BTN_SELECT && tab == 0) {
            if (percent_page())
                break;
        }
        else if (k == SW_BTN_X && tab == 1 && n) {
            if (ask("Remove the bookmark?", marks[*a].text, "Remove")) {
                mark_remove(*a);
                sh_marks_write(marks_path, marks, nmarks);
            }
        }
        else if (k == SW_BTN_A && n) {
            if (tab == 0) {
                const BkChapter *ch = &book.chapters[*a];
                go_place(ch->part, 0); // its part read, its place is known
                go_place(ch->part, ch->at < 0 ? 0 : ch->at);
            }
            else if (tab == 1)
                go_place(marks[*a].part, marks[*a].at);
            else {
                go_place(found[*a].part, found[*a].at);
                ft_found = found[*a].at;
                ft_found_end = found[*a].end;
                ahead.ready = false;
            }
            break;
        }
        else
            move(k, a, n, shown);
    }
    head_title = "Ebook Reader";
}

// ---- The look, over the page it changes ----

static void look_page(void)
{
    static const char *const labels[] = {"Font", "Size", "Space between lines", "Margins", "Page"};
    int row = 1;
    while (!quit) {
        const int at = lay_page_at(&lay, at_page);
        char v[5][20];
        draw_text_page();
        cui_rect(c, 0, 190, W, 242, CUI_BG);
        snprintf(v[0], 20, "%.19s", look.face < 3 ? face_names[look.face] : ft_own[look.face - 3]);
        if (look.face > 2 && strrchr(v[0], '.'))
            *strrchr(v[0], '.') = 0;
        snprintf(v[1], 20, "%d", sizes[look.size]);
        snprintf(v[2], 20, "%s", space_names[look.space]);
        snprintf(v[3], 20, "%s", margin_names[look.margin]);
        for (int i = 0; i < 5; i++) {
            const int cy = 216 + i * 44;
            if (i == row)
                cui_rrect(c, 16, cy - 20, 608, 40, 10, CUI_ACCENT);
            cui_text(c, 34, cy, labels[i], 21, CUI_WHITE, CUI_LEFT);
            const uint32_t soft = i == row ? CUI_WHITE : CUI_GREY;
            if (i < 4) {
                cui_chevron(c, 430, cy, -1, soft);
                cui_chevron(c, 596, cy, 1, soft);
                char s[40];
                cui_text(c, 513, cy, fit(v[i], 20, 146, s, sizeof(s)), 20, soft, CUI_CENTER);
                continue;
            }
            for (int k = 0; k < 4; k++) {
                const int x = 404 + k * 52;
                if (k == look.paper)
                    cui_rrect(c, x - 3, cy - 17, 50, 34, 9, i == row ? CUI_WHITE : CUI_ACCENT_LIGHT);
                cui_rrect(c, x, cy - 14, 44, 28, 7, papers[k].paper);
                cui_text(c, x + 22, cy, "Aa", 17, papers[k].ink, CUI_CENTER);
            }
        }
        FOOT("L/R", "Change", "B", "Back");
        show();
        const SDLKey k = wait_key(-1);
        if (k == SW_BTN_B || k == SW_BTN_Y || k == SW_BTN_MENU)
            break;
        if (k == SW_BTN_UP || k == SW_BTN_DOWN) {
            row = (row + (k == SW_BTN_UP ? 4 : 1)) % 5;
            continue;
        }
        const int d = k == SW_BTN_RIGHT || k == SW_BTN_R1 || k == SW_BTN_A ? 1 : k == SW_BTN_LEFT || k == SW_BTN_L1 ? -1 : 0;
        if (!d)
            continue;
        if (row == 0)
            look.face = (look.face + d + 3 + ft_own_n) % (3 + ft_own_n);
        else if (row == 1) {
            const int to = look.size + d;
            if (to < 0 || to > 8)
                continue;
            look.size = to;
        }
        else if (row == 2)
            look.space = (look.space + d + 3) % 3;
        else if (row == 3)
            look.margin = (look.margin + d + 3) % 3;
        else
            look.paper = (look.paper + d + 4) % 4;
        ahead.ready = false;
        if (row == 4)
            continue;
        if (row < 2) {
            ft_forget();
            ft_face = look.face;
        }
        lay_part();
        at_page = lay_page_of(&lay, at);
    }
    look_write();
}

// ---- Reading ----

static bool save_place(ShBook *b)
{
    b->part = part;
    b->at = lay_page_at(&lay, at_page);
    b->done = page_done();
    if (at_end())
        b->finished = true;
    if (sh_write(&shelf, HOME_DIR "/library"))
        return true;
    fprintf(stderr, "library: %s\n", strerror(errno));
    return false;
}

static void message(const char *line, const char *small)
{
    char s[300];
    draw_head();
    cui_text(c, 320, 225, line, 23, CUI_WHITE, CUI_CENTER);
    cui_text(c, 320, 262, fit(small, 17, 560, s, sizeof(s)), 17, CUI_GREY, CUI_CENTER);
    show();
}

static void draw_bar(void)
{
    char s[300];
    memmove(page + 56 * W, page, 376 * W * sizeof(uint32_t)); // the page goes down under it
    cui_rect(c, 0, 0, W, 56, CUI_HEAD);
    cui_text(c, 24, 28, fit(book.title, 22, 500, s, sizeof(s)), 22, CUI_WHITE, CUI_LEFT);
    cui_battery(c, W - 18, cui_batteryLevel());
    FOOT("X", "Chapters", "Y", "Look", "SELECT", "Bookmark", "B", "Close");
}

static bool read_book(ShBook *b)
{
    message("Opening the book", b->title);
    if (!book_open(&book, b->path)) {
        tell("Not opened", "This book cannot be read: the file is damaged, protected, or of another kind.");
        return false;
    }
    part_len = calloc(book.parts_n + 1, sizeof(int));
    seen = calloc(book.zip.n + 1, sizeof(*seen));
    part = at_page = 0;
    last_part = book_last_part(&book);
    ahead.ready = false;
    wanted[0] = nfound = 0;
    ft_found = ft_found_end = -1;
    ft_face = look.face;
    sh_marks_file(HOME_DIR "/marks", b, marks_path, sizeof(marks_path));
    nmarks = sh_marks_read(marks_path, marks, MARKS_MAX);
    if (part_len)
        go_place(b->part, b->at);
    bool bar = true, save = false;
    if (b->read != shelf.last || !b->read || b->off) {
        b->read = ++shelf.last;
        b->off = false; // opened from File Explorer: back on the shelf
        save = true;
    }
    while (!quit && part_len) {
        draw_page();
        if (bar)
            draw_bar();
        else if (mark_here() >= 0)
            draw_ribbon();
        show();
        // While it is read: the next one made ready, the place written
        SDLKey k = wait_key(bar && !save ? -1 : 120);
        if (k == SDLK_UNKNOWN && !quit) {
            if (!bar) {
                if (mark_here() >= 0) // without the ribbon
                    draw_page();
                make_ahead();
            }
            k = wait_key(save ? 1200 : -1);
            if (k == SDLK_UNKNOWN && !quit) {
                save_place(b);
                save = false;
                k = wait_key(-1);
            }
        }
        const bool next = k == SW_BTN_A || k == SW_BTN_RIGHT || k == SW_BTN_DOWN || k == SW_BTN_R1;
        if (next || k == SW_BTN_LEFT || k == SW_BTN_UP || k == SW_BTN_L1) {
            bar = false;
            if (turn(next ? 1 : -1))
                save = true;
            else if (next)
                tell("The end", "This is the last page of the book.");
        }
        else if (k == SW_BTN_L2 || k == SW_BTN_R2) { // the chapters
            const int ch = chapter_at(part, at_page + 1 < lay.pages_n ? lay_page_at(&lay, at_page + 1) - 1 : text.len);
            int to = k == SW_BTN_R2 ? ch + 1 : ch;
            // Back: to the start of this one first, then to the one before
            while (k == SW_BTN_L2 && to > 0 && book.chapters[to].part == part && lay_page_of(&lay, book.chapters[to].at) == at_page)
                to--;
            if (to >= 0 && to < book.chapters_n) {
                go_place(book.chapters[to].part, 0);
                go_place(book.chapters[to].part, book.chapters[to].at < 0 ? 0 : book.chapters[to].at);
                bar = false;
                save = true;
            }
        }
        else if (k == SW_BTN_X) {
            contents_page(0);
            bar = false;
            save = true;
        }
        else if (k == SW_BTN_Y) {
            look_page();
            bar = false;
            save = true;
        }
        else if (k == SW_BTN_SELECT) {
            mark_toggle();
            bar = false;
        }
        else if (k == SW_BTN_START)
            bar = !bar;
        else if (k == SW_BTN_B || k == SW_BTN_MENU)
            break;
    }
    if (part_len && !save_place(b) && !quit)
        tell("Not saved", "Your place in the book could not be written: the card may be full.");
    bk_text_free(&text);
    lay_free(&lay);
    book_close(&book);
    free(part_len);
    free(seen);
    part_len = NULL;
    seen = NULL;
    return true;
}

// ---- The shelf ----

static char filter[60];
static int *shown_books, nshown;

static const char *state_of(const ShBook *b, char *s, size_t room)
{
    if (b->finished)
        return "Finished";
    if (!b->read)
        return "New";
    snprintf(s, room, "%d%%", percent(b->done, false));
    return s;
}

static void choose_shown(void)
{
    char want[60], t[330];
    snprintf(want, sizeof(want), "%s", filter);
    fold(want);
    nshown = 0;
    free(shown_books);
    shown_books = malloc((shelf.n + 1) * sizeof(int));
    for (int i = 0; shown_books && i < sh_count(&shelf); i++) {
        snprintf(t, sizeof(t), "%s\n%s", shelf.book[i].title, shelf.book[i].author);
        fold(t);
        if (!shelf.book[i].off && (!want[0] || find_from(t, 0, want, NULL) >= 0))
            shown_books[nshown++] = i;
    }
}

static bool waiting(const char *name)
{
    static Uint32 last;
    if (!last || SDL_GetTicks() - last > 150) {
        last = SDL_GetTicks();
        message("Looking at the new books", name);
        wait_key(0);
    }
    return !quit;
}

static void from_old(ShBook *n, Book *b)
{
    int p, at;
    BkText t;
    if (!sh_old_place(b, n->path, OLD_DIR "/books", &p, &at) || (!p && !at) || !book_read(b, p, &t))
        return;
    n->part = p;
    n->at = at;
    n->done = book_progress(b, p, at, t.len);
    n->read = ++shelf.last;
    bk_text_free(&t);
}

static void old_last_book(void) // the one it had open: first on the shelf
{
    char line[SH_PATH + 20];
    FILE *f = fopen(OLD_DIR "/activity", "r");
    while (f && fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        const int i = strncmp(line, "book_path=", 10) ? -1 : sh_find(&shelf, line + 10);
        if (i >= 0 && shelf.book[i].read)
            shelf.book[i].read = ++shelf.last;
    }
    if (f)
        fclose(f);
}

static void look_at_card(void)
{
    const bool first = access(HOME_DIR "/library", F_OK) != 0;
    const int was = shelf.n;
    sh_opened = from_old; // each new one: some can be opened before the shelf is seen
    for (int i = 0; i < shelf.n; i++)
        shelf.book[i].here = false;
    const bool whole = sh_look(&shelf, BOOKS_DIR, 4, waiting);
    if (first)
        old_last_book();
    for (int i = 0; i < shelf.n; i++) // opened from another folder
        if (!shelf.book[i].here && shelf.book[i].read && access(shelf.book[i].path, F_OK) == 0)
            shelf.book[i].here = true;
    sh_sort(&shelf);
    // The bookmarks of a book with another name are already under the new one:
    // the shelf has to know it too, or the next change looks for the old one
    if (shelf.changed || (whole && (first || shelf.n != was)))
        shelf.changed = !sh_write(&shelf, HOME_DIR "/library");
    choose_shown();
}

static bool draw_state(const ShBook *b, int x, int cy, int size, bool sel, int align)
{
    char s[20];
    cui_text(c, x, cy, state_of(b, s, sizeof(s)), size, sel ? CUI_WHITE : CUI_GREY, align);
    return true;
}

// The card of the book to go on with, then the others four in a row
static const ShBook *draw_covers(int at, int first, bool card)
{
    const ShBook *missing = NULL;
    char s[300], v[20];
    for (int slot = 0; slot < 2; slot++) {
        const int row = first + slot, y = 72 + slot * 180;
        if (card && row == 0) {
            const ShBook *b = &shelf.book[shown_books[0]];
            const bool sel = at == 0;
            cui_rrect(c, 20, y, 600, 172, 14, sel ? CUI_ACCENT : CUI_PANEL);
            if (draw_cover(b, 34, y + 10, COVER_W, COVER_H))
                missing = b;
            const uint32_t soft = sel ? CUI_WHITE : CUI_GREY;
            cui_text(c, 158, y + 34, "Go on reading", 16, soft, CUI_LEFT);
            cui_text(c, 158, y + 66, fit(b->title, 26, 440, s, sizeof(s)), 26, CUI_WHITE, CUI_LEFT);
            cui_text(c, 158, y + 97, fit(b->author, 18, 440, s, sizeof(s)), 18, soft, CUI_LEFT);
            const int p = percent(b->done, b->finished && b->done > 0.99f);
            cui_rrect(c, 158, y + 128, 370, 8, 4, sel ? cui_mix(CUI_ACCENT, CUI_BG, 0.45f) : CUI_TRACK);
            cui_rrect(c, 158, y + 128, p < 3 ? 10 : 370 * p / 100, 8, 4, sel ? CUI_WHITE : CUI_ACCENT);
            snprintf(v, sizeof(v), "%d%%", p);
            cui_text(c, 600, y + 132, v, 18, CUI_WHITE, CUI_RIGHT);
            continue;
        }
        for (int k = 0; k < 4; k++) {
            const int i = card ? 1 + (row - 1) * 4 + k : row * 4 + k, x = 20 + k * 150;
            if (i >= nshown)
                break;
            const ShBook *b = &shelf.book[shown_books[i]];
            const bool sel = i == at;
            if (sel)
                cui_rrect(c, x, y, 150, 174, 12, CUI_ACCENT);
            if (draw_cover(b, x + 35, y + 8, 80, 119) && !missing)
                missing = b;
            cui_text(c, x + 75, y + 142, fit(b->title, 16, 134, s, sizeof(s)), 16, CUI_WHITE, CUI_CENTER);
            draw_state(b, x + 75, y + 161, 16, sel, CUI_CENTER);
        }
    }
    return missing;
}

static void draw_books_list(int at, int first)
{
    char s[300];
    cui_rrect(c, 20, 72, 600, 352, 14, CUI_PANEL);
    for (int i = 0; i < 6 && first + i < nshown; i++) {
        const ShBook *b = &shelf.book[shown_books[first + i]];
        const int cy = 105 + i * 57;
        const bool sel = first + i == at;
        if (sel)
            cui_rrect(c, 24, cy - 27, 592, 54, 10, CUI_ACCENT);
        cui_text(c, 42, b->author[0] ? cy - 10 : cy, fit(b->title, 20, 460, s, sizeof(s)), 20, CUI_WHITE, CUI_LEFT);
        cui_text(c, 42, cy + 14, fit(b->author, 16, 460, s, sizeof(s)), 16, sel ? CUI_WHITE : CUI_GREY, CUI_LEFT);
        draw_state(b, 598, cy, 17, sel, CUI_RIGHT);
    }
    draw_scroll(first, 6, nshown, 80, 336);
}

static void put_all_back(void)
{
    for (int i = 0; i < shelf.n; i++)
        shelf.book[i].off = false;
    sh_write(&shelf, HOME_DIR "/library");
}

static void book_actions(ShBook *b)
{
    char off[20];
    const int gone = sh_off(&shelf);
    snprintf(off, sizeof(off), "%d book%s", gone, gone == 1 ? "" : "s");
    const Choice l[] = {{.label = "Read"}, {.label = "Read from the start"}, {.label = b->finished ? "Not finished yet" : "Mark as finished"}, {.label = "As if never opened", .off = !b->read && !b->finished}, {.label = "Take off the shelf"}, {.label = "Put back the ones taken off", .right = off}};
    const int a = menu(b->title, NULL, l, gone ? 6 : 5, 0);
    if (a == 4)
        b->off = ask("Take it off the shelf?", "The book stays on the card, with your place and your bookmarks. X puts it back.", "Take off");
    if (a == 5) {
        put_all_back();
        return;
    }
    if (a == 2)
        b->finished = !b->finished;
    if (a == 1 || a == 3)
        b->part = b->at = b->done = 0;
    if (a == 1)
        b->finished = false;
    if (a == 3)
        b->read = b->finished = 0;
    if (a == 0 || a == 1)
        read_book(b);
    else if (a > 0)
        sh_write(&shelf, HOME_DIR "/library");
}

static void shelf_page(void)
{
    int at = 0, first = 0;
    BackKey back = {0};
    while (!quit) {
        const bool list = look.list, card = !list && nshown && !filter[0] && shelf.book[shown_books[0]].read;
        const int row = list ? at : card ? (at + 3) / 4 : at / 4;
        const int rows = list ? nshown : card ? 1 + (nshown + 2) / 4 : (nshown + 3) / 4;
        const ShBook *missing = NULL;
        scroll_to(row, &first, list ? 6 : 2, rows);
        draw_head();
        const bool all_off = !nshown && !filter[0] && sh_off(&shelf);
        if (!nshown) {
            cui_text(c, 320, 210, filter[0] ? "No book has that in its title" : all_off ? "The shelf is empty" : "No books yet", 23, CUI_WHITE, CUI_CENTER);
            cui_text(c, 320, 246, filter[0] ? "B shows all of them again" : all_off ? "All the books were taken off, and are still on the card" : "Put them in the folder Media/Books of the card:", 18, CUI_GREY, CUI_CENTER);
            if (!filter[0] && !all_off)
                cui_text(c, 320, 272, "epub, txt, md and html files", 18, CUI_GREY, CUI_CENTER);
        }
        else if (list)
            draw_books_list(at, first);
        else {
            missing = draw_covers(at, first, card);
            draw_scroll(first, 2, rows, 76, 344);
        }
        if (nshown)
            FOOT("A", "Read", "X", "Actions", "Y", list ? "Covers" : "List", "START", "Find", "B", filter[0] ? "All" : "Exit");
        else if (all_off)
            FOOT("X", "Put them back", "B", "Exit");
        else
            FOOT("B", filter[0] ? "All the books" : "Exit");
        show();
        const SDLKey k = wait_key(missing ? 0 : -1);
        if (k == SDLK_UNKNOWN) {
            if (missing)
                cover_get(missing);
            continue;
        }
        if (k == SW_BTN_MENU || (k == SW_BTN_B && back_leaves(&back, SDL_GetTicks(), !filter[0])))
            return;
        if (k == SW_BTN_B && !filter[0])
            continue;
        if (k == SW_BTN_B || k == SW_BTN_START) {
            char s[60];
            snprintf(s, sizeof(s), "%s", filter);
            if (k == SW_BTN_B)
                filter[0] = 0;
            else if (shelf.n && keyboard("Find a title or an author", s, sizeof(s), strlen(s), NULL))
                strcpy(filter, s);
            choose_shown();
            at = first = 0;
            continue;
        }
        if (all_off && k == SW_BTN_X) {
            put_all_back();
            choose_shown();
        }
        if (!nshown || all_off)
            continue;
        if (k == SW_BTN_Y) {
            look.list = !look.list;
            look_write();
            first = 0;
        }
        else if (k == SW_BTN_A || k == SW_BTN_X) {
            char path[SH_PATH];
            ShBook *b = &shelf.book[shown_books[at]];
            strcpy(path, b->path);
            if (k == SW_BTN_A)
                read_book(b);
            else
                book_actions(b);
            back_leaves(&back, SDL_GetTicks(), false); // the B that closed it
            sh_sort(&shelf);
            choose_shown();
            const int was = at < nshown ? at : nshown ? nshown - 1 : 0;
            at = shelf.n && sh_find(&shelf, path) >= 0 && shelf.book[sh_find(&shelf, path)].off ? was : 0; // taken off: the one after it
            for (int i = first = 0; i < nshown; i++)
                if (!strcmp(shelf.book[shown_books[i]].path, path))
                    at = i;
        }
        else if (list)
            move(k, &at, nshown, 6);
        else if (k == SW_BTN_LEFT)
            at = at ? at - 1 : nshown - 1;
        else if (k == SW_BTN_RIGHT)
            at = at < nshown - 1 ? at + 1 : 0;
        else if (k == SW_BTN_DOWN && row < rows - 1)
            at = card && !at ? 1 : at + 4 < nshown ? at + 4 : nshown - 1;
        else if (k == SW_BTN_UP && row > 0)
            at = at < 4 + card ? 0 + (card ? 0 : at) : at - 4;
        else if (k == SW_BTN_R1 || k == SW_BTN_L1) {
            at += k == SW_BTN_R1 ? 8 : -8;
            at = at < 0 ? 0 : at >= nshown ? nshown - 1 : at;
        }
    }
}

int main(int argc, char *argv[])
{
    static const char *const dirs[] = {STATES_DIR, HOME_DIR, HOME_DIR "/covers", HOME_DIR "/marks", MEDIA_DIR, BOOKS_DIR};
    char *path;
    for (int i = 0; i < 6; i++)
        mkdir(dirs[i], 0755);
    if (!app_open())
        return 1;
    ft_look_for_own();
    look_read();
    sh_read(&shelf, HOME_DIR "/library");
    sh_marks = HOME_DIR "/marks";
    if (argc > 1 && (path = realpath(argv[1], NULL))) { // one asked for: it alone
        int i = sh_find(&shelf, path);
        struct stat st;
        ShBook *b = i >= 0 ? &shelf.book[i] : sh_new(&shelf, path);
        if (b && i < 0 && stat(path, &st) == 0) {
            Book one;
            const char *base = strrchr(path, '/');
            snprintf(b->title, sizeof(b->title), "%.199s", base ? base + 1 : path);
            b->size = st.st_size;
            if (book_open(&one, path)) {
                strcpy(b->title, one.title);
                snprintf(b->author, sizeof(b->author), "%.*s", (int)sizeof(b->author) - 1, one.author);
                sh_clean(b->title);
                sh_clean(b->author);
                from_old(b, &one);
                book_close(&one);
            }
            b = sh_moved(&shelf);
        }
        for (int k = 0; k < shelf.n; k++) // the others are not looked for: kept
            shelf.book[k].here = true;
        if (!b)
            tell("Not opened", "The names of its folders are too long.");
        else {
            read_book(b);
        }
        free(path);
    }
    else {
        look_at_card();
        shelf_page();
    }
    sh_free(&shelf);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
