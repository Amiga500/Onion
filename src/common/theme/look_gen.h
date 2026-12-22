#ifndef THEME_LOOK_GEN_H__
#define THEME_LOOK_GEN_H__

// The bars and the selected row of the Look editor (Tweaks > Look, 4.6.2),
// drawn as RGBA pictures: by accentgen --look for the theme (script/
// accent_color.sh) and by Tweaks in the editor, so that what is shown is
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

#endif // THEME_LOOK_GEN_H__
