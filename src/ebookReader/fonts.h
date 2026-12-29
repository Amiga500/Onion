#ifndef EBOOK_FONTS_H__
#define EBOOK_FONTS_H__

// The letters of a page: fonts to read, not the menus' one. Each letter is
// drawn from its font once and kept.

#include <SDL/SDL_ttf.h>
#include <dirent.h>

#include "layout.h"
#include "theme/render/canvas_ui.h"

#ifndef FONTS_DIR // the system's: the PDF Reader uses them too
#define FONTS_DIR "/mnt/SDCARD/.tmp_update/res/fonts"
#endif
#ifndef FT_ASIAN_PATH
#define FT_ASIAN_PATH "/mnt/SDCARD/miyoo/app/MicrosoftYaHeiGB.ttf"
#endif
#define FT_SIZES 12

typedef struct {
    uint32_t key; // letter, style and size; 0: empty
    float advance;
    int16_t x, y, w, h; // y: from the top of the line of letters
    uint8_t *alpha;     // NULL until it is drawn
} FtLetter;

#define FT_KEPT 4096
static FtLetter ft_kept[FT_KEPT];
static int ft_face;

typedef struct {
    int size, file;
    TTF_Font *font;
} FtFont;
static FtFont ft_open[FT_SIZES * 4];

static const char *const ft_names[] = {"serif.ttf", "serif-bold.ttf", "serif-italic.ttf", "sans.ttf", "sans-bold.ttf", "sans-italic.ttf", "DejaVuSansMono.ttf", CUI_FONT_FALLBACK, FT_ASIAN_PATH};
#define FT_MONO 6
#define FT_ANY 7
#define FT_ASIAN 8 // more even than the one above, with fewer letters
#define FT_OWN 9 // from here: the ones of who reads, in FONTS_OWN

#ifndef FONTS_OWN
#define FONTS_OWN "/mnt/SDCARD/Media/Books/Fonts"
#endif
static char ft_own[8][100]; // names of their files
static int ft_own_n;

static int ft_by_name(const void *a, const void *b)
{
    return strcasecmp(a, b);
}

static void ft_look_for_own(void)
{
    DIR *d = opendir(FONTS_OWN);
    struct dirent *e;
    while (d && ft_own_n < 8 && (e = readdir(d))) {
        const char *dot = strrchr(e->d_name, '.');
        if (dot && e->d_name[0] != '.' && strlen(e->d_name) < sizeof(ft_own[0]) && (!strcasecmp(dot, ".ttf") || !strcasecmp(dot, ".otf")))
            strcpy(ft_own[ft_own_n++], e->d_name);
    }
    if (d)
        closedir(d);
    qsort(ft_own, ft_own_n, sizeof(ft_own[0]), ft_by_name);
}

static int ft_file(int style) // of the face in use
{
    if (style & BK_CODE || ft_face == 2)
        return FT_MONO;
    return ft_face > 2 ? FT_OWN + ft_face - 3 : ft_face * 3 + (style & BK_BOLD ? 1 : style & BK_ITALIC ? 2 : 0);
}

static TTF_Font *ft_font(int file, int size)
{
    char path[300];
    for (size_t i = 0; i < sizeof(ft_open) / sizeof(*ft_open); i++) {
        FtFont *f = &ft_open[i];
        if (f->size == size && f->file == file)
            return f->font;
        if (f->size)
            continue;
        f->size = size;
        f->file = file;
        if (file >= FT_OWN)
            snprintf(path, sizeof(path), "%s/%s", FONTS_OWN, ft_own[file - FT_OWN]);
        else
            snprintf(path, sizeof(path), "%s%s", ft_names[file][0] == '/' ? "" : FONTS_DIR "/", ft_names[file]);
        f->font = TTF_OpenFont(path, size);
        if (!f->font && (file == FT_MONO || file >= FT_OWN)) // damaged, or not there
            f->font = TTF_OpenFont(FONTS_DIR "/sans.ttf", size);
        return f->font;
    }
    return NULL;
}

// Another size or face: what was kept goes
static void ft_forget(void)
{
    for (int i = 0; i < FT_KEPT; i++)
        free(ft_kept[i].alpha);
    memset(ft_kept, 0, sizeof(ft_kept));
    for (size_t i = 0; i < sizeof(ft_open) / sizeof(*ft_open); i++)
        if (ft_open[i].font)
            TTF_CloseFont(ft_open[i].font);
    memset(ft_open, 0, sizeof(ft_open));
}

static TTF_Font *ft_for(uint32_t u, int style, int size)
{
    TTF_Font *f = ft_font(ft_file(style), size);
    if (f && u < 0x10000 && (u < 0x80 || TTF_GlyphIsProvided(f, u)))
        return f;
    if (lay_is_asian(u)) {
        TTF_Font *asian = ft_font(FT_ASIAN, size);
        if (asian && u < 0x10000 && TTF_GlyphIsProvided(asian, u))
            return asian;
    }
    TTF_Font *any = ft_font(FT_ANY, size); // the menus' font has many more
    return any && u < 0x10000 && (!f || TTF_GlyphIsProvided(any, u)) ? any : f;
}

static bool ft_arabic(uint32_t u) // Arabic, Hebrew
{
    return (u >= 0x590 && u < 0x900) || (u >= 0xFB1D && u < 0xFE00) || (u >= 0xFE70 && u < 0xFEFF);
}

static FtLetter *ft_letter(uint32_t u, int style, int size)
{
    const uint32_t key = u | (uint32_t)(style & 7) << 21 | (uint32_t)(size & 63) << 24 | 1u << 30;
    FtLetter *l = &ft_kept[(key * 2654435761u) >> 20];
    if (l->key == key)
        return l;
    free(l->alpha);
    memset(l, 0, sizeof(*l));
    l->key = key;
    l->advance = size / 2;
    TTF_Font *f = ft_for(u, style, size);
    int a = 0;
    if (f && TTF_GlyphMetrics(f, u < 0x10000 ? u : 0xFFFD, NULL, NULL, NULL, NULL, &a) == 0)
        l->advance = a;
    if ((u >= 0x300 && u < 0x370) || (u >= 0x200B && u < 0x2010) || u == 0xFEFF)
        l->advance = 0; // written over the letter before
    if (ft_arabic(u) && (f = ft_font(FT_ANY, size))) { // drawn a word at a time: here as if alone, never narrower
        const char s[4] = {u < 0x800 ? 0xC0 | u >> 6 : 0xE0 | u >> 12, u < 0x800 ? 0x80 | (u & 63) : 0x80 | (u >> 6 & 63), u < 0x800 ? 0 : 0x80 | (u & 63), 0};
        if (TTF_SizeUTF8(f, s, &a, NULL) == 0)
            l->advance = a;
    }
    return l;
}

static float ft_width(uint32_t u, int style, int size)
{
    return ft_letter(u, style, size)->advance;
}

static void ft_draw_letter(FtLetter *l, uint32_t u, int style, int size)
{
    TTF_Font *f = ft_for(u, style, size), *base = ft_font(ft_file(0), size);
    int left = 0;
    if (!f || !base)
        return;
    TTF_GlyphMetrics(f, u < 0x10000 ? u : 0xFFFD, &left, NULL, NULL, NULL, NULL);
    if (style & BK_CODE || ft_face > 1) // one file for all the styles
        TTF_SetFontStyle(f, (style & BK_BOLD ? TTF_STYLE_BOLD : 0) | (style & BK_ITALIC ? TTF_STYLE_ITALIC : 0));
    SDL_Surface *s = TTF_RenderUNICODE_Blended(f, (const Uint16[]){u < 0x10000 ? u : 0xFFFD, 0}, (SDL_Color){255, 255, 255, 0});
    if (!s)
        return;
    if ((l->alpha = malloc(s->w * s->h + 1))) {
        SDL_PixelFormat *fmt = s->format;
        l->w = s->w;
        l->h = s->h;
        l->x = left < 0 ? left : 0;
        l->y = TTF_FontAscent(base) - TTF_FontAscent(f);
        if (f == ft_font(FT_ASIAN, size)) // it stands higher than the others
            l->y += size / 6;
        for (int y = 0; y < s->h; y++)
            for (int x = 0; x < s->w; x++)
                l->alpha[y * s->w + x] = (*(uint32_t *)((uint8_t *)s->pixels + y * s->pitch + x * 4) & fmt->Amask) >> fmt->Ashift;
    }
    SDL_FreeSurface(s);
}

static bool ft_from_right(const char *s, int len) // a line of it, not a word in another language
{
    int right = 0, all = 0;
    for (int at = 0, n; at < len; at += n) {
        const uint32_t u = lay_letter(s + at, &n);
        right += ft_arabic(u);
        all += u > 0x40;
    }
    return right * 2 > all;
}

// Words of it, by the font with the letters of more languages: what it draws
// starts from the right. The width.
static int ft_draw_from_right(CuiCanvas *c, int x, int cy, const char *s, int len, int size, uint32_t ink, int align)
{
    char out[1000];
    TTF_Font *f = ft_font(FT_ANY, size);
    snprintf(out, sizeof(out), "%.*s", len, s);
    SDL_Surface *t = f ? TTF_RenderUTF8_Blended(f, out, (SDL_Color){255, 255, 255, 0}) : NULL;
    if (!t)
        return 0;
    const int w = t->w, left = align == CUI_RIGHT ? x - w : align == CUI_CENTER ? x - w / 2 : x, top = cy - t->h / 2;
    for (int j = 0; j < t->h; j++)
        for (int i = 0; i < w; i++) {
            const uint32_t a = (*(uint32_t *)((uint8_t *)t->pixels + j * t->pitch + i * 4) & t->format->Amask) >> t->format->Ashift;
            if (a)
                cui_blend(c, left + i, top + j, ink, a / 255.0f);
        }
    SDL_FreeSurface(t);
    return w;
}

// As many letters as go together
static int ft_words_from_right(const char *s, int len)
{
    int end = 0;
    for (int at = 0, n; at < len; at += n) {
        const uint32_t u = lay_letter(s + at, &n);
        if (!ft_arabic(u) && u != ' ')
            break;
        if (u != ' ')
            end = at + n;
    }
    return end;
}

static int ft_found = -1, ft_found_end; // letters of the text to be seen at once

// A line of a page, its box at x, y
static void ft_line(CuiCanvas *c, const BkText *t, const LayLine *l, const BkPara *p, int x, int y, int width, bool justify, uint32_t ink, int most_y)
{
    const char *s = t->text + l->at;
    if (ft_from_right(s, l->len)) { // whole: the letters join, and start from the right
        ft_draw_from_right(c, p->align == BK_CENTER ? x + width / 2 : x + width, y + l->height / 2, s, l->len, l->size, ink, p->align == BK_CENTER ? CUI_CENTER : CUI_RIGHT);
        return;
    }
    TTF_Font *base = ft_font(ft_file(0), l->size);
    const int top = y + (l->height - (base ? TTF_FontHeight(base) : l->size)) / 2;
    int spaces = 0;
    for (int i = 0; i < l->len; i++)
        spaces += s[i] == ' ';
    const float room = width - l->x - l->w;
    // Few words in a line: too much space between them, left as they are
    const float more = justify && !l->last && p->align == BK_JUSTIFY && p->kind != BK_PRE && spaces && room > 0 && room / spaces < l->size * 0.9f ? room / spaces : 0;
    float pen = x + l->x;
    int run = lay_run(t, l->at);
    for (int at = 0, n; at < l->len; at += n) {
        const uint32_t u = lay_letter(s + at, &n);
        while (run + 1 < t->runs_n && t->runs[run + 1].at <= l->at + at)
            run++;
        const int style = run >= 0 ? t->runs[run].style : 0;
        if (ft_arabic(u)) {
            n = ft_words_from_right(s + at, l->len - at);
            pen += ft_draw_from_right(c, pen, y + l->height / 2, s + at, n, l->size, ink, CUI_LEFT);
            continue;
        }
        FtLetter *g = ft_letter(u, style, l->size);
        const int word = l->at + at;
        const float wide = g->advance + (u == ' ' ? more : 0);
        if (word >= ft_found && word < ft_found_end)
            cui_rect(c, (int)(pen + 0.5f), top, (int)(pen + wide + 0.5f) - (int)(pen + 0.5f), base ? TTF_FontHeight(base) : l->size, CUI_ACCENT);
        if (u != ' ' && u != 0xA0) {
            if (!g->alpha)
                ft_draw_letter(g, u, style, l->size);
            const int gx = (int)(pen + 0.5f) + g->x, gy = top + g->y;
            const uint32_t color = word >= ft_found && word < ft_found_end ? CUI_WHITE : ink;
            for (int yy = 0; g->alpha && yy < g->h; yy++) {
                if (gy + yy < 0 || gy + yy >= most_y)
                    continue;
                const uint8_t *a = g->alpha + yy * g->w;
                uint32_t *to = c->px + (gy + yy) * c->pitch + gx;
                for (int xx = 0; xx < g->w; xx++)
                    if (a[xx] && gx + xx >= 0 && gx + xx < CUI_W)
                        to[xx] = a[xx] == 255 ? color : cui_mix(to[xx], color, a[xx] / 255.0f);
            }
        }
        pen += wide;
    }
}

#endif // EBOOK_FONTS_H__
