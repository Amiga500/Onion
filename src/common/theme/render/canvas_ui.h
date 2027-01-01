#ifndef RENDER_CANVAS_UI_H__
#define RENDER_CANVAS_UI_H__

// Unified RedOnion look (test branch) for apps that draw into their own
// 640x480 32-bit RGB buffer instead of SDL surfaces: SD Card Doctor and
// AudioTune. Same pieces as Tweaks: dark header with an accent badge and the
// title on the left, battery on the right, flat panels, accent selection,
// round button hints, Exo 2 text (SDL_ttf).
//
// Everything is static inline so an app includes only what it uses.
// Pixels are 0x00RRGGBB, like those apps' Canvas.

#include <SDL/SDL.h>
#include <SDL/SDL_ttf.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "system/battery_level.h"
#include "system/charging_flag.h"
#include "utils/swap_ab.h"

#include "../accent.h"
#include "./battery_pictures.h"
#include "./battery_size.h"
#include "./dialog_width.h"
#include "./ui_icons_data.h"

#define CUI_W 640
#define CUI_H 480

#define CUI_RGB(r, g, b) ((uint32_t)(((r) << 16) | ((g) << 8) | (b)))
#define CUI_BG CUI_RGB(28, 28, 30)
#define CUI_HEAD CUI_RGB(30, 30, 30)
#define CUI_PANEL CUI_RGB(46, 46, 49)
#define CUI_TRACK CUI_RGB(58, 58, 61)
// Tweaks > Look and feel > Accent colour (theme/accent.h), red by default;
// CUI_ACCENT_LIGHT for text on the panels, CUI_ACCENT_DARK behind a
// selected slider.
#define CUI_ACCENT accent_rgb(ACCENT_MAIN)
#define CUI_ACCENT_LIGHT accent_rgb(ACCENT_LIGHT)
#define CUI_ACCENT_DARK accent_rgb(ACCENT_DARK)
#define CUI_WHITE CUI_RGB(244, 244, 245)
#define CUI_GREY CUI_RGB(163, 163, 168)
#define CUI_DIM CUI_RGB(110, 110, 115)
#define CUI_GOOD CUI_RGB(126, 201, 152)
#define CUI_WARN CUI_RGB(242, 179, 91)
#define CUI_BAD CUI_RGB(240, 120, 130)

#ifndef CUI_FONT_PATH
#define CUI_FONT_PATH "/customer/app/Exo-2-Bold-Italic.ttf"
#endif
#ifndef CUI_FONT_WIDE /* Chinese, Japanese, Korean */
#define CUI_FONT_WIDE "/customer/app/wqy-microhei.ttc"
#endif
#ifndef CUI_FONT_FALLBACK
#define CUI_FONT_FALLBACK "/mnt/SDCARD/miyoo/app/Exo-2-Bold-Italic_Universal.ttf"
#endif

typedef struct {
    uint32_t *px;
    int pitch;
} CuiCanvas;

static inline uint32_t cui_mix(uint32_t a, uint32_t b, float t)
{
    if (t <= 0)
        return a;
    if (t >= 1)
        return b;
    unsigned ar = a >> 16 & 255, ag = a >> 8 & 255, ab = a & 255;
    unsigned br = b >> 16 & 255, bg = b >> 8 & 255, bb = b & 255;
    return CUI_RGB((unsigned)(ar + (br - (float)ar) * t + 0.5f),
                   (unsigned)(ag + (bg - (float)ag) * t + 0.5f),
                   (unsigned)(ab + (bb - (float)ab) * t + 0.5f));
}

static inline void cui_blend(CuiCanvas *c, int x, int y, uint32_t color, float a)
{
    if ((unsigned)x >= CUI_W || (unsigned)y >= CUI_H || a <= 0)
        return;
    uint32_t *p = c->px + y * c->pitch + x;
    *p = cui_mix(*p, color, a);
}

/* Rounded rectangle with anti-aliased edges (signed distance). */
static inline void cui_rrect(CuiCanvas *c, float x, float y, float w, float h, float r, uint32_t color)
{
    if (w <= 0 || h <= 0)
        return;
    if (r > w / 2)
        r = w / 2;
    if (r > h / 2)
        r = h / 2;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)ceilf(x + w), y1 = (int)ceilf(y + h);
    float cx = x + w / 2, cy = y + h / 2, hw = w / 2 - r, hh = h / 2 - r;
    /* Between the corners' columns a row has one coverage from end to end:
     * worked out once, not with a root for each pixel */
    int in0 = (int)ceilf(cx - hw - 0.5f), in1 = (int)floorf(cx + hw - 0.5f) + 1;
    if (r < 0.5f || in1 <= in0)
        in0 = in1 = x1;
    for (int yy = y0; yy < y1; yy++) {
        if ((unsigned)yy >= CUI_H)
            continue;
        float row_dy = fabsf(yy + 0.5f - cy) - hh, row_a = row_dy > 0 ? 0.5f - (row_dy - r) : 1;
        uint32_t *row = c->px + yy * c->pitch;
        if (row_a > 0)
            for (int xx = in0 < 0 ? 0 : in0; xx < in1 && xx < CUI_W; xx++)
                row[xx] = row_a >= 1 ? color : cui_mix(row[xx], color, row_a);
        for (int xx = x0; xx < x1; xx++) {
            if (xx == in0)
                xx = in1;
            if (xx >= x1)
                break;
            float dx = fabsf(xx + 0.5f - cx) - hw, dy = fabsf(yy + 0.5f - cy) - hh;
            float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
            float d = sqrtf(ox * ox + oy * oy) + (dx > dy ? (dx < 0 ? dx : 0) : (dy < 0 ? dy : 0)) - r;
            float a = 0.5f - d;
            cui_blend(c, xx, yy, color, a > 1 ? 1 : a);
        }
    }
}

static inline void cui_rect(CuiCanvas *c, int x, int y, int w, int h, uint32_t color)
{
    const int x0 = x < 0 ? 0 : x, x1 = x + w < CUI_W ? x + w : CUI_W;
    for (int yy = y < 0 ? 0 : y; yy < y + h && yy < CUI_H; yy++) {
        uint32_t *p = c->px + yy * c->pitch + x0;
        for (int n = x1 - x0; n > 0; n--)
            *p++ = color;
    }
}

/* The whole page from the row top down mixed with one colour (behind a
 * dialog): cui_mix for each pixel, from a table */
static inline void cui_shade(CuiCanvas *c, int top, uint32_t color, float t)
{
    uint8_t to[3][256];
    for (int i = 0; i < 256; i++) {
        uint32_t v = cui_mix(CUI_RGB(i, i, i), color, t);
        to[0][i] = v >> 16 & 255;
        to[1][i] = v >> 8 & 255;
        to[2][i] = v & 255;
    }
    for (int y = top; y < CUI_H; y++) {
        uint32_t *p = c->px + y * c->pitch;
        for (int x = 0; x < CUI_W; x++)
            p[x] = CUI_RGB(to[0][p[x] >> 16 & 255], to[1][p[x] >> 8 & 255], to[2][p[x] & 255]);
    }
}

static inline void cui_disc(CuiCanvas *c, float cx, float cy, float r, uint32_t color)
{
    cui_rrect(c, cx - r, cy - r, 2 * r, 2 * r, r, color);
}

static inline void cui_ring(CuiCanvas *c, float cx, float cy, float r, float width, uint32_t color)
{
    float out = r + width / 2 + 1; // a thick ring was cut flat at 2 pixels
    for (int yy = (int)floorf(cy - out); yy <= (int)(cy + out); yy++)
        for (int xx = (int)floorf(cx - out); xx <= (int)(cx + out); xx++) {
            float dx = xx + 0.5f - cx, dy = yy + 0.5f - cy, d2 = dx * dx + dy * dy, in = r - width / 2 - 1;
            if (d2 > out * out || (in > 0 && d2 < in * in)) // nothing there: no root
                continue;
            float d = fabsf(sqrtf(d2) - r) - width / 2;
            float a = 0.5f - d;
            cui_blend(c, xx, yy, color, a > 1 ? 1 : a);
        }
}

/* Thick line with round ends. */
static inline void cui_line(CuiCanvas *c, float x0, float y0, float x1, float y1, float width, uint32_t color)
{
    float r = width / 2, vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy;
    int bx0 = (int)floorf(fminf(x0, x1) - r - 1), bx1 = (int)ceilf(fmaxf(x0, x1) + r + 1);
    int by0 = (int)floorf(fminf(y0, y1) - r - 1), by1 = (int)ceilf(fmaxf(y0, y1) + r + 1);
    // Whole or empty pixels, most of them, need no root
    const float whole = r > 0.51f ? (r - 0.51f) * (r - 0.51f) : -1, empty = (r + 0.51f) * (r + 0.51f);
    for (int yy = by0; yy <= by1; yy++)
        for (int xx = bx0; xx <= bx1; xx++) {
            float px = xx + 0.5f - x0, py = yy + 0.5f - y0;
            float t = len2 > 0 ? (px * vx + py * vy) / len2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float dx = px - t * vx, dy = py - t * vy, d2 = dx * dx + dy * dy;
            if (d2 >= empty)
                continue;
            float a = d2 <= whole ? 1 : 0.5f - (sqrtf(d2) - r);
            cui_blend(c, xx, yy, color, a > 1 ? 1 : a);
        }
}

static inline void cui_chevron(CuiCanvas *c, float x, float cy, int dir, uint32_t color)
{
    cui_line(c, x - 3.5f * dir, cy - 7, x + 3.5f * dir, cy, 3, color);
    cui_line(c, x + 3.5f * dir, cy, x - 3.5f * dir, cy + 7, 3, color);
}

/* ---- text (Exo 2, SDL_ttf) ---- */

typedef struct {
    int size;
    TTF_Font *font;
    TTF_Font *wide; /* with every letter, opened when one is needed */
    bool no_wide;
    int cap_top, cap_h; /* where the top and the height of a capital are */
} CuiFont;

static CuiFont cui_fonts[24];
static bool cui_text_ok = true;

static inline CuiFont *cui_font(int size)
{
    for (int i = 0; i < (int)(sizeof(cui_fonts) / sizeof(cui_fonts[0])); i++)
        if (cui_fonts[i].size == size)
            return cui_fonts[i].font ? &cui_fonts[i] : NULL;
    if (!cui_text_ok)
        return NULL;
    if (!TTF_WasInit() && TTF_Init() < 0) {
        cui_text_ok = false;
        return NULL;
    }
    for (int i = 0; i < (int)(sizeof(cui_fonts) / sizeof(cui_fonts[0])); i++) {
        if (cui_fonts[i].size)
            continue;
        CuiFont *f = &cui_fonts[i];
        f->size = size;
        f->font = TTF_OpenFont(CUI_FONT_PATH, size);
        if (!f->font)
            f->font = TTF_OpenFont(CUI_FONT_FALLBACK, size);
        if (!f->font) {
            cui_text_ok = false;
            return NULL;
        }
        /* measure a capital once, to centre text on its capitals */
        SDL_Surface *s = TTF_RenderUTF8_Blended(f->font, "H", (SDL_Color){255, 255, 255, 0});
        f->cap_top = size / 4;
        f->cap_h = size * 7 / 10;
        if (s) {
            int top = -1, bottom = -1;
            SDL_PixelFormat *fmt = s->format;
            for (int y = 0; y < s->h; y++)
                for (int x = 0; x < s->w; x++) {
                    uint32_t v = *(uint32_t *)((uint8_t *)s->pixels + y * s->pitch + x * 4);
                    if (((v & fmt->Amask) >> fmt->Ashift) > 128) {
                        if (top < 0)
                            top = y;
                        bottom = y;
                    }
                }
            if (top >= 0) {
                f->cap_top = top;
                f->cap_h = bottom - top + 1;
            }
            SDL_FreeSurface(s);
        }
        return f;
    }
    return NULL;
}

/* Exo 2 has no Chinese, Japanese or Korean: a text with a letter that it
 * does not have (a game, a file, a book) is drawn with the other one. Not
 * with the fallback: six in ten of the Chinese letters are blank there. */
static inline TTF_Font *cui_fontFor(CuiFont *f, const char *s)
{
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0xC8) /* Latin, or the rest of a letter */
            continue;
        unsigned n = 0x10000; /* four bytes: Exo 2 has none of them */
        if (*p < 0xE0 && p[1])
            n = (*p & 0x1Fu) << 6 | (p[1] & 0x3Fu);
        else if (*p < 0xF0 && p[1] && p[2])
            n = (*p & 0x0Fu) << 12 | (p[1] & 0x3Fu) << 6 | (p[2] & 0x3Fu);
        if (n < 0x10000 && TTF_GlyphIsProvided(f->font, (Uint16)n))
            continue;
        if (!f->wide && !f->no_wide)
            f->no_wide = !(f->wide = TTF_OpenFont(CUI_FONT_WIDE, f->size));
        return f->wide ? f->wide : f->font;
    }
    return f->font;
}

static inline int cui_text_width(const char *s, int size)
{
    CuiFont *f = cui_font(size);
    int w = 0;
    if (f && s && *s)
        TTF_SizeUTF8(cui_fontFor(f, s), s, &w, NULL);
    return w;
}

enum { CUI_LEFT, CUI_CENTER, CUI_RIGHT };

/* The texts drawn last, how much of each pixel their letters cover: a page is
 * drawn again at every key, nearly all of it with the same words, and the
 * font needs three times as long to make them as to put them on the page. */
#define CUI_KEPT_TEXTS 128
#define CUI_KEPT_ROOM (512 * 1024)

typedef struct {
    uint8_t *cover; /* w * h, NULL: free */
    char text[60];
    int size, w, h, advance, down;
    unsigned used;
} CuiText;

static CuiText cui_texts[CUI_KEPT_TEXTS];
static int cui_texts_room = 0;

static inline void cui_dropText(CuiText *t)
{
    if (t->cover)
        cui_texts_room -= t->w * t->h;
    free(t->cover);
    t->cover = NULL;
}

/* s as made by the font: kept, or in one for the long and the huge ones that
 * is made again at each call. NULL without the font or memory. */
static inline const CuiText *cui_makeText(const char *s, int size)
{
    static CuiText one;
    static unsigned uses = 0;
    const size_t len = strlen(s);
    CuiText *t = NULL;
    uses++;
    if (len < sizeof(t->text))
        for (int i = 0; i < CUI_KEPT_TEXTS; i++) {
            CuiText *k = &cui_texts[i];
            if (k->cover && k->size == size && strcmp(k->text, s) == 0) {
                k->used = uses;
                return k;
            }
            if (!t || (t->cover && (!k->cover || uses - k->used > uses - t->used)))
                t = k; /* a free one, or the one not used for longest */
        }
    CuiFont *f = cui_font(size);
    if (!f)
        return NULL;
    TTF_Font *font = cui_fontFor(f, s);
    SDL_Surface *p = TTF_RenderUTF8_Blended(font, s, (SDL_Color){255, 255, 255, 0});
    if (!p)
        return NULL;
    const int bytes = p->w * p->h;
    if (!t || bytes > CUI_KEPT_ROOM / 8)
        t = &one;
    else {
        cui_dropText(t);
        while (cui_texts_room + bytes > CUI_KEPT_ROOM) {
            CuiText *old = NULL;
            for (int i = 0; i < CUI_KEPT_TEXTS; i++)
                if (cui_texts[i].cover && (!old || uses - cui_texts[i].used > uses - old->used))
                    old = &cui_texts[i];
            if (!old)
                break;
            cui_dropText(old);
        }
    }
    if (t == &one) {
        free(one.cover);
        one.cover = NULL;
    }
    uint8_t *cover = malloc(bytes > 0 ? bytes : 1);
    if (cover) {
        const uint32_t mask = p->format->Amask;
        const int shift = p->format->Ashift;
        for (int y = 0; y < p->h; y++) {
            const uint32_t *v = (const uint32_t *)((const uint8_t *)p->pixels + y * p->pitch);
            for (int x = 0; x < p->w; x++)
                cover[y * p->w + x] = (v[x] & mask) >> shift;
        }
        *t = (CuiText){.cover = cover, .size = size, .w = p->w, .h = p->h, .used = uses};
        if (t != &one) {
            memcpy(t->text, s, len + 1);
            cui_texts_room += bytes;
        }
        TTF_SizeUTF8(font, s, &t->advance, NULL);
        if (font != f->font) /* on the same line */
            t->down = TTF_FontAscent(f->font) - TTF_FontAscent(font);
    }
    SDL_FreeSurface(p);
    return cover ? t : NULL;
}

/* Draws s with its capitals centred on cy; returns its width (0 without
 * the font: the caller can fall back to its own bitmap font). */
static inline int cui_text(CuiCanvas *c, int x, float cy, const char *s, int size, uint32_t color, int align)
{
    CuiFont *f = cui_font(size);
    const CuiText *t = f && s && *s ? cui_makeText(s, size) : NULL;
    if (!t)
        return 0;
    const int w = t->advance;
    const int ox = align == CUI_CENTER ? x - w / 2 : align == CUI_RIGHT ? x - w : x;
    const int oy = (int)(cy - f->cap_top - f->cap_h / 2.0f + 0.5f) + t->down;
    const int from = ox < 0 ? -ox : 0, to = ox + t->w > CUI_W ? CUI_W - ox : t->w;
    /* The page under a text is of one colour nearly everywhere: each of its
     * shades is worked out once */
    uint32_t shades[256], known[8] = {0}, under = 0;
    for (int y = oy < 0 ? -oy : 0; y < t->h && oy + y < CUI_H; y++) {
        const uint8_t *v = t->cover + y * t->w;
        uint32_t *p = c->px + (oy + y) * c->pitch + ox;
        for (int xx = from; xx < to; xx++) {
            const unsigned a = v[xx];
            if (!a)
                continue;
            if (a == 255) {
                p[xx] = color;
                continue;
            }
            if (p[xx] != under) {
                under = p[xx];
                memset(known, 0, sizeof(known));
            }
            if (!(known[a >> 5] >> (a & 31) & 1)) {
                known[a >> 5] |= 1u << (a & 31);
                shades[a] = cui_mix(under, color, a / 255.0f);
            }
            p[xx] = shades[a];
        }
    }
    return w;
}

/* Cuts s with "..." so it fits in max_w pixels at size. */
static inline void cui_fit(const char *s, int size, int max_w, char *out, size_t out_size)
{
    size_t n = strlen(s);
    if (n >= out_size)
        n = out_size - 1;
    n = dialog_cutAt(s, n);
    memcpy(out, s, n);
    out[n] = 0;
    if (cui_text_width(out, size) <= max_w)
        return;
    while (n > 0) {
        n = dialog_cutAt(s, n - 1);
        if (n + 4 > out_size)
            continue;
        memcpy(out + n, "...", 4);
        if (cui_text_width(out, size) <= max_w)
            return;
    }
}

/* ---- shared screen pieces ---- */

static bool cui_charging = false; /* set by cui_batteryLevel() */

/* The battery for the header (Amiga500): batmon's /tmp/percBat, read again
 * at most once a second; -1 when there is none (then no battery is drawn), 500
 * when it charges and its level is not known (the Mini).
 * Package Manager, Themes, Activity Tracker, AudioTune and Button Lab had
 * none, where Tweaks, Clock and SD Card Doctor show it. */
static inline int cui_batteryLevel(void)
{
    static int level = -1;
    static bool read_once = false;
    static Uint32 read_at = 0;
    Uint32 now = SDL_GetTicks();
    if (!read_once || now - read_at >= 1000) {
        int v = -1;
        FILE *f = fopen(BATTERY_PERCBAT_PATH, "r");
        if (f != NULL) {
            if (fscanf(f, "%d", &v) != 1 || v < 0 || (v > 100 && v != 500))
                v = -1;
            fclose(f);
        }
        cui_charging = v == 500 || chargingFlag_get();
        level = v;
        read_once = true;
        read_at = now;
    }
    return level;
}

/* The battery as in the menu, pixel for pixel: Silky RedOnion's pictures
 * (battery_pictures.h), Open MainUI's levels and place, wherever the header
 * is (found by robcodedev). The charging one has its bolt in the accent
 * colour. */
#define CUI_BATTERY_X 552
#define CUI_BATTERY_Y 13
#define CUI_BATTERY_TEXT_X 578

/* The size of its percentage, chosen in Tweaks (found by Veuks: 18 always,
 * whatever the choice) */
static inline int cui_battery_size(void)
{
    static int size = 0;
    if (!size)
        size = battery_sizeChosen();
    return size;
}

/* How much further left than in the menu: with the larger sizes "100%"
 * would not end on the screen. The same for every level, so that the
 * battery stays in its place. */
static inline int cui_battery_shift(void)
{
    static int shift = -1;
    if (shift < 0) {
        const int over = CUI_BATTERY_TEXT_X + cui_text_width("100%", cui_battery_size()) - (CUI_W - 6);
        shift = cui_battery_size() > BATTERY_SIZE_DEFAULT && over > 0 ? over : 0;
    }
    return shift;
}

static inline void cui_battery_picture(CuiCanvas *c, int picture)
{
    for (int i = 0; i < BATTERY_PICTURE_W * BATTERY_PICTURE_H; i++) {
        const uint8_t a = battery_picture_alpha[picture][i];
        if (!a)
            continue;
        uint32_t with = battery_picture_colour[picture];
        if (picture == BATTERY_PICTURE_CHARGING) {
            uint8_t r = battery_picture_charging[i][0], g = battery_picture_charging[i][1], b = battery_picture_charging[i][2];
            if (accent_isCustom())
                accent_recolourPixel(&r, &g, &b);
            with = CUI_RGB(r, g, b);
        }
        cui_blend(c, CUI_BATTERY_X - cui_battery_shift() + i % BATTERY_PICTURE_W, CUI_BATTERY_Y + i / BATTERY_PICTURE_W, with, a / 255.0f);
    }
}

/* The level beside it; nothing when it is not known (the Mini charging) */
static inline void cui_battery_text(CuiCanvas *c, int percent)
{
    char s[8];
    const CuiFont *f = percent >= 0 && percent <= 100 ? cui_font(cui_battery_size()) : NULL;
    if (!f)
        return;
    snprintf(s, sizeof s, "%d%%", percent);
    /* Open MainUI centres the text's whole height, a little higher for this
     * font (header_battery) */
    const int h = TTF_FontHeight(f->font), top = 6 + (48 - h) / 2 - (int)(0.075 * h);
    cui_text(c, CUI_BATTERY_TEXT_X - cui_battery_shift(), top + f->cap_top + f->cap_h / 2.0f, s, cui_battery_size(), CUI_RGB(255, 255, 255), CUI_LEFT);
}

/* What was drawn, and what was under it: cui_battery_again(). The header's
 * rows a text of 40 reaches, from the battery to the edge. */
#define CUI_BATTERY_W (CUI_W - CUI_BATTERY_X + 64)
#define CUI_BATTERY_TOP 4
#define CUI_BATTERY_H 54
static struct {
    int percent;
    bool drawn, charging;
    uint32_t under[CUI_BATTERY_W * CUI_BATTERY_H], with[CUI_BATTERY_W * CUI_BATTERY_H];
} cui_battery_was;

static inline int cui_battery_left(void)
{
    const int left = CUI_BATTERY_X - cui_battery_shift();
    return left < CUI_W - CUI_BATTERY_W ? CUI_W - CUI_BATTERY_W : left;
}

static inline uint32_t *cui_battery_row(CuiCanvas *c, int y)
{
    return c->px + (CUI_BATTERY_TOP + y) * c->pitch + cui_battery_left();
}

static inline void cui_battery_copy(CuiCanvas *c, uint32_t *to, const uint32_t *from)
{
    const size_t row = (CUI_W - cui_battery_left()) * sizeof(uint32_t);
    for (int y = 0; y < CUI_BATTERY_H; y++) {
        uint32_t *p = cui_battery_row(c, y);
        if (to)
            memcpy(to + y * CUI_BATTERY_W, p, row);
        else
            memcpy(p, from + y * CUI_BATTERY_W, row);
    }
}

static inline void cui_battery(CuiCanvas *c, int percent)
{
    if (percent < 0)
        return;
    cui_battery_copy(c, cui_battery_was.under, NULL);
    cui_battery_picture(c, battery_picture(percent, cui_charging || percent > 100));
    cui_battery_text(c, percent);
    cui_battery_copy(c, cui_battery_was.with, NULL);
    cui_battery_was.percent = percent;
    cui_battery_was.charging = cui_charging;
    cui_battery_was.drawn = true;
}

/* For a page at rest: whether another battery is to be drawn than the one
 * there. Not when the page has none. */
static inline bool cui_battery_changed(void)
{
    if (!cui_battery_was.drawn)
        return false;
    const int now = cui_batteryLevel();
    return now >= 0 && (now != cui_battery_was.percent || cui_charging != cui_battery_was.charging);
}

/* The new battery in the place of the old one, the rest of the page left as
 * it is. true: drawn, the page is to be shown. Only where the old one still
 * is as it was drawn: not on a page without, nor under a question. */
static inline bool cui_battery_again(CuiCanvas *c)
{
    if (!cui_battery_changed())
        return false;
    for (int y = 0; y < CUI_BATTERY_H; y++)
        if (memcmp(cui_battery_row(c, y), cui_battery_was.with + y * CUI_BATTERY_W, (CUI_W - cui_battery_left()) * sizeof(uint32_t)) != 0)
            return false;
    cui_battery_copy(c, NULL, cui_battery_was.under);
    cui_battery(c, cui_batteryLevel());
    return true;
}

/* One of the header icons (res/icons/ui), drawn in white, centred on cx,cy.
 * Returns false when there is no icon by that name. */
static inline bool cui_icon(CuiCanvas *c, float cx, float cy, const char *name, uint32_t color)
{
    for (unsigned i = 0; i < sizeof(ui_icon_masks) / sizeof(ui_icon_masks[0]); i++) {
        if (strcmp(ui_icon_masks[i].name, name) != 0)
            continue;
        int x0 = (int)(cx - UI_ICON_SIZE / 2.0f + 0.5f), y0 = (int)(cy - UI_ICON_SIZE / 2.0f + 0.5f);
        for (int y = 0; y < UI_ICON_SIZE; y++)
            for (int x = 0; x < UI_ICON_SIZE; x++) {
                unsigned char a = ui_icon_masks[i].a[y * UI_ICON_SIZE + x];
                if (a)
                    cui_blend(c, x0 + x, y0 + y, color, a / 255.0f);
            }
        return true;
    }
    return false;
}

/* The colour of a status word: green when ready, amber while working, red on
 * an error, grey otherwise (the same everywhere). */
static inline uint32_t cui_status_color(const char *status)
{
    char low[48];
    size_t n = 0;
    for (; status[n] && n < sizeof(low) - 1; n++)
        low[n] = (status[n] >= 'A' && status[n] <= 'Z') ? status[n] + 32 : status[n];
    low[n] = '\0';
    if (strstr(low, "error") || strstr(low, "fail") || strstr(low, "no card") ||
        strstr(low, "offline") || strstr(low, "read only"))
        return CUI_BAD;
    if ((strstr(low, "ing") && !strstr(low, "setting")) || strstr(low, "not saved") || strstr(low, "change"))
        return CUI_WARN;
    if (strstr(low, "ready") || strstr(low, "live") || strstr(low, "mounted") || strstr(low, "in use") ||
        strstr(low, "ok") || strstr(low, "done"))
        return CUI_GOOD;
    return CUI_GREY;
}

/* The small texts, the same in every app (Andy: 12 to 15 px were hard to
 * read on the device): a label in capitals over a value or a panel (FOUND,
 * THEME, LIVE INPUT), the line of detail under a value, the help or note
 * lines at the bottom, the status chip and the longer buttons' pills
 * (SELECT, START, L2). CUI_MIN_SIZE is the smallest text anywhere: nothing
 * is drawn smaller. */
#define CUI_MIN_SIZE 16
#define CUI_LABEL_SIZE CUI_MIN_SIZE
#define CUI_DETAIL_SIZE 17
#define CUI_HELP_SIZE 16
#define CUI_CHIP_SIZE CUI_MIN_SIZE
#define CUI_PILL_SIZE 16

/* Status chip: the word in capitals, outlined in its colour. Drawn with its
 * right edge at `right`; returns its width. */
static inline int cui_chip(CuiCanvas *c, int right, float cy, const char *status)
{
    char up[48];
    size_t n = 0;
    for (; status[n] && n < sizeof(up) - 1; n++)
        up[n] = (status[n] >= 'a' && status[n] <= 'z') ? status[n] - 32 : status[n];
    up[n] = '\0';
    uint32_t col = cui_status_color(status);
    int w = cui_text_width(up, CUI_CHIP_SIZE) + 20;
    cui_rrect(c, right - w, cy - 13, w, 26, 13, col);
    cui_rrect(c, right - w + 1.5f, cy - 11.5f, w - 3, 23, 11.5f, CUI_HEAD);
    cui_text(c, right - w / 2, cy, up, CUI_CHIP_SIZE, col, CUI_CENTER);
    return w;
}

/* Header like Tweaks: badge with the app's icon (`icon` is an icon name, or
 * a single letter), title; status chip and battery right. battery < 0 hides
 * it. */
static inline void cui_header(CuiCanvas *c, const char *icon, const char *title, const char *status, int battery)
{
    cui_rect(c, 0, 0, CUI_W, 60, CUI_HEAD);
    cui_rrect(c, 16, 14, 32, 32, 8, CUI_ACCENT);
    if (strlen(icon) <= 1 || !cui_icon(c, 32, 30, icon, CUI_WHITE))
        cui_text(c, 32, 30, icon, 22, CUI_WHITE, CUI_CENTER);
    cui_text(c, 60, 30, title, 25, CUI_WHITE, CUI_LEFT);
    int right = 624;
    if (battery >= 0) {
        cui_battery(c, battery);
        right = CUI_BATTERY_X - cui_battery_shift() - 12;
    }
    if (status && *status)
        cui_chip(c, right, 30, status);
}

/* The width of a hint's button: a circle, or a pill for a longer name. */
static inline int cui_hint_button_width(const char *button)
{
    return strlen(button) > 1 ? cui_text_width(button, CUI_PILL_SIZE) + 18 : 28;
}

/* What a button does is written in capitals, in every app. */
static inline const char *cui_hint_label(const char *label, char *out, size_t size)
{
    size_t n = 0;
    for (; label && label[n] && n + 1 < size; n++)
        out[n] = label[n] >= 'a' && label[n] <= 'z' ? label[n] - 32 : label[n];
    out[n] = '\0';
    return out;
}

/* The width of a whole hint, with the gap after it. */
static inline int cui_hint_width(const char *button, const char *label, int label_size)
{
    char up[64];
    return cui_hint_button_width(swapab_hint(button)) + 7 + cui_text_width(cui_hint_label(label, up, sizeof(up)), label_size) + 20;
}

/* One button hint: accent circle (or pill for SELECT/START) and its label.
 * Returns the width used, with the gap after it. */
static inline int cui_hint(CuiCanvas *c, int x, float cy, const char *button, const char *label, int label_size)
{
    int w;
    char up[64];
    label = cui_hint_label(label, up, sizeof(up));
    button = swapab_hint(button); // A and B swapped with the menus' swap
    if (strlen(button) > 1) {
        w = cui_hint_button_width(button);
        cui_rrect(c, x, cy - 13, w, 26, 13, CUI_ACCENT);
        cui_text(c, x + w / 2, cy, button, CUI_PILL_SIZE, CUI_WHITE, CUI_CENTER);
    }
    else {
        w = 28;
        cui_disc(c, x + 14, cy, 14, CUI_ACCENT);
        cui_text(c, x + 14, cy, button, 18, CUI_WHITE, CUI_CENTER);
    }
    int lw = cui_text(c, x + w + 7, cy, label, label_size, CUI_WHITE, CUI_LEFT);
    return w + 7 + lw + 20;
}

static inline void cui_progress(CuiCanvas *c, float x, float y, float w, float h, float fraction)
{
    fraction = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
    cui_rrect(c, x, y, w, h, h / 2, CUI_TRACK);
    if (fraction > 0)
        cui_rrect(c, x, y, fmaxf(h, w * fraction), h, h / 2, CUI_ACCENT);
}

/* The size of the confirm box's words: the theme's title and hint size, as
 * in the standard dialog (theme/render/dialog.h). */
#define CUI_DIALOG_SIZE 25

/* Draws s with the top of its line at top (the line as tall as the font,
 * as a textbox line in the standard dialog). */
static inline void cui_text_line(CuiCanvas *c, int x, int top, const char *s, int size, uint32_t color, int align)
{
    CuiFont *f = cui_font(size);
    if (f)
        cui_text(c, x, top + f->cap_top + f->cap_h / 2.0f, s, size, color, align);
}

static inline int cui_line_height(int size)
{
    CuiFont *f = cui_font(size);
    return f ? TTF_FontHeight(f->font) : size * 13 / 10;
}

/* Cuts text at spaces into lines at most max_w pixels wide, at most
 * max_lines of them (what is left goes on the last one, cut with "...").
 * Returns how many lines. */
static inline int cui_wrap(const char *text, int size, int max_w, char lines[][128], int max_lines)
{
    int n = 0;
    char line[512] = "";
    const char *p = text ? text : "";
    while (*p && n < max_lines) {
        while (*p == ' ' || *p == '\n')
            p++;
        if (!*p)
            break;
        const char *e = p;
        while (*e && *e != ' ' && *e != '\n')
            e++;
        // next = line, a space and the word (cut at the buffer's end)
        char next[512];
        size_t len = strlen(line), word = (size_t)(e - p);
        memcpy(next, line, len);
        if (len && len < sizeof(next) - 1)
            next[len++] = ' ';
        if (word > sizeof(next) - 1 - len)
            word = sizeof(next) - 1 - len;
        memcpy(next + len, p, word);
        next[len + word] = '\0';
        if (line[0] && n < max_lines - 1 && cui_text_width(next, size) > max_w) {
            cui_fit(line, size, max_w, lines[n++], 128);
            word = (size_t)(e - p) < sizeof(line) - 1 ? (size_t)(e - p) : sizeof(line) - 1;
            memcpy(line, p, word);
            line[word] = '\0';
        }
        else
            memcpy(line, next, sizeof(line));
        p = e;
    }
    if (line[0] && n < max_lines)
        cui_fit(line, size, max_w, lines[n++], 128);
    return n;
}

/* A question in a box over the darkened screen, as Package Manager's
 * "Leave without changes?", drawn as the standard dialog
 * (theme/render/dialog.h): a box as tall as its text, the title in
 * capitals, the message under it in light grey cut into lines to the box's
 * width, then two buttons alike, B (staying) on the left and A (the
 * action) on the right, a thin white outline and the words in capitals.
 * The caller reads the keys: A does the action, B goes back. */
static inline void cui_confirmBox(CuiCanvas *c, const char *title, const char *text,
                                  const char *b_label, const char *a_label)
{
    cui_shade(c, 0, 0, 0xAA / 255.0f);

    const int size = CUI_DIALOG_SIZE, pad = 24, bw = 500, btn_h = 46;
    const int inner_w = bw - 2 * pad;
    uint32_t text_color = CUI_RGB(200, 200, 206);

    // The title in capitals; one wider than the box in a smaller size, then
    // cut with "..." (a long game name).
    char up[256], title_fit[256] = "";
    int n = 0;
    for (; title && title[n] && n < (int)sizeof(up) - 1; n++)
        up[n] = (title[n] >= 'a' && title[n] <= 'z') ? title[n] - 32 : title[n];
    up[n] = '\0';
    int title_size = size;
    if (n > 0) {
        int w = cui_text_width(up, size);
        if (w > inner_w) {
            title_size = size * inner_w / w < 18 ? 18 : size * inner_w / w;
            if (title_size > 18 && cui_text_width(up, title_size) > inner_w)
                title_size--;
        }
        cui_fit(up, title_size, inner_w, title_fit, sizeof(title_fit));
    }

    char lines[5][128];
    int line_count = cui_wrap(text, size, inner_w, lines, 5);
    int title_h = title_fit[0] ? cui_line_height(size) : 0, line_h = cui_line_height(size);
    int bh = pad + (title_h ? title_h + 10 : 0) + line_count * line_h + 22 + btn_h + pad;
    int bx = (CUI_W - bw) / 2, by = (CUI_H - bh) / 2;
    cui_rrect(c, bx, by, bw, bh, 16, CUI_PANEL);

    int y = by + pad;
    if (title_h) {
        cui_text_line(c, bx + pad, y + (title_h - cui_line_height(title_size)) / 2, title_fit, title_size,
                      CUI_WHITE, CUI_LEFT);
        y += title_h + 10;
    }
    for (int i = 0; i < line_count; i++, y += line_h)
        cui_text_line(c, bx + pad, y, lines[i], size, text_color, CUI_LEFT);
    y += 22;

    // the buttons that cancel and confirm: A and B swapped with the menus'
    // swap (swap_ab.h)
    const char *keys[2] = {swapab_letter(SW_BTN_B), swapab_letter(SW_BTN_A)}, *labels[2] = {b_label, a_label};
    int gap = 12, btn_w = (inner_w - gap) / 2;
    for (int i = 0; i < 2; i++) {
        int x = bx + pad + i * (btn_w + gap);
        cui_rrect(c, x, y, btn_w, btn_h, 10, CUI_WHITE);
        cui_rrect(c, x + 2, y + 2, btn_w - 4, btn_h - 4, 8, CUI_PANEL);
        char label[64];
        int k = 0;
        for (; labels[i] && labels[i][k] && k < (int)sizeof(label) - 1; k++)
            label[k] = (labels[i][k] >= 'a' && labels[i][k] <= 'z') ? labels[i][k] - 32 : labels[i][k];
        label[k] = '\0';
        int w = 28 + 8 + cui_text_width(label, size);
        int lx = x + (btn_w - w) / 2;
        float cy = y + btn_h / 2.0f;
        cui_disc(c, lx + 14, cy, 14, CUI_ACCENT);
        cui_text(c, lx + 14, cy, keys[i], 18, CUI_WHITE, CUI_CENTER);
        cui_text(c, lx + 36, cy, label, size, CUI_WHITE, CUI_LEFT);
    }
}

/* A "working" notice without buttons, as theme_renderDialog in
 * theme/render/dialog.h draws it for the apps on SDL surfaces: the screen
 * shown darkened by 66 %, a box in the middle (240 to 500 px wide, as its
 * text: dialog_noticeWidth) with radius 16, the
 * title in capitals and the message in grey under it. It was a whole page
 * with one line of big text in Themes and Package Manager. */
static inline void cui_noticeBox(CuiCanvas *c, const char *title, const char *text)
{
    cui_shade(c, 0, 0, 170 / 255.0f);
    char up[128], fitted[256];
    int n = 0;
    for (; title && title[n] && n < (int)sizeof(up) - 1; n++)
        up[n] = (title[n] >= 'a' && title[n] <= 'z') ? title[n] - 32 : title[n];
    up[n] = '\0';
    // as wide as its title or its text, as the other dialogs (dialog_width.h)
    int pad = 24, bw = dialog_noticeWidth(cui_text_width(up, 24), cui_text_width(text, 18));
    int bh = pad + 28 + 10 + 26 + pad;
    int bx = (CUI_W - bw) / 2, by = (CUI_H - bh) / 2;
    cui_rrect(c, bx, by, bw, bh, 16, CUI_PANEL);
    cui_fit(up, 24, bw - 2 * pad, fitted, sizeof(fitted));
    cui_text(c, bx + pad, by + pad + 14, fitted, 24, CUI_WHITE, CUI_LEFT);
    cui_fit(text ? text : "", 18, bw - 2 * pad, fitted, sizeof(fitted));
    cui_text(c, bx + pad, by + pad + 28 + 10 + 13, fitted, 18, CUI_RGB(200, 200, 206), CUI_LEFT);
}

#endif // RENDER_CANVAS_UI_H__
