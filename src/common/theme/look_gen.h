#ifndef THEME_LOOK_GEN_H__
#define THEME_LOOK_GEN_H__

// What the Look editor (Tweaks > Look, 4.6.2) draws itself, as RGBA
// pictures: the bars, the selected row, the home screen's cards from
// Outline on, and its icons. Made by accentgen
// --look, --cards and --icons for the theme (script/accent_color.sh) and by
// Tweaks in the editor, so that what is shown is what is applied. The
// backgrounds are in look_scene.h.

#include <stdint.h>
#include <string.h>

#include "./look_shade.h"
#include "./render/round_aa.h"

// Where the picture goes
typedef enum { LOOKGEN_TOP,
               LOOKGEN_BOTTOM,
               LOOKGEN_ROW,
               LOOKGEN_PLACES } LookgenPlace;
static const char *const LOOKGEN_PLACE_NAMES[LOOKGEN_PLACES] = {"top", "bottom", "row"};

// A bar's shape, and the selected row's
enum { LOOKGEN_NONE,
       LOOKGEN_LINE,
       LOOKGEN_FULL,
       LOOKGEN_ROUNDED,
       LOOKGEN_PILL,
       LOOKGEN_FADE,
       LOOKGEN_OUTLINE,
       LOOKGEN_GLASS,
       LOOKGEN_RAISED,
       LOOKGEN_INSET,
       LOOKGEN_NEON,
       LOOKGEN_DOUBLE,
       LOOKGEN_DOTTED,
       LOOKGEN_WAVE,
       LOOKGEN_SLANT,
       LOOKGEN_CORNERS,
       LOOKGEN_BAR_SHAPES };
enum { LOOKGEN_ROW_FULL,
       LOOKGEN_ROW_ROUNDED,
       LOOKGEN_ROW_PILL,
       LOOKGEN_ROW_OUTLINE,
       LOOKGEN_ROW_SIDE,
       LOOKGEN_ROW_UNDERLINE,
       LOOKGEN_ROW_RAISED,
       LOOKGEN_ROW_INSET,
       LOOKGEN_ROW_NEON,
       LOOKGEN_ROW_SLANT,
       LOOKGEN_ROW_ARROW,
       LOOKGEN_ROW_CORNERS,
       LOOKGEN_ROW_SHAPES };
// Its color: the style's own (the middle of the picture it replaces), one of
// these, or from LOOKGEN_PALETTE on one of the accents (palette.txt's lines)
enum { LOOKGEN_STYLE,
       LOOKGEN_DARK,
       LOOKGEN_LIGHT,
       LOOKGEN_ACCENT,
       LOOKGEN_ACCENT_LIGHT,
       LOOKGEN_ACCENT_DARK,
       LOOKGEN_GREY,
       LOOKGEN_BLACK,
       LOOKGEN_PALETTE };
#define LOOKGEN_COLOURS (LOOKGEN_PALETTE + 15)
// How the color is laid
enum { LOOKGEN_SOLID,
       LOOKGEN_SHADED,
       LOOKGEN_SIDEWAYS,
       LOOKGEN_GLOW,
       LOOKGEN_FADE_OUT,
       LOOKGEN_GLOSSY,
       LOOKGEN_STRIPES,
       LOOKGEN_DOTS,
       LOOKGEN_METAL,
       LOOKGEN_TWO,
       LOOKGEN_FILLS };
// How much of what is under shows: the color's own, 100, 75, 50, 25%
#define LOOKGEN_OPACITIES 5
// Left to right on a bar: the light end on the right, away from the buttons
// and the logo (drawn only, not a value of its own)
#define LOOKGEN_SIDEWAYS_BAR LOOKGEN_FILLS

typedef struct {
    int shape, colour, fill, opacity;
    uint32_t extra; // the accent of the palette
} LookgenBar;

// The four written as in config/display/lookParts: a digit each, the color
// going on with letters (a is 10). shapes: how many the place has.
static inline char lookgen_digit(int n)
{
    return (char)(n < 10 ? '0' + n : 'a' + n - 10);
}

// The number a digit stands for, or -1
static inline int lookgen_value(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : -1;
}

static inline int lookgen_parse(const char *spec, int shapes, LookgenBar *out)
{
    const int max[4] = {shapes, LOOKGEN_COLOURS, LOOKGEN_FILLS, LOOKGEN_OPACITIES};
    int n[4];
    if (spec == NULL || strlen(spec) != 4)
        return 0;
    for (int i = 0; i < 4; i++) {
        n[i] = lookgen_value(spec[i]);
        if (n[i] < 0 || n[i] >= max[i])
            return 0;
    }
    out->shape = n[0], out->colour = n[1], out->fill = n[2], out->opacity = n[3];
    out->extra = 0;
    return 1;
}

static inline int lookgen_find(const char *const *names, int count, const char *name)
{
    for (int i = 0; i < count; i++)
        if (strcmp(names[i], name) == 0)
            return i;
    return -1;
}

// White text is written on the bars and the rows: a light color is made
// darker until it can be read (3:1, relative luminance 0.30; the channels
// squared, near enough to sRGB's curve)
static inline void lookgen_readable(uint8_t c[3])
{
    for (int i = 0; i < 40; i++) {
        const int light = 2126 * c[0] * c[0] / 65025 + 7152 * c[1] * c[1] / 65025 + 722 * c[2] * c[2] / 65025;
        if (light <= 3000)
            return;
        for (int k = 0; k < 3; k++)
            c[k] = (uint8_t)(c[k] * 95 / 100);
    }
}

static inline void lookgen_lighten(const uint8_t c[3], int percent, uint8_t out[3])
{
    for (int k = 0; k < 3; k++)
        out[k] = (uint8_t)(c[k] + (255 - c[k]) * percent / 100);
}

// The color a bar or row is filled with (stroke: its lines are drawn with,
// not darkened, as nothing is written on them), with its own opacity.
// sampled: the middle of the picture it replaces.
static inline void lookgen_colour(const LookgenBar *b, LookgenPlace place, int stroke, uint32_t accent,
                                  const uint8_t sampled[4], uint8_t out[4])
{
    const uint8_t acc[3] = {(uint8_t)(accent >> 16), (uint8_t)(accent >> 8), (uint8_t)accent};
    // darker than the buttons and the logo drawn on a bar, which are in the
    // accent itself; a row's own color is the accent
    const int share = stroke || place == LOOKGEN_ROW ? 100 : 72;
    int colour = b->colour;
    if (stroke && colour == LOOKGEN_STYLE)
        colour = LOOKGEN_ACCENT_LIGHT;
    out[3] = 255;
    switch (colour) {
    case LOOKGEN_STYLE:
        memcpy(out, sampled, 4);
        break;
    case LOOKGEN_DARK:
        out[0] = out[1] = out[2] = 0, out[3] = 110;
        // black at 43% can't be seen on a black page (the Dark style, whose
        // own bar is 18,18,18): a dark grey there
        if (sampled[3] == 255 && sampled[0] < 24 && sampled[1] < 24 && sampled[2] < 24)
            out[0] = out[1] = 34, out[2] = 37, out[3] = 255;
        break;
    case LOOKGEN_LIGHT:
        out[0] = out[1] = out[2] = 255;
        out[3] = stroke ? 200 : 28;
        break;
    case LOOKGEN_ACCENT:
        for (int k = 0; k < 3; k++)
            out[k] = (uint8_t)(acc[k] * share / 100);
        break;
    case LOOKGEN_ACCENT_LIGHT:
        lookgen_lighten(acc, 38, out);
        break;
    case LOOKGEN_ACCENT_DARK:
        for (int k = 0; k < 3; k++)
            out[k] = (uint8_t)(acc[k] * (stroke || place == LOOKGEN_ROW ? 60 : 42) / 100);
        break;
    case LOOKGEN_GREY:
        out[0] = out[1] = stroke ? 120 : 58, out[2] = stroke ? 126 : 64;
        break;
    case LOOKGEN_BLACK:
        out[0] = out[1] = out[2] = 0;
        break;
    default:
        out[0] = (uint8_t)(b->extra >> 16), out[1] = (uint8_t)(b->extra >> 8), out[2] = (uint8_t)b->extra;
        break;
    }
    if (b->opacity > 0)
        out[3] = (uint8_t)(255 * (5 - b->opacity) / 4);
    if (!stroke && (colour == LOOKGEN_ACCENT_LIGHT || ((colour == LOOKGEN_LIGHT || colour == LOOKGEN_STYLE) && b->opacity > 0)))
        lookgen_readable(out);
}

// c at (x, y) of a w x h box, as the fill lays it
static inline void lookgen_fillAt(const uint8_t c[4], int fill, int x, int y, int w, int h, uint8_t out[4])
{
    memcpy(out, c, 4);
    if (fill == LOOKGEN_SOLID)
        return;
    const int along = w > 1 ? x * 256 / (w - 1) : 0, down = h > 1 ? y * 256 / (h - 1) : 0;
    if (fill == LOOKGEN_FADE_OUT) {
        out[3] = (uint8_t)(c[3] * (256 - along) / 256);
        return;
    }
    if (fill == LOOKGEN_TWO) { // to the color next to it
        uint8_t next[3];
        shade_hue(c, -42, next);
        lookgen_readable(next);
        for (int k = 0; k < 3; k++)
            out[k] = (uint8_t)(c[k] + (next[k] - c[k]) * along / 256);
        return;
    }
    if (fill >= LOOKGEN_GLOSSY && fill <= LOOKGEN_METAL) {
        uint8_t lit[3];
        lookgen_lighten(c, fill == LOOKGEN_DOTS ? 24 : 18, lit);
        lookgen_readable(lit);
        float k = 0; // 1 lit, 0 the color, below 0 darker
        if (fill == LOOKGEN_GLOSSY)
            k = down < 118 ? 1.0f - down / 400.0f : -0.28f + 0.28f * (down - 118) / 138.0f;
        else if (fill == LOOKGEN_STRIPES) {
            const int at = (x + y) % 28; // soft edges, 1 px
            k = at < 13 ? 0.8f : at == 13 || at == 27 ? 0.3f : -0.2f;
        }
        else if (fill == LOOKGEN_DOTS) {
            const float dx = (x + (y / 9 % 2) * 6) % 12 - 5.5f, dy = y % 9 - 4;
            k = shade_clamp(2.6f - sqrtf(dx * dx + dy * dy)) - 0.12f;
        }
        else // brushed: light and dark one after the other
            k = 0.6f * sinf(along * 0.0736f) + 0.25f * sinf(along * 0.031f + 1) + 0.12f * (shade_noise(y, 7) - 0.5f);
        for (int i = 0; i < 3; i++)
            out[i] = (uint8_t)(k >= 0 ? c[i] + (lit[i] - c[i]) * fminf(k, 1) : c[i] * (1 + 0.55f * k));
        return;
    }
    int t = fill == LOOKGEN_SHADED ? down : fill == LOOKGEN_SIDEWAYS_BAR ? 256 - along : fill == LOOKGEN_SIDEWAYS ? along : (along < 128 ? 128 - along : along - 128) * 2;
    if (t > 256)
        t = 256;
    else if (t < 0)
        t = 0;
    uint8_t light[3];
    lookgen_lighten(c, 28, light);
    lookgen_readable(light);
    for (int k = 0; k < 3; k++) {
        const int dark = c[k] * 45 / 100;
        out[k] = (uint8_t)(light[k] + (dark - light[k]) * t / 256);
    }
}

// c over the pixel, by cov of ROUND_AA_SAMPLES
static inline void lookgen_over(uint8_t *p, const uint8_t c[4], int cov)
{
    const int a = c[3] * cov * 255 / ROUND_AA_SAMPLES, b = p[3] * (255 * 255 - a) / 255, sum = a + b;
    if (a <= 0 || sum <= 0)
        return;
    for (int k = 0; k < 3; k++)
        p[k] = (uint8_t)((c[k] * a + p[k] * b + sum / 2) / sum);
    p[3] = (uint8_t)((sum + 127) / 255);
}

// A box in the picture, filled; border > 0: only its frame, that wide
static inline void lookgen_box(uint8_t *rgba, int w, int h, int x0, int y0, int bw, int bh, int r, int border,
                               const uint8_t c[4], int fill)
{
    if (bw <= 0 || bh <= 0)
        return;
    if (r > bh / 2)
        r = bh / 2;
    if (r > bw / 2)
        r = bw / 2;
    const int ir = r > border ? r - border : 0;
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
            if (x0 + x < 0 || y0 + y < 0 || x0 + x >= w || y0 + y >= h)
                continue;
            if (border > 0 && x == border + ir && y >= border && y < bh - border && bw > 2 * (border + ir))
                x = bw - border - ir; // the middle of a frame is empty
            int cov = roundAA_coverage(bw, bh, r, x, y);
            if (border > 0)
                cov -= roundAA_coverage(bw - 2 * border, bh - 2 * border, ir, x - border, y - border);
            if (cov <= 0)
                continue;
            uint8_t at[4];
            lookgen_fillAt(c, fill, x, y, bw, bh, at);
            lookgen_over(rgba + ((size_t)(y0 + y) * w + x0 + x) * 4, at, cov);
        }
}

// The whole picture, from clear to c downwards (up: upwards)
static inline void lookgen_ramp(uint8_t *rgba, int w, int h, const uint8_t c[4], int fill, int up)
{
    for (int y = 0; y < h; y++) {
        const int part = h > 1 ? (up ? h - 1 - y : y) * 256 / (h - 1) : 256;
        for (int x = 0; x < w; x++) {
            uint8_t at[4];
            lookgen_fillAt(c, fill, x, h / 2, w, h, at);
            at[3] = (uint8_t)(at[3] * part / 256);
            lookgen_over(rgba + ((size_t)y * w + x) * 4, at, ROUND_AA_SAMPLES);
        }
    }
}

// A line or a frame of one of these can't be seen on a dark page: half of it
// is drawn light, as if cut in the page
static inline int lookgen_isDim(int colour)
{
    return colour == LOOKGEN_DARK || colour == LOOKGEN_BLACK || colour == LOOKGEN_ACCENT_DARK;
}

static const uint8_t LOOKGEN_CUT[4] = {255, 255, 255, 64};

// The line of a bar, 2 high from y0. Faded out, it goes at both its ends: to
// one side only it seemed cut
static inline void lookgen_line(uint8_t *rgba, int w, int y0, const LookgenBar *b, const uint8_t line[4])
{
    const int x0 = 20, bw = w - 40, dim = lookgen_isDim(b->colour), faded = b->fill == LOOKGEN_FADE_OUT;
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < bw; x++) {
            uint8_t at[4];
            lookgen_fillAt(dim && y == 1 ? LOOKGEN_CUT : line, dim || faded ? LOOKGEN_SOLID : b->fill, x, y, bw, 2, at);
            if (faded) {
                const int end = (x < bw - 1 - x ? x : bw - 1 - x) * 1024 / bw; // whole in the middle half
                at[3] = (uint8_t)(at[3] * (end < 256 ? end : 256) / 256);
            }
            lookgen_over(rgba + ((size_t)(y0 + y) * w + x0 + x) * 4, at, ROUND_AA_SAMPLES);
        }
}

// A soft edge round a box, reach wide, over the picture: a shadow or a glow.
// inside: on the box's side of its edge too
static inline void lookgen_halo(uint8_t *rgba, int w, int h, int x0, int y0, int bw, int bh, int r, int reach,
                                const uint8_t c[4], int inside)
{
    for (int y = y0 - reach < 0 ? 0 : y0 - reach; y < h && y < y0 + bh + reach; y++)
        for (int x = x0 - reach < 0 ? 0 : x0 - reach; x < w && x < x0 + bw + reach; x++) {
            const float d = shade_distance(x, y, x0, y0, bw, bh, r);
            if (d >= reach || (inside ? d <= -reach : d < -1))
                continue;
            const float k = 1 - fabsf(d) / reach;
            const uint8_t at[4] = {c[0], c[1], c[2], (uint8_t)(c[3] * k * k)};
            lookgen_over(rgba + ((size_t)y * w + x) * 4, at, ROUND_AA_SAMPLES);
        }
}

// The light on the edge of a box: from above on one that stands out, from
// below (pressed) on one cut in the page
static inline void lookgen_bevel(uint8_t *rgba, int w, int h, int x0, int y0, int bw, int bh, int r, int border,
                                 int strength, int pressed)
{
    for (int y = 0; y < bh; y++) {
        float k = 1 - 2.0f * y / (bh - 1);
        if (pressed)
            k = -k;
        const uint8_t v = k > 0 ? 255 : 0, at[4] = {v, v, v, (uint8_t)(strength * fabsf(k))};
        for (int x = 0; x < bw; x++) {
            if (x0 + x < 0 || y0 + y < 0 || x0 + x >= w || y0 + y >= h)
                continue;
            const int cov = roundAA_coverage(bw, bh, r, x, y) -
                            roundAA_coverage(bw - 2 * border, bh - 2 * border, r > border ? r - border : 0, x - border, y - border);
            if (cov > 0)
                lookgen_over(rgba + ((size_t)(y0 + y) * w + x0 + x) * 4, at, cov);
        }
    }
}

// A box that stands out of the page: its shadow, itself lit from above, no
// border
static inline void lookgen_raised(uint8_t *rgba, int w, int h, int x0, int y0, int bw, int bh, int r, int lift,
                                  const uint8_t c[4], int fill)
{
    const uint8_t shadow[4] = {0, 0, 0, 190};
    lookgen_halo(rgba, w, h, x0, y0 + lift / 2, bw, bh, r, lift * 2, shadow, 0);
    lookgen_box(rgba, w, h, x0, y0, bw, bh, r, 0, c, fill);
    for (int y = 0; y < bh && fill == LOOKGEN_SOLID; y++) {
        const float k = 1 - 2.0f * y / (bh - 1);
        const uint8_t v = k > 0 ? 255 : 0, at[4] = {v, v, v, (uint8_t)(k > 0 ? 30 * k : -90 * k)};
        for (int x = 0; x < bw; x++)
            if (x0 + x >= 0 && y0 + y >= 0 && x0 + x < w && y0 + y < h)
                lookgen_over(rgba + ((size_t)(y0 + y) * w + x0 + x) * 4, at, roundAA_coverage(bw, bh, r, x, y));
    }
    lookgen_bevel(rgba, w, h, x0, y0, bw, bh, r, 1, 120, 0);
}

// One cut in the page: the shadow of its upper edge falls inside
static inline void lookgen_inset(uint8_t *rgba, int w, int h, int x0, int y0, int bw, int bh, int r, int deep,
                                 const uint8_t c[4], int fill)
{
    lookgen_box(rgba, w, h, x0, y0, bw, bh, r, 0, c, fill);
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) {
            if (x0 + x < 0 || y0 + y < 0 || x0 + x >= w || y0 + y >= h)
                continue;
            const int cov = roundAA_coverage(bw, bh, r, x, y);
            const float d = shade_distance(x, y, 0, deep / 2, bw, bh + deep, r), k = shade_clamp(1 + d / deep);
            const uint8_t at[4] = {0, 0, 0, (uint8_t)(170 * k * k)};
            if (cov > 0)
                lookgen_over(rgba + ((size_t)(y0 + y) * w + x0 + x) * 4, at, cov);
        }
    lookgen_bevel(rgba, w, h, x0, y0, bw, bh, r, 1, 70, 1);
}

// A box with its two ends cut slanting
static inline void lookgen_slant(uint8_t *rgba, int w, int x0, int y0, int bw, int bh, const uint8_t c[4], int fill)
{
    for (int y = 0; y < bh; y++) {
        const float left = (bh - 1 - y) * 0.5f, right = bw - y * 0.5f;
        for (int x = 0; x < bw; x++) {
            uint8_t at[4];
            lookgen_fillAt(c, fill, x, y, bw, bh, at);
            lookgen_over(rgba + ((size_t)(y0 + y) * w + x0 + x) * 4, at,
                         (int)(ROUND_AA_SAMPLES * shade_clamp(x + 1 - left) * shade_clamp(right - x)));
        }
    }
}

// Only the corners of a frame, 2 thick, on a faint pane
static inline void lookgen_corners(uint8_t *rgba, int w, int h, int x0, int y0, int bw, int bh, int across, int down,
                                   const uint8_t pane[4], const uint8_t line[4], int fill)
{
    lookgen_box(rgba, w, h, x0, y0, bw, bh, 0, 0, pane, fill);
    for (int i = 0; i < 4; i++) {
        const int x = i & 1 ? x0 + bw - across : x0, y = i & 2 ? y0 + bh - 3 : y0;
        lookgen_box(rgba, w, h, x, y, across, 3, 0, 0, line, LOOKGEN_SOLID);
        lookgen_box(rgba, w, h, i & 1 ? x0 + bw - 3 : x0, i & 2 ? y0 + bh - down : y0 + 3, 3, down - 3, 0, 0, line, LOOKGEN_SOLID);
    }
}

static inline int lookgen_light(const uint8_t c[3])
{
    return 2126 * c[0] * c[0] / 65025 + 7152 * c[1] * c[1] / 65025 + 722 * c[2] * c[2] / 65025;
}

// The buttons and the logo on a bar are in the accent: the bar's color c is
// made darker (or lighter, under a very dark accent) until they stand out
// (1.5:1, 1.3 for B) where they are, as the fill lays it
static inline void lookgen_apart(uint8_t c[4], int fill, uint32_t accent, int w, int h)
{
    static const int places[] = {28, 60, 190}; // A and the page's badge, the logo, B
    const uint8_t acc[3] = {(uint8_t)(accent >> 16), (uint8_t)(accent >> 8), (uint8_t)accent};
    const int own = lookgen_light(acc) + 500, lighter = own < 800;
    // Glossy is lit above the middle: a button has half of itself there
    const int spots = fill == LOOKGEN_GLOSSY ? 6 : 3;
    for (int i = 0; i < 40; i++) {
        int near = 0;
        for (int s = 0; s < spots; s++) {
            const int p = s % 3;
            uint8_t at[4];
            lookgen_fillAt(c, fill, places[p] * w / 640, s < 3 ? h / 2 : h * 3 / 10, w, h, at);
            const int bar = lookgen_light(at) + 500;
            const int least = p < 2 ? 15 : 13; // B, less so: it is never alone
            near |= bar * 10 < own * least && own * 10 < bar * least;
        }
        if (!near)
            return;
        for (int k = 0; k < 3; k++)
            c[k] = (uint8_t)(lighter ? c[k] + (255 - c[k]) * 5 / 100 + (c[k] < 255) : c[k] * 94 / 100);
    }
}

// Too low for a line and its light, which would be drawn outside: a theme's
// own may be 1 high
static inline bool lookgen_fits(int w, int h)
{
    return w >= 48 && h >= 12;
}

// The bar or row b in a w x h picture (a bar is 640 x 60), cleared first
static inline void lookgen_draw(uint8_t *rgba, int w, int h, LookgenPlace place, const LookgenBar *b,
                                uint32_t accent, const uint8_t sampled[4])
{
    uint8_t c[4], line[4], own[4];
    memcpy(own, sampled, 4); // sampled may be in rgba
    lookgen_colour(b, place, 0, accent, own, c);
    lookgen_colour(b, place, 1, accent, own, line);
    memset(rgba, 0, (size_t)w * h * 4);
    if (place == LOOKGEN_ROW) { // a row picture may be low (many rows a page)
        const int y0 = h >= 40 ? 2 : 1, rh = h - 2 * y0;
        switch (b->shape) {
        case LOOKGEN_ROW_ROUNDED:
        case LOOKGEN_ROW_PILL:
            lookgen_box(rgba, w, h, 8, y0, w - 16, rh, b->shape == LOOKGEN_ROW_PILL ? rh / 2 : 12, 0, c, b->fill);
            break;
        case LOOKGEN_ROW_OUTLINE:
            c[3] = (uint8_t)(c[3] * 24 / 100);
            lookgen_box(rgba, w, h, 8, y0, w - 16, rh, 12, 0, c, b->fill);
            lookgen_box(rgba, w, h, 8, y0, w - 16, rh, 12, 2, line, b->fill);
            if (lookgen_isDim(b->colour))
                lookgen_box(rgba, w, h, 9, y0 + 1, w - 18, rh - 2, 11, 1, LOOKGEN_CUT, b->fill == LOOKGEN_FADE_OUT ? b->fill : LOOKGEN_SOLID);
            break;
        case LOOKGEN_ROW_SIDE:
            c[3] = (uint8_t)(c[3] * 30 / 100);
            lookgen_box(rgba, w, h, 0, 0, w, h, 0, 0, c, b->fill);
            lookgen_box(rgba, w, h, 0, 0, 7, h, 0, 0, line, LOOKGEN_SOLID);
            break;
        case LOOKGEN_ROW_UNDERLINE:
            // to the edges of the screen, under the first row, it was taken
            // for a border of the top bar (Andy): it goes at both its ends
            c[3] = (uint8_t)(c[3] * 45 / 100);
            lookgen_ramp(rgba, w, h, c, b->fill, 0);
            lookgen_box(rgba, w, h, 0, h - 3, w, 3, 0, 0, line, b->fill);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    const int end = x < w - 1 - x ? x : w - 1 - x;
                    uint8_t *a = &rgba[((size_t)y * w + x) * 4 + 3];
                    *a = (uint8_t)(end < 8 ? 0 : end < 88 ? *a * (end - 8) / 80 : *a);
                }
            break;
        case LOOKGEN_ROW_RAISED:
            lookgen_raised(rgba, w, h, 10, y0 + 2, w - 20, rh - 7, 12, 4, c, b->fill);
            break;
        case LOOKGEN_ROW_INSET:
            for (int k = 0; k < 3 && b->colour == LOOKGEN_STYLE; k++)
                c[k] = (uint8_t)(c[k] * 70 / 100);
            lookgen_inset(rgba, w, h, 8, y0, w - 16, rh, 12, 9, c, b->fill);
            break;
        case LOOKGEN_ROW_NEON: {
            uint8_t core[4], glow[4];
            memcpy(glow, line, 4), glow[3] = 170;
            lookgen_lighten(line, 45, core), core[3] = 255;
            c[3] = (uint8_t)(c[3] * 16 / 100);
            lookgen_box(rgba, w, h, 10, y0 + 6, w - 20, rh - 12, 12, 0, c, b->fill);
            lookgen_halo(rgba, w, h, 10, y0 + 6, w - 20, rh - 12, 12, 8, glow, 1);
            lookgen_box(rgba, w, h, 10, y0 + 6, w - 20, rh - 12, 12, 2, core, LOOKGEN_SOLID);
            break;
        }
        case LOOKGEN_ROW_SLANT:
            lookgen_slant(rgba, w, 0, y0, w - 8, rh, c, b->fill);
            lookgen_box(rgba, w, h, 0, y0, rh, rh, 0, 0, c, b->fill == LOOKGEN_FADE_OUT ? LOOKGEN_SOLID : b->fill);
            break;
        case LOOKGEN_ROW_ARROW:
            for (int y = 0; y < rh; y++)
                for (int x = 0; x < w - 8; x++) {
                    uint8_t at[4];
                    lookgen_fillAt(c, b->fill, x, y, w - 8, rh, at);
                    lookgen_over(rgba + ((size_t)(y0 + y) * w + x) * 4, at,
                                 (int)(ROUND_AA_SAMPLES * shade_clamp(w - 8 - fabsf(y + 0.5f - rh / 2.0f) * 0.7f - x)));
                }
            break;
        case LOOKGEN_ROW_CORNERS:
            c[3] = (uint8_t)(c[3] * 26 / 100);
            lookgen_corners(rgba, w, h, 8, y0 + 1, w - 16, rh - 2, 20, rh / 3, c, line, b->fill);
            break;
        default:
            lookgen_box(rgba, w, h, 0, 0, w, h, 0, 0, c, b->fill);
        }
        return;
    }
    // a style's own color is as its bar was drawn: only a fill changes it
    const int fill = b->fill == LOOKGEN_SIDEWAYS ? LOOKGEN_SIDEWAYS_BAR : b->fill;
    if (b->colour != LOOKGEN_STYLE || fill != LOOKGEN_SOLID)
        lookgen_apart(c, fill, accent, w, h);
    switch (b->shape) {
    case LOOKGEN_LINE: // towards the page
        lookgen_line(rgba, w, place == LOOKGEN_TOP ? h - 2 : 0, b, line);
        break;
    case LOOKGEN_FULL:
        lookgen_box(rgba, w, h, 0, 0, w, h, 0, 0, c, fill);
        break;
    case LOOKGEN_ROUNDED:
    case LOOKGEN_PILL: // as the styles' own rounded bars
        lookgen_box(rgba, w, h, 8, 7, w - 16, h - 14, b->shape == LOOKGEN_PILL ? (h - 14) / 2 : 12, 0, c, fill);
        break;
    case LOOKGEN_FADE: // from the edge of the screen
        if (b->opacity == 0 && c[3] < 230) {
            c[3] = 230;
            lookgen_readable(c); // white at 8% is a style's light pane, at 90% a white bar
            lookgen_apart(c, fill, accent, w, h);
        }
        lookgen_ramp(rgba, w, h, c, fill, place == LOOKGEN_TOP);
        break;
    case LOOKGEN_OUTLINE:
        lookgen_box(rgba, w, h, 8, 7, w - 16, h - 14, 14, 2, line, fill);
        if (lookgen_isDim(b->colour))
            lookgen_box(rgba, w, h, 9, 8, w - 18, h - 16, 13, 1, LOOKGEN_CUT, fill == LOOKGEN_FADE_OUT ? fill : LOOKGEN_SOLID);
        break;
    case LOOKGEN_GLASS: { // a pane with a lighter edge
        uint8_t pane[4] = {255, 255, 255, 26}, edge[4] = {255, 255, 255, 80};
        if (b->colour != LOOKGEN_STYLE) {
            memcpy(pane, c, 3);
            lookgen_lighten(c, 45, edge);
            pane[3] = 110, edge[3] = 170;
        }
        if (b->opacity > 0) {
            pane[3] = (uint8_t)(pane[3] * (5 - b->opacity) / 4 + (b->opacity == 1 ? 40 : 0));
            edge[3] = (uint8_t)(edge[3] * (5 - b->opacity) / 4 + (b->opacity == 1 ? 40 : 0));
        }
        lookgen_box(rgba, w, h, 8, 7, w - 16, h - 14, 14, 0, pane, fill);
        lookgen_box(rgba, w, h, 8, 7, w - 16, h - 14, 14, 1, edge, fill);
        break;
    }
    case LOOKGEN_RAISED:
        if (b->colour == LOOKGEN_STYLE && b->opacity == 0 && own[3] < 255) // a light pane: dark would not stand out
            c[0] = c[1] = c[2] = 255, c[3] = 40;
        lookgen_raised(rgba, w, h, 10, 6, w - 20, h - 17, 12, 5, c, fill);
        break;
    case LOOKGEN_INSET:
        if (b->colour == LOOKGEN_STYLE && b->opacity == 0 && own[3] < 60)
            c[0] = c[1] = c[2] = 0, c[3] = 90;
        lookgen_inset(rgba, w, h, 8, 7, w - 16, h - 14, 12, 9, c, fill);
        break;
    case LOOKGEN_NEON: { // a tube of light
        const int y0 = place == LOOKGEN_TOP ? h - 11 : 8;
        uint8_t core[4], glow[4];
        memcpy(glow, line, 4), glow[3] = 200;
        lookgen_lighten(line, 55, core), core[3] = 255;
        lookgen_halo(rgba, w, h, 24, y0, w - 48, 3, 1, 10, glow, 0);
        lookgen_box(rgba, w, h, 24, y0, w - 48, 3, 1, 0, core, LOOKGEN_SOLID);
        break;
    }
    case LOOKGEN_DOUBLE: {
        uint8_t thin[4];
        memcpy(thin, line, 4), thin[3] = (uint8_t)(line[3] * 60 / 100);
        lookgen_line(rgba, w, place == LOOKGEN_TOP ? h - 3 : 1, b, line);
        lookgen_box(rgba, w, h, 20, place == LOOKGEN_TOP ? h - 8 : 7, w - 40, 1, 0, 0, thin, b->fill);
        break;
    }
    case LOOKGEN_DOTTED:
        for (int x = 20; x + 5 <= w - 20; x += 13) {
            uint8_t at[4];
            lookgen_fillAt(line, b->fill, x, 1, w, 3, at);
            lookgen_box(rgba, w, h, x, place == LOOKGEN_TOP ? h - 8 : 3, 5, 5, 2, 0, at, LOOKGEN_SOLID);
        }
        break;
    case LOOKGEN_WAVE:
        for (int x = 0; x < w; x++) {
            const float edge = h - 7 + 5 * sinf(x * 6.28318f / 80);
            for (int y = 0; y < h; y++) {
                uint8_t at[4];
                lookgen_fillAt(c, fill, x, y, w, h, at);
                uint8_t *p = rgba + ((size_t)(place == LOOKGEN_TOP ? y : h - 1 - y) * w + x) * 4;
                lookgen_over(p, at, (int)(ROUND_AA_SAMPLES * shade_clamp(edge - y)));
                const uint8_t crest[4] = {line[0], line[1], line[2], 150};
                lookgen_over(p, crest, (int)(ROUND_AA_SAMPLES * shade_clamp(1.5f - fabsf(y + 0.5f - edge))));
            }
        }
        break;
    case LOOKGEN_SLANT:
        lookgen_slant(rgba, w, 4, 7, w - 8, h - 14, c, fill);
        break;
    case LOOKGEN_CORNERS:
        c[3] = (uint8_t)(c[3] * 40 / 100);
        lookgen_corners(rgba, w, h, 8, 7, w - 16, h - 14, 20, 15, c, line, fill);
        break;
    default:
        break;
    }
}

// The home screen's icons, one by one for each tab: a column of
// res/accent/home-icons.png (tools/accent/gen_home_icons.py), one row for
// each tab; 0 is the theme's own
#define LOOKGEN_TABS 6
#define LOOKGEN_ICONS 20
#define LOOKGEN_CELL 128
#define LOOKGEN_CARD_W 156
#define LOOKGEN_CARD_H 328
static const char *const LOOKGEN_TAB_NAMES[LOOKGEN_TABS] = {"recent", "favorite", "game", "retroarch", "app", "setting"};

// An icon of the sheet on a card, in one color: mixed by the share of the
// pixel the line covers, see-through cards too
static inline void lookgen_glyph(uint8_t *card, const uint8_t *sheet, int tab, int icon, const uint8_t colour[4])
{
    enum { W = LOOKGEN_CARD_W,
           CELL = LOOKGEN_CELL };
    const uint8_t *cell = sheet + ((size_t)tab * CELL * LOOKGEN_ICONS + icon) * CELL;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) {
            const int m = cell[y * CELL * LOOKGEN_ICONS + x];
            if (m == 0)
                continue;
            uint8_t *p = card + ((51 + y) * W + (W - CELL) / 2 + x) * 4;
            const int a = colour[3] * m, b = p[3] * (255 - m), sum = a + b;
            for (int c = 0; c < 3 && sum > 0; c++)
                p[c] = (uint8_t)((colour[c] * a + p[c] * b + sum / 2) / sum);
            p[3] = (uint8_t)((sum + 127) / 255);
        }
}

// Games' card (its own icon on it, in any style and colour, RGBA) made the
// card of a tab with one of the other icons (1..19). The cards of a style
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
    if (tab < 0 || tab >= LOOKGEN_TABS || icon < 1 || icon >= LOOKGEN_ICONS)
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
    const uint8_t *cell = sheet + ((size_t)tab * CELL * LOOKGEN_ICONS + icon) * CELL;
    const int left = (W - CELL) / 2, top = 51;
    // 2 px lower, softened: along the rows first, then down them (the same
    // sums as over the whole square, in a few ms instead of 40)
    enum { OUT = 8,
           WEIGHT = (RADIUS + 1) * (RADIUS + 1) * (RADIUS + 1) * (RADIUS + 1) };
    uint16_t soft[CELL][CELL + 2 * OUT];
    for (int y = 0; shadow && y < CELL; y++)
        for (int x = -OUT; x < CELL + OUT; x++) {
            int sum = 0;
            for (int i = -RADIUS; i <= RADIUS; i++)
                if (x + i >= 0 && x + i < CELL)
                    sum += (RADIUS + 1 - (i < 0 ? -i : i)) * cell[y * CELL * LOOKGEN_ICONS + x + i];
            soft[y][x + OUT] = (uint16_t)sum;
        }
    for (int y = -OUT; shadow && y < CELL + OUT; y++)
        for (int x = -OUT; x < CELL + OUT; x++) {
            int sum = 0;
            for (int j = -RADIUS; j <= RADIUS; j++)
                if (y - 2 + j >= 0 && y - 2 + j < CELL)
                    sum += (RADIUS + 1 - (j < 0 ? -j : j)) * soft[y - 2 + j][x + OUT];
            uint8_t *p = card + ((top + y) * W + left + x) * 4;
            int px = left + x;
            if (sum == 0 || px <= L || px >= R)
                continue;
            for (int c = 0; c < 3; c++)
                p[c] = (uint8_t)(p[c] - p[c] * sum / WEIGHT * 55 / 25500);
        }
    lookgen_glyph(card, sheet, tab, icon, colour);
}

// The home cards of the styles made here, any color: Outline (the accent
// round them), Horizon (dark glass, a white line round the selected one),
// Retro (black, the accent round them)
enum { LOOKGEN_CARDS_OUTLINE,
       LOOKGEN_CARDS_HORIZON,
       LOOKGEN_CARDS_RETRO,
       LOOKGEN_CARDS_RAISED,
       LOOKGEN_CARDS_INSET,
       LOOKGEN_CARDS_NEON,
       LOOKGEN_CARDS_GLASS,
       LOOKGEN_CARDS_TWO,
       LOOKGEN_CARDS_ROUND,
       LOOKGEN_CARDS_CORNERS,
       LOOKGEN_CARDS_STRIPES,
       LOOKGEN_CARDS_BASE,
       LOOKGEN_CARDS_TILES,
       LOOKGEN_CARDS };

// The other ten. The shape is where the theme's cards are in their pictures.
static inline void lookgen_card2(uint8_t *card, const uint8_t *sheet, int kind, int tab, int icon, int selected,
                                 const uint8_t acc[3], const uint8_t light[3])
{
    enum { W = LOOKGEN_CARD_W,
           H = LOOKGEN_CARD_H,
           X = 10,
           Y = 24,
           BW = 137,
           BH = 249 };
    uint8_t c[4] = {0, 0, 0, 255}, line[4] = {light[0], light[1], light[2], 255}, glyph[4] = {255, 255, 255, 255};
    int glyph_shadow = 0;
    memset(card, 0, W * H * 4);
    if (!selected)
        for (int k = 0; k < 3; k++)
            glyph[k] = (uint8_t)(light[k] + (255 - light[k]) * 45 / 100);
    switch (kind) {
    case LOOKGEN_CARDS_RAISED: // no border: a shadow, and light from above
        for (int k = 0; k < 3; k++)
            c[k] = (uint8_t)(selected ? acc[k] : 34 + (acc[k] - 34) * 26 / 100);
        if (selected)
            lookgen_raised(card, W, H, X, Y - 5, BW, BH, 18, 9, c, LOOKGEN_SOLID);
        else
            lookgen_raised(card, W, H, X + 3, Y + 4, BW - 6, BH - 8, 16, 5, c, LOOKGEN_SOLID);
        glyph_shadow = 1;
        break;
    case LOOKGEN_CARDS_INSET:
        for (int k = 0; k < 3; k++)
            c[k] = (uint8_t)(selected ? acc[k] * 80 / 100 : acc[k] * 16 / 100);
        c[3] = selected ? 255 : 150;
        lookgen_inset(card, W, H, X, Y, BW, BH, 16, 14, c, LOOKGEN_SOLID);
        break;
    case LOOKGEN_CARDS_NEON:
        c[3] = 140;
        lookgen_box(card, W, H, X, Y, BW, BH, 16, 0, c, LOOKGEN_SOLID);
        if (selected) {
            const uint8_t glow[4] = {light[0], light[1], light[2], 210};
            lookgen_halo(card, W, H, X, Y, BW, BH, 16, 10, glow, 1);
            lookgen_lighten(light, 45, line);
        }
        else {
            line[3] = 110;
            memcpy(glyph, light, 3);
        }
        lookgen_box(card, W, H, X, Y, BW, BH, 16, 2, line, LOOKGEN_SOLID);
        break;
    case LOOKGEN_CARDS_GLASS: // lighter above, a thin bright edge
        for (int y = 0; y < BH; y++)
            for (int x = 0; x < BW; x++) {
                const float k = shade_clamp(1 - (y + x * 0.5f) / 260.0f);
                const uint8_t at[4] = {255, 255, 255, (uint8_t)((selected ? 34 : 12) + (selected ? 100 : 46) * k)};
                lookgen_over(card + ((size_t)(Y + y) * W + X + x) * 4, at, roundAA_coverage(BW, BH, 20, x, y));
            }
        line[0] = line[1] = line[2] = 255, line[3] = selected ? 200 : 60;
        lookgen_box(card, W, H, X, Y, BW, BH, 20, selected ? 2 : 1, line, LOOKGEN_SOLID);
        break;
    case LOOKGEN_CARDS_TWO: { // from the accent to the color next to it
        uint8_t next[3];
        shade_hue(acc, -42, next);
        for (int y = 0; y < BH; y++)
            for (int x = 0; x < BW; x++) {
                const float k = shade_clamp((x * 0.6f + y) / 320.0f);
                uint8_t at[4] = {0, 0, 0, (uint8_t)(selected ? 255 : 130)};
                for (int i = 0; i < 3; i++) // darker for the grey label on it
                    at[i] = (uint8_t)((acc[i] + (next[i] - acc[i]) * k) * (selected ? 1 : 0.5f));
                lookgen_over(card + ((size_t)(Y + y) * W + X + x) * 4, at, roundAA_coverage(BW, BH, 22, x, y));
            }
        break;
    }
    case LOOKGEN_CARDS_ROUND: // a disc behind the icon, no card
        memcpy(c, acc, 3), c[3] = selected ? 255 : 60;
        lookgen_box(card, W, H, 2, 39, 152, 152, 76, 0, c, LOOKGEN_SOLID);
        if (selected)
            lookgen_box(card, W, H, 2, 39, 152, 152, 76, 2, line, LOOKGEN_SOLID);
        break;
    case LOOKGEN_CARDS_CORNERS: {
        const uint8_t pane[4] = {light[0], light[1], light[2], (uint8_t)(selected ? 46 : 0)};
        if (!selected)
            line[3] = 110;
        lookgen_corners(card, W, H, X, Y, BW, BH, selected ? 34 : 22, selected ? 34 : 22, pane, line, LOOKGEN_SOLID);
        break;
    }
    case LOOKGEN_CARDS_STRIPES:
        for (int k = 0; k < 3; k++)
            c[k] = (uint8_t)(acc[k] * (selected ? 88 : 34) / 100);
        lookgen_box(card, W, H, X, Y, BW, BH, 10, 0, c, LOOKGEN_STRIPES);
        if (!selected) { // quieter: the icon and the name are grey, and on top of them
            c[3] = 165;
            lookgen_box(card, W, H, X, Y, BW, BH, 10, 0, c, LOOKGEN_SOLID);
        }
        break;
    case LOOKGEN_CARDS_BASE: // a dark card on an accent foot
        c[3] = selected ? 150 : 80;
        lookgen_box(card, W, H, X, Y, BW, BH, 6, 0, c, LOOKGEN_SOLID);
        lookgen_box(card, W, H, X, Y + BH - (selected ? 14 : 5), BW, selected ? 14 : 5, 0, 0, line, LOOKGEN_SOLID);
        break;
    default: // flat, square
        for (int k = 0; k < 3; k++)
            c[k] = (uint8_t)(acc[k] * (selected ? 100 : 45) / 100);
        lookgen_box(card, W, H, selected ? X - 6 : X, selected ? Y - 6 : Y, selected ? BW + 12 : BW, selected ? BH + 12 : BH, 0, 0, c, LOOKGEN_SOLID);
        break;
    }
    if (tab < 0 || tab >= LOOKGEN_TABS || icon < 0 || icon >= LOOKGEN_ICONS)
        return;
    if (glyph_shadow) { // 3 lower
        const uint8_t dark[4] = {0, 0, 0, 120};
        lookgen_glyph(card + 3 * W * 4, sheet, tab, icon, dark);
    }
    lookgen_glyph(card, sheet, tab, icon, glyph);
}

static inline void lookgen_card(uint8_t *card, const uint8_t *sheet, int kind, int tab, int icon, int selected, uint32_t accent)
{
    const uint8_t acc[3] = {(uint8_t)(accent >> 16), (uint8_t)(accent >> 8), (uint8_t)accent};
    uint8_t fill[4] = {0, 0, 0, 0}, edge[4] = {255, 255, 255, 0}, glyph[4] = {255, 255, 255, 255}, light[3];
    int border = 2;
    lookgen_lighten(acc, 38, light);
    if (kind >= LOOKGEN_CARDS_RAISED) {
        lookgen_card2(card, sheet, kind, tab, icon, selected, acc, light);
        return;
    }
    if (kind == LOOKGEN_CARDS_OUTLINE) {
        if (selected) {
            memcpy(fill, acc, 3), fill[3] = 255;
            memcpy(edge, light, 3), edge[3] = 255;
        }
        else {
            for (int k = 0; k < 3; k++)
                edge[k] = (uint8_t)(acc[k] * 80 / 100);
            edge[3] = 255;
            memcpy(glyph, light, 3);
        }
    }
    else if (kind == LOOKGEN_CARDS_HORIZON) {
        fill[3] = selected ? 130 : 55;
        edge[3] = selected ? 230 : 0;
        if (!selected)
            memcpy(glyph, light, 3);
    }
    else {
        fill[0] = fill[1] = 8, fill[2] = 10, fill[3] = selected ? 235 : 170;
        border = selected ? 3 : 1;
        edge[3] = 255;
        for (int k = 0; k < 3; k++) {
            edge[k] = selected ? light[k] : (uint8_t)(acc[k] * 60 / 100);
            glyph[k] = selected ? light[k] : (uint8_t)(light[k] * 72 / 100);
        }
    }
    memset(card, 0, LOOKGEN_CARD_W * LOOKGEN_CARD_H * 4);
    // where the theme's cards are in their pictures
    lookgen_box(card, LOOKGEN_CARD_W, LOOKGEN_CARD_H, 10, 24, 137, 249, 16, 0, fill, LOOKGEN_SOLID);
    if (edge[3] > 0)
        lookgen_box(card, LOOKGEN_CARD_W, LOOKGEN_CARD_H, 10, 24, 137, 249, 16, border, edge, LOOKGEN_SOLID);
    if (tab >= 0 && tab < LOOKGEN_TABS && icon >= 0 && icon < LOOKGEN_ICONS)
        lookgen_glyph(card, sheet, tab, icon, glyph);
}

#endif // THEME_LOOK_GEN_H__
