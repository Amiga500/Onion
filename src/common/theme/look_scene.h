#ifndef THEME_LOOK_SCENE_H__
#define THEME_LOOK_SCENE_H__

// The Look editor's backgrounds (4.6.2) made on the console, in any accent,
// and the user's own pictures fitted to the screen: 640 x 480, RGBA, drawn
// as they are seen. A theme's file is stored upside down
// (theme/background.h): lookscene_turn() before it is written.

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define LOOKSCENE_W 640
#define LOOKSCENE_H 480

// The icons of the last two (res/accent/scene-icons.png, made by
// tools/accent/gen_scene_icons.py): grey, a screen of app icons with 128 for
// the page, then one of line icons with 0 for the page
#define LOOKSCENE_SHEET_H (LOOKSCENE_H * 2)

typedef enum { LOOKSCENE_OUTLINE, // almost black
               LOOKSCENE_HORIZON, // the accent rising from the foot
               LOOKSCENE_RETRO,   // a grid that runs away
               LOOKSCENE_STRIPES,
               LOOKSCENE_WAVES,
               LOOKSCENE_STARS,
               LOOKSCENE_APPS,  // the app icons in relief, fading down
               LOOKSCENE_LINES, // the home screen's line icons
               LOOKSCENE_COUNT } LookScene;

static inline void lookscene_mix(uint8_t *p, const uint8_t c[3], float k)
{
    for (int i = 0; i < 3; i++)
        p[i] = (uint8_t)(p[i] + (c[i] - p[i]) * k + 0.5f);
}

static inline float lookscene_clamp(float v)
{
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

// sheet: the icons, LOOKSCENE_W x LOOKSCENE_SHEET_H; NULL (not read) leaves
// their page without them. level: how strong the drawing on the page is, 0
// strong, 1 medium, 2 light; from Stripes on, the first three have one only
static inline void lookscene_draw(uint8_t *rgba, LookScene scene, uint32_t accent, int level, const uint8_t *sheet)
{
    static const float levels[2][3] = {{1, 0.65f, 0.35f}, {1, 0.75f, 0.55f}}; // the stars are small
    const float strength = levels[scene == LOOKSCENE_STARS][level < 0 || level > 2 ? 0 : level];
    static const uint8_t black[3] = {0, 0, 0};
    const uint8_t acc[3] = {(uint8_t)(accent >> 16), (uint8_t)(accent >> 8), (uint8_t)accent};
    const int horizon = 356; // under the dots of the home screen's pages
    float wave[3][LOOKSCENE_W];
    for (int i = 0; scene == LOOKSCENE_WAVES && i < 3; i++)
        for (int x = 0; x < LOOKSCENE_W; x++)
            wave[i][x] = 300 + 62 * i + 26 * sinf(x * (0.0102f - 0.0014f * i) + 1.9f * i) + 9 * sinf(x * 0.023f + i);
    for (int y = 0; y < LOOKSCENE_H; y++) {
        // what the whole row has in common
        uint8_t row[3] = {8, 8, 10};
        const float down = y / 479.0f;
        float across = 0; // Retro: how near the row is to one of the grid's
        if (scene == LOOKSCENE_OUTLINE)
            row[0] = row[1] = 13, row[2] = 15;
        else if (scene == LOOKSCENE_HORIZON)
            lookscene_mix(row, acc, 0.03f + 0.62f * powf(y > 150 ? (y - 150) / 329.0f : 0, 1.6f));
        else if (scene == LOOKSCENE_RETRO) {
            lookscene_mix(row, acc, y < horizon ? 0.05f + 0.20f * down : 0.12f);
            float line = horizon, step = 5;
            for (; line < LOOKSCENE_H; line += step, step *= 1.45f)
                if (y >= horizon)
                    across = fmaxf(across, 1 - fabsf(y - line));
        }
        else if (scene == LOOKSCENE_STRIPES || scene == LOOKSCENE_LINES)
            lookscene_mix(row, acc, 0.13f);
        else if (scene == LOOKSCENE_APPS)
            lookscene_mix(row, acc, 0.24f - 0.18f * down);
        else
            lookscene_mix(row, acc, 0.06f + 0.10f * down);
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            p[0] = row[0], p[1] = row[1], p[2] = row[2], p[3] = 255;
            if (scene == LOOKSCENE_RETRO && y >= horizon) {
                // the lines meet above the horizon, 26 px apart on it
                const float gap = 26 + 94 * (y - horizon) / 124.0f;
                float off = fabsf(x - 319.5f) / gap;
                off = fabsf(off - floorf(off + 0.5f)) * gap;
                lookscene_mix(p, acc, 0.58f * fmaxf(across, lookscene_clamp(1.2f - off)));
            }
            else if (scene == LOOKSCENE_STRIPES) {
                const int at = (x + y) % 56; // soft edges, 1 px
                const float k = at < 27 ? 1 : at == 27 || at == 55 ? 0.5f : 0;
                lookscene_mix(p, acc, 0.12f * k * strength);
            }
            else if (scene == LOOKSCENE_WAVES)
                for (int i = 0; i < 3; i++)
                    lookscene_mix(p, acc, 0.17f * lookscene_clamp(y - wave[i][x]) * strength);
            else if (scene == LOOKSCENE_APPS && sheet != NULL) {
                const float k = (sheet[(size_t)y * LOOKSCENE_W + x] - 128) / 127.0f * lookscene_clamp(1.25f - 1.05f * down);
                lookscene_mix(p, k > 0 ? acc : black, (k > 0 ? 0.19f * k : -0.45f * k) * strength);
            }
            else if (scene == LOOKSCENE_LINES && sheet != NULL)
                lookscene_mix(p, acc, 0.17f * sheet[(size_t)(y + LOOKSCENE_H) * LOOKSCENE_W + x] / 255.0f * strength);
        }
    }
    if (scene != LOOKSCENE_STARS)
        return;
    // always the same sky: a small generator of numbers of its own
    uint32_t seed = 462;
    for (int n = 0; n < 230; n++) {
        seed = seed * 1103515245u + 12345u;
        const int x = 2 + (int)((seed >> 8) % (LOOKSCENE_W - 4));
        seed = seed * 1103515245u + 12345u;
        const int y = 2 + (int)((seed >> 8) % (LOOKSCENE_H - 4));
        seed = seed * 1103515245u + 12345u;
        const int kind = (int)((seed >> 8) % 100);
        const float light = 0.40f + 0.55f * ((seed >> 20) % 100) / 100.0f;
        const uint8_t white[3] = {255, 255, 255};
        uint8_t star[3] = {acc[0], acc[1], acc[2]};
        lookscene_mix(star, white, kind % 3 ? 0.45f : 0.85f);
        const int r = kind < 8 ? 2 : kind < 35 ? 1 : 0;
        for (int j = -r; j <= r; j++)
            for (int i = -r; i <= r; i++) {
                const float far = sqrtf((float)(i * i + j * j));
                if (far <= r + 0.2f)
                    lookscene_mix(rgba + ((size_t)(y + j) * LOOKSCENE_W + x + i) * 4, star, light * (1 - far / (r + 1)) * strength);
            }
    }
}

// A picture of any size over the whole screen: enlarged or made smaller by
// the same amount both ways, cut evenly at the sides that stay out, each
// pixel the mean of those it covers. bpp 3 or 4, a see-through one on black.
static inline void lookscene_fit(uint8_t *rgba, const uint8_t *src, int w, int h, int bpp)
{
    const float kx = (float)w / LOOKSCENE_W, ky = (float)h / LOOKSCENE_H, k = kx < ky ? kx : ky;
    const float left = (w - k * LOOKSCENE_W) / 2, top = (h - k * LOOKSCENE_H) / 2;
    for (int y = 0; y < LOOKSCENE_H; y++)
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            float sum[3] = {0, 0, 0}, all = 0;
            float x0 = left + x * k, y0 = top + y * k, x1 = x0 + k, y1 = y0 + k;
            if (k < 1) { // between the four around it
                x0 += k / 2 - 0.5f, y0 += k / 2 - 0.5f;
                x1 = x0 + 1, y1 = y0 + 1;
            }
            for (int j = (int)floorf(y0); j < y1; j++) {
                const float hh = fminf(y1, j + 1) - fmaxf(y0, j);
                const int sy = j < 0 ? 0 : j >= h ? h - 1 : j;
                for (int i = (int)floorf(x0); i < x1; i++) {
                    const float part = hh * (fminf(x1, i + 1) - fmaxf(x0, i));
                    if (part <= 0)
                        continue;
                    const uint8_t *q = src + ((size_t)sy * w + (i < 0 ? 0 : i >= w ? w - 1 : i)) * bpp;
                    const float a = bpp == 4 ? part * q[3] / 255 : part;
                    sum[0] += q[0] * a, sum[1] += q[1] * a, sum[2] += q[2] * a;
                    all += part;
                }
            }
            for (int c = 0; c < 3; c++)
                p[c] = all > 0 ? (uint8_t)(sum[c] / all + 0.5f) : 0;
            p[3] = 255;
        }
}

// The user's picture made darker for the white text: 0 as it is, 1, 2
static inline void lookscene_darken(uint8_t *rgba, int dark)
{
    static const int keep[3] = {256, 166, 97}; // 100, 65, 38%
    if (dark < 1 || dark > 2)
        return;
    for (size_t i = 0; i < (size_t)LOOKSCENE_W * LOOKSCENE_H; i++, rgba += 4)
        for (int c = 0; c < 3; c++)
            rgba[c] = (uint8_t)(rgba[c] * keep[dark] / 256);
}

static inline void lookscene_turn(uint8_t *rgba)
{
    const size_t n = (size_t)LOOKSCENE_W * LOOKSCENE_H;
    for (size_t i = 0; i < n / 2; i++)
        for (int c = 0; c < 4; c++) {
            uint8_t *a = rgba + i * 4 + c, *b = rgba + (n - 1 - i) * 4 + c, t = *a;
            *a = *b;
            *b = t;
        }
}

// The first row of the screen behind a cover in a list (Open MainUI draws
// preview-bg.png there, against the right edge)
#define LOOKSCENE_PANE_Y 60

// The pane behind a list's cover (px, w x h, RGBA) in the colors of the
// background it stands on (RGB, as stored: upside down); how see-through it
// is stays the theme's, so it still covers the selected row's end.
static inline void lookscene_pane(uint8_t *px, int w, int h, const uint8_t *background)
{
    for (int y = 0; y < h; y++) {
        const int row = y + LOOKSCENE_PANE_Y < LOOKSCENE_H ? y + LOOKSCENE_PANE_Y : LOOKSCENE_H - 1;
        for (int x = 0; x < w; x++, px += 4) {
            const size_t at = (size_t)row * LOOKSCENE_W + LOOKSCENE_W - w + x;
            const uint8_t *from = background + ((size_t)LOOKSCENE_W * LOOKSCENE_H - 1 - at) * 3;
            px[0] = from[0], px[1] = from[1], px[2] = from[2];
        }
    }
}

#endif // THEME_LOOK_SCENE_H__
