#ifndef THEME_SETTINGS_ICONS_H__
#define THEME_SETTINGS_ICONS_H__

// Settings icons a theme lacks, made to match the theme's own (Open MainUI's
// Settings page). Many themes were made before the Wi-Fi, Themes and Tweaks
// entries and have no icon for them, or ship the stock white ones: on a theme
// with dark, coloured or smaller icons those stood out (white among black on
// NanoSwitch; larger and to the left of small violet ones on Onion Boy DX).
//
// This is the logic of the two Open MainUI patches sent to robcodedev (27/11:
// "settings icons a theme lacks take the colour of its own" and "...as large
// as its own, in the same place"), moved out of Open MainUI as he asked
// (28/11): Open MainUI shows the theme as it is, and themeSwitcher completes
// the theme when it is applied (themeSettingsIcons).
//
// Pictures are plain RGBA buffers (4 bytes a pixel, rows of w * 4 bytes),
// so everything here is tested on a PC without SDL.

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int w, h;
    uint8_t *px; // RGBA, w * h * 4 bytes
} SiImage;

static inline uint8_t *si_at(const SiImage *im, int x, int y)
{
    return im->px + ((size_t)y * (size_t)im->w + (size_t)x) * 4;
}

static inline SiImage si_new(int w, int h)
{
    SiImage im = {0, 0, NULL};
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
        return im;
    im.px = (uint8_t *)calloc((size_t)w * (size_t)h, 4);
    if (im.px) {
        im.w = w;
        im.h = h;
    }
    return im;
}

static inline void si_free(SiImage *im)
{
    free(im->px);
    im->px = NULL;
    im->w = im->h = 0;
}

static inline bool si_valid(const SiImage *im)
{
    return im != NULL && im->px != NULL && im->w > 0 && im->h > 0;
}

// The same picture: same size, every pixel within 8 levels; where both are
// (nearly) clear, only the alpha counts (a theme that saved the stock icon
// again, with other bytes).
static inline bool si_samePixels(const SiImage *a, const SiImage *b)
{
    if (!si_valid(a) || !si_valid(b) || a->w != b->w || a->h != b->h)
        return false;
    for (int y = 0; y < a->h; y++) {
        for (int x = 0; x < a->w; x++) {
            const uint8_t *pa = si_at(a, x, y), *pb = si_at(b, x, y);
            int first = pa[3] < 16 && pb[3] < 16 ? 3 : 0;
            for (int k = first; k < 4; k++)
                if (abs(pa[k] - pb[k]) > 8)
                    return false;
        }
    }
    return true;
}

static inline bool si_nearWhite(const uint8_t c[3])
{
    return c[0] >= 200 && c[1] >= 200 && c[2] >= 200;
}

static inline bool si_nearBlack(const uint8_t c[3])
{
    return c[0] <= 55 && c[1] <= 55 && c[2] <= 55;
}

// An icon's main colour: the most common one among its solid pixels (alpha
// 128 and more; 16 levels per channel), as the average of the pixels that
// have it. skip_white leaves near-white pixels out.
static inline bool si_mainColour(const SiImage *icon, bool skip_white, uint8_t out[3])
{
    if (!si_valid(icon))
        return false;
    uint32_t *count = (uint32_t *)calloc(4096 * 4, sizeof(uint32_t));
    if (count == NULL)
        return false;
    for (int y = 0; y < icon->h; y++) {
        for (int x = 0; x < icon->w; x++) {
            const uint8_t *p = si_at(icon, x, y);
            if (p[3] < 128 || (skip_white && si_nearWhite(p)))
                continue;
            uint32_t *bucket = count + 4 * ((p[0] >> 4) << 8 | (p[1] >> 4) << 4 | p[2] >> 4);
            bucket[0]++;
            bucket[1] += p[0];
            bucket[2] += p[1];
            bucket[3] += p[2];
        }
    }
    int best = -1;
    for (int i = 0; i < 4096; i++)
        if (count[4 * i] && (best < 0 || count[4 * i] > count[4 * best]))
            best = i;
    bool ok = best >= 0;
    if (ok) {
        uint32_t n = count[4 * best];
        for (int k = 0; k < 3; k++)
            out[k] = (uint8_t)((count[4 * best + 1 + k] + n / 2) / n);
    }
    free(count);
    return ok;
}

static inline bool si_close(const uint8_t a[3], const uint8_t b[3])
{
    return abs(a[0] - b[0]) <= 48 && abs(a[1] - b[1]) <= 48 && abs(a[2] - b[2]) <= 48;
}

// How many of the icons are filled with c: at least half of their solid
// pixels (alpha 128 and more) close to it, not only an outline.
static inline int si_filledWith(const SiImage *const *own, int n, const uint8_t c[3])
{
    int filled = 0;
    for (int i = 0; i < n; i++) {
        if (!si_valid(own[i]))
            continue;
        unsigned solid = 0, close = 0;
        for (int y = 0; y < own[i]->h; y++) {
            for (int x = 0; x < own[i]->w; x++) {
                const uint8_t *p = si_at(own[i], x, y);
                if (p[3] < 128)
                    continue;
                solid++;
                close += si_close(p, c);
            }
        }
        filled += solid > 0 && close * 2 >= solid;
    }
    return filled;
}

// The colour the theme's own icons share: each icon's main colour is a vote,
// and the colour most of them share (within 48 levels per channel) wins, as
// their average. By icon, not by pixel: one big filled icon outweighed several
// thin ones.
static inline bool si_vote2(const SiImage *const *own, int n, bool skip_white, uint8_t out[3],
                            int *votes_out, int *icons_out);

static inline bool si_vote(const SiImage *const *own, int n, bool skip_white, uint8_t out[3])
{
    int votes, icons;
    return si_vote2(own, n, skip_white, out, &votes, &icons);
}

// As si_vote, also saying how many icons share the colour (votes) and how many
// had one (icons).
static inline bool si_vote2(const SiImage *const *own, int n, bool skip_white, uint8_t out[3],
                            int *votes_out, int *icons_out)
{
    *votes_out = *icons_out = 0;
    uint8_t colours[16][3];
    int m = 0;
    for (int i = 0; i < n && m < 16; i++)
        if (si_mainColour(own[i], skip_white, colours[m]))
            m++;
    int best = -1, best_votes = 0;
    for (int i = 0; i < m; i++) {
        int votes = 0;
        for (int j = 0; j < m; j++)
            votes += si_close(colours[i], colours[j]);
        if (votes > best_votes) {
            best = i;
            best_votes = votes;
        }
    }
    if (best < 0)
        return false;
    *votes_out = best_votes;
    *icons_out = m;
    unsigned sum[3] = {0, 0, 0}, members = 0;
    for (int j = 0; j < m; j++) {
        if (si_close(colours[best], colours[j])) {
            for (int k = 0; k < 3; k++)
                sum[k] += colours[j][k];
            members++;
        }
    }
    for (int k = 0; k < 3; k++)
        out[k] = (uint8_t)((sum[k] + members / 2) / members);
    return true;
}

static inline int si_luma(const uint8_t c[3])
{
    return (299 * c[0] + 587 * c[1] + 114 * c[2]) / 1000;
}

// The mean luma of the background under the menus (the top and bottom eighths
// left out), or -1 without one.
static inline int si_backgroundLuma(const SiImage *bg)
{
    if (!si_valid(bg))
        return -1;
    unsigned long sum = 0, n = 0;
    for (int y = bg->h / 8; y < bg->h * 7 / 8; y += 4) {
        for (int x = 0; x < bg->w; x += 4) {
            sum += (unsigned long)si_luma(si_at(bg, x, y));
            n++;
        }
    }
    return n ? (int)(sum / n) : -1;
}

// The background under the menus is light (mean luma over 170): white icons
// would not show on it.
static inline bool si_lightBackground(const SiImage *bg)
{
    return si_backgroundLuma(bg) > 170;
}

// A colour the theme's icons share is one to copy only when most of them
// have it (at least two, and half of those with a colour): icons of every
// colour (pixel art, pictures) have none, and their most common colour was
// often the background's. And it must stand out on the background (64 levels
// of luma): the theme's black outlines on a black background, or its red on
// a red one, made icons that could not be seen (Contra Miyoo, Beneath The
// Mask; found on all 249 themes of OnionUI/Themes, 28/11).
static inline bool si_shared(int votes, int icons)
{
    return votes >= 2 && votes * 2 >= icons;
}

static inline bool si_standsOut(const uint8_t c[3], const SiImage *background)
{
    int bg = si_backgroundLuma(background);
    return bg < 0 || abs(si_luma(c) - bg) >= 64;
}

// The colour for the borrowed icons, or false to keep them white: when the
// theme's own icons are white too, unless the background is light (icons drawn
// white with dark outlines, as on BMO: then their other colour); and when no
// colour is shared by most of them or it would not show on the background.
// Black outlines are not a colour to copy unless the background is light:
// on pixel-art icons they are the most common colour of each, and a black
// icon was lost on a darker background (Super Onion Entertainment System
// Remix, kicksoda, 4.6.0). Icons filled with black (999-in-1) keep it.
static inline bool si_colourFor(const SiImage *const *own, int n, const SiImage *background,
                                uint8_t out[3])
{
    int votes, icons;
    if (!si_vote2(own, n, false, out, &votes, &icons))
        return false;
    if (si_nearBlack(out) && !si_lightBackground(background) &&
        !si_shared(si_filledWith(own, n, out), votes))
        return false;
    if (!si_nearWhite(out))
        return si_shared(votes, icons) && si_standsOut(out, background);
    return si_lightBackground(background) && si_vote2(own, n, true, out, &votes, &icons) &&
           !si_nearWhite(out) && si_shared(votes, icons) && si_standsOut(out, background);
}

// The built-in icons are white: shades of grey keep their shading, scaled to
// the colour; transparency is kept.
static inline void si_tint(SiImage *icon, const uint8_t c[3])
{
    if (!si_valid(icon))
        return;
    for (int y = 0; y < icon->h; y++) {
        for (int x = 0; x < icon->w; x++) {
            uint8_t *p = si_at(icon, x, y);
            unsigned grey = (p[0] + p[1] + p[2] + 1u) / 3u;
            for (int k = 0; k < 3; k++)
                p[k] = (uint8_t)((c[k] * grey + 127u) / 255u);
        }
    }
}

// The box around an icon's solid pixels (alpha 128 and more); false when it
// has none.
static inline bool si_box(const SiImage *icon, int *bx, int *by, int *bw, int *bh)
{
    if (!si_valid(icon))
        return false;
    int left = icon->w, right = -1, top = icon->h, bottom = -1;
    for (int y = 0; y < icon->h; y++) {
        for (int x = 0; x < icon->w; x++) {
            if (si_at(icon, x, y)[3] >= 128) {
                left = x < left ? x : left;
                right = x > right ? x : right;
                top = y < top ? y : top;
                bottom = y > bottom ? y : bottom;
            }
        }
    }
    if (right < 0)
        return false;
    *bx = left;
    *by = top;
    *bw = right - left + 1;
    *bh = bottom - top + 1;
    return true;
}

static inline int si_median(int *v, int n)
{
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && v[j - 1] > v[j]; j--) {
            int t = v[j];
            v[j] = v[j - 1];
            v[j - 1] = t;
        }
    return v[n / 2];
}

// A part of a picture, copied into a new clear one of w x h at (x, y).
static inline SiImage si_copyRect(const SiImage *src, int sx, int sy, int sw, int sh, int w, int h,
                                  int x, int y)
{
    SiImage out = si_new(w, h);
    if (!si_valid(&out))
        return out;
    for (int j = 0; j < sh; j++) {
        int ty = y + j, fy = sy + j;
        if (ty < 0 || ty >= h || fy < 0 || fy >= src->h)
            continue;
        for (int i = 0; i < sw; i++) {
            int tx = x + i, fx = sx + i;
            if (tx < 0 || tx >= w || fx < 0 || fx >= src->w)
                continue;
            memcpy(si_at(&out, tx, ty), si_at(src, fx, fy), 4);
        }
    }
    return out;
}

// A smaller copy, bilinear, with the colours weighted by their alpha (no dark
// fringe from the clear pixels around the drawing).
static inline SiImage si_scale(const SiImage *src, int w, int h)
{
    SiImage out = si_new(w, h);
    if (!si_valid(&out) || !si_valid(src))
        return out;
    for (int y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) * (float)src->h / (float)h - 0.5f;
        int y0 = (int)fy;
        if (fy < 0) {
            fy = 0;
            y0 = 0;
        }
        int y1 = y0 + 1 < src->h ? y0 + 1 : src->h - 1;
        float wy = fy - (float)y0;
        for (int x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) * (float)src->w / (float)w - 0.5f;
            int x0 = (int)fx;
            if (fx < 0) {
                fx = 0;
                x0 = 0;
            }
            int x1 = x0 + 1 < src->w ? x0 + 1 : src->w - 1;
            float wx = fx - (float)x0;
            const uint8_t *q[4] = {si_at(src, x0, y0), si_at(src, x1, y0), si_at(src, x0, y1),
                                   si_at(src, x1, y1)};
            float f[4] = {(1 - wx) * (1 - wy), wx * (1 - wy), (1 - wx) * wy, wx * wy};
            float a = 0, c[3] = {0, 0, 0};
            for (int k = 0; k < 4; k++) {
                float qa = f[k] * q[k][3];
                a += qa;
                for (int ch = 0; ch < 3; ch++)
                    c[ch] += qa * q[k][ch];
            }
            uint8_t *p = si_at(&out, x, y);
            for (int ch = 0; ch < 3; ch++)
                p[ch] = a > 0 ? (uint8_t)(c[ch] / a + 0.5f) : 0;
            p[3] = (uint8_t)(a + 0.5f);
        }
    }
    return out;
}

// The theme's own icons, measured for si_fit: the median size of their
// drawings (the larger side), of their pictures, and of their drawings'
// centres (doubled, to stay in integers).
typedef struct {
    int size, width, height, centre_x2, centre_y2;
} SiLayout;

static inline bool si_layout(const SiImage *const *own, int n, SiLayout *out)
{
    int sizes[16], widths[16], heights[16], cx[16], cy[16], m = 0;
    for (int i = 0; i < n && m < 16; i++) {
        int bx, by, bw, bh;
        if (!si_box(own[i], &bx, &by, &bw, &bh))
            continue;
        sizes[m] = bw > bh ? bw : bh;
        widths[m] = own[i]->w;
        heights[m] = own[i]->h;
        cx[m] = 2 * bx + bw;
        cy[m] = 2 * by + bh;
        m++;
    }
    if (m == 0)
        return false;
    out->size = si_median(sizes, m);
    out->width = si_median(widths, m);
    out->height = si_median(heights, m);
    out->centre_x2 = si_median(cx, m);
    out->centre_y2 = si_median(cy, m);
    return true;
}

// A borrowed icon as large as the theme's own and in the same place: its
// drawing out of its margin (the built-in ones fill a 48 px slot), scaled
// down, never up, to the theme's median size when more than 15% larger, in a
// picture as large as theirs, its centre where theirs is. Settings draws every
// icon from x 20, so a margin of a different size moved it to the side.
static inline SiImage si_fit(const SiImage *icon, const SiLayout *l)
{
    SiImage none = {0, 0, NULL};
    int bx, by, bw, bh;
    if (!si_box(icon, &bx, &by, &bw, &bh))
        return none;
    SiImage drawing = si_copyRect(icon, bx, by, bw, bh, bw, bh, 0, 0);
    if (!si_valid(&drawing))
        return none;
    int larger = bw > bh ? bw : bh;
    if (larger * 100 > l->size * 115) {
        int w = bw * l->size / larger, h = bh * l->size / larger;
        SiImage smaller = si_scale(&drawing, w > 0 ? w : 1, h > 0 ? h : 1);
        if (si_valid(&smaller)) {
            si_free(&drawing);
            drawing = smaller;
        }
    }
    int w = l->width > drawing.w ? l->width : drawing.w;
    int h = l->height > drawing.h ? l->height : drawing.h;
    int x = (l->centre_x2 - drawing.w) / 2, y = (l->centre_y2 - drawing.h) / 2;
    x = x < 0 ? 0 : x + drawing.w > w ? w - drawing.w : x;
    y = y < 0 ? 0 : y + drawing.h > h ? h - drawing.h : y;
    SiImage placed = si_copyRect(&drawing, 0, 0, drawing.w, drawing.h, w, h, x, y);
    si_free(&drawing);
    return placed;
}

#endif // THEME_SETTINGS_ICONS_H__
