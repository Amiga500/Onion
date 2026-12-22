#ifndef THEME_LOOK_GEN_H__
#define THEME_LOOK_GEN_H__

// The bars, the selected row and the home screen's icons of the Look editor
// (Tweaks > Look, 4.6.2),
// drawn as RGBA pictures: by accentgen --look and --icons for the theme
// (script/accent_color.sh) and by Tweaks in the editor, so that what is shown is
// what is applied.

#include <stdint.h>
#include <string.h>

#include "./render/round_aa.h"

typedef enum { LOOKGEN_NONE,
               LOOKGEN_FULL,
               LOOKGEN_ROUNDED,
               LOOKGEN_PILL,
               LOOKGEN_LINE,
               LOOKGEN_ROW,
               LOOKGEN_SHAPES } LookgenShape;
static const char *const LOOKGEN_SHAPE_NAMES[LOOKGEN_SHAPES] = {"none", "full", "rounded", "pill", "line", "row"};

// The bars' color: the style's own (the middle of its bar), or one of these
typedef enum { LOOKGEN_STYLE,
               LOOKGEN_DARK,
               LOOKGEN_LIGHT,
               LOOKGEN_ACCENT,
               LOOKGEN_COLOURS } LookgenColour;
static const char *const LOOKGEN_COLOUR_NAMES[LOOKGEN_COLOURS] = {"style", "dark", "light", "accent"};

static inline int lookgen_find(const char *const *names, int count, const char *name)
{
    for (int i = 0; i < count; i++)
        if (strcmp(names[i], name) == 0)
            return i;
    return -1;
}

// sampled: the middle of the picture the bar or row replaces. A line is in
// the accent, whatever the bars' color.
static inline void lookgen_colour(LookgenShape shape, LookgenColour colour, uint32_t accent,
                                  const uint8_t sampled[4], uint8_t out[4])
{
    static const uint8_t dark[4] = {0, 0, 0, 110}, light[4] = {255, 255, 255, 28};
    if (shape == LOOKGEN_LINE || colour == LOOKGEN_ACCENT) {
        const int share = shape == LOOKGEN_LINE ? 100 : 45;
        // darker than the buttons and the logo drawn on it, which are in
        // the accent itself
        for (int i = 0; i < 3; i++)
            out[i] = (uint8_t)(((accent >> (16 - 8 * i)) & 0xFF) * share / 100);
        out[3] = 255;
        return;
    }
    // black at 43% can't be seen on a black page (the Dark style, whose own
    // bar is 18,18,18): a dark grey there
    if (colour == LOOKGEN_DARK && sampled[3] == 255 && sampled[0] < 24 && sampled[1] < 24 && sampled[2] < 24) {
        out[0] = out[1] = 34, out[2] = 37, out[3] = 255;
        return;
    }
    memcpy(out, colour == LOOKGEN_DARK ? dark : colour == LOOKGEN_LIGHT ? light
                                                                        : sampled,
           4);
}

// The shape in a transparent w x h picture (a bar is 640 x 60)
static inline void lookgen_draw(uint8_t *rgba, int w, int h, LookgenShape shape, const uint8_t colour[4])
{
    int x0 = 0, y0 = 0, bw = w, bh = h, r = 0;
    memset(rgba, 0, (size_t)w * h * 4);
    switch (shape) {
    case LOOKGEN_ROUNDED:
    case LOOKGEN_PILL: // as the styles' own rounded bars
        x0 = 8, y0 = 7, bw = w - 16, bh = h - 14;
        r = shape == LOOKGEN_PILL ? bh / 2 : 12;
        break;
    case LOOKGEN_LINE:
        x0 = 20, y0 = h - 2, bw = w - 40, bh = 2;
        break;
    case LOOKGEN_ROW: // a row picture may be low (many rows a page)
        x0 = 8, y0 = h >= 40 ? 2 : 1, bw = w - 16, bh = h - 2 * y0;
        r = 12;
        break;
    case LOOKGEN_FULL:
        break;
    default:
        return;
    }
    if (bw <= 0 || bh <= 0)
        return;
    if (r > bh / 2)
        r = bh / 2;
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
            uint8_t *p = rgba + ((size_t)(y0 + y) * w + x0 + x) * 4;
            memcpy(p, colour, 3);
            p[3] = (uint8_t)(colour[3] * roundAA_coverage(bw, bh, r, x, y) / ROUND_AA_SAMPLES);
        }
}

// The home screen's icons, one by one for each tab: 0 the theme's own, 1..4 a
// column of res/accent/home-icons.png (tools/accent/gen_home_icons.py), one
// row for each tab
#define LOOKGEN_TABS 6
#define LOOKGEN_ICONS 4
#define LOOKGEN_CELL 128
#define LOOKGEN_CARD_W 156
#define LOOKGEN_CARD_H 328
static const char *const LOOKGEN_TAB_NAMES[LOOKGEN_TABS] = {"recent", "favorite", "game", "retroarch", "app", "setting"};

// Games' card (its own icon on it, in any style and colour, RGBA) made the
// card of a tab with one of the other icons (1..4). The cards of a style
// differ only by the icon, and Games' leaves a margin on both sides: the
// empty card is each row from one margin to the other. The color is the
// icon's own, and the shadow is there when it has one. sheet: grey,
// LOOKGEN_ICONS x LOOKGEN_TABS cells.
static inline void lookgen_icon(uint8_t *card, const uint8_t *sheet, int tab, int icon)
{
    enum { W = LOOKGEN_CARD_W,
           L = 16,
           R = 140,
           TOP = 46,
           BOTTOM = 192,
           CELL = LOOKGEN_CELL,
           RADIUS = 3 };
    if (tab < 0 || tab >= LOOKGEN_TABS || icon < 1 || icon > LOOKGEN_ICONS)
        return;
    uint8_t colour[4];
    memcpy(colour, card + (110 * W + 32) * 4, 4); // the console's left side
    const uint8_t *under = card + (179 * W + 78) * 4, *clean = card + (179 * W + L) * 4;
    const int shadow = clean[3] == 255 && under[1] + 3 < clean[1];

    for (int y = TOP; y < BOTTOM; y++) {
        uint8_t *row = card + y * W * 4;
        for (int x = L + 1; x < R; x++)
            for (int c = 0; c < 4; c++)
                row[x * 4 + c] = (uint8_t)((row[L * 4 + c] * (R - x) + row[R * 4 + c] * (x - L) + (R - L) / 2) / (R - L));
    }
    const uint8_t *cell = sheet + ((size_t)tab * CELL * LOOKGEN_ICONS + icon - 1) * CELL;
    const int left = (W - CELL) / 2, top = 51;
#define LOOKGEN_AT(x, y) ((x) < 0 || (y) < 0 || (x) >= CELL || (y) >= CELL ? 0 : cell[(y) * CELL * LOOKGEN_ICONS + (x)])
    for (int y = -8; shadow && y < CELL + 8; y++)
        for (int x = -8; x < CELL + 8; x++) {
            int sum = 0, weight = 0; // 2 px lower, softened
            for (int j = -RADIUS; j <= RADIUS; j++)
                for (int i = -RADIUS; i <= RADIUS; i++) {
                    int w = (RADIUS + 1 - (i < 0 ? -i : i)) * (RADIUS + 1 - (j < 0 ? -j : j));
                    sum += w * LOOKGEN_AT(x + i, y - 2 + j);
                    weight += w;
                }
            uint8_t *p = card + ((top + y) * W + left + x) * 4;
            int px = left + x;
            if (sum == 0 || px <= L || px >= R)
                continue;
            for (int c = 0; c < 3; c++)
                p[c] = (uint8_t)(p[c] - (int)((int64_t)p[c] * sum / weight * 55 / 25500));
        }
    // mixed by the share of the pixel the line covers, see-through cards too
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) {
            const int m = LOOKGEN_AT(x, y);
            if (m == 0)
                continue;
            uint8_t *p = card + ((top + y) * W + left + x) * 4;
            const int a = colour[3] * m, b = p[3] * (255 - m), sum = a + b;
            for (int c = 0; c < 3 && sum > 0; c++)
                p[c] = (uint8_t)((colour[c] * a + p[c] * b + sum / 2) / sum);
            p[3] = (uint8_t)((sum + 127) / 255);
        }
#undef LOOKGEN_AT
}

#endif // THEME_LOOK_GEN_H__
