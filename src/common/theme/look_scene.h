#ifndef THEME_LOOK_SCENE_H__
#define THEME_LOOK_SCENE_H__

// The Look editor's backgrounds (4.6.2) made on the console, in any accent,
// and the user's own pictures fitted to the screen: 640 x 480, RGBA, drawn
// as they are seen. A theme's file is stored upside down
// (theme/background.h): lookscene_turn() before it is written.

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "./look_shade.h"

#define LOOKSCENE_W 640
#define LOOKSCENE_H 480

// The icons of App icons and Line icons (res/accent/scene-icons.png, made by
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
               LOOKSCENE_SATIN, // folds of light, for cards that stand out
               LOOKSCENE_HEXAGONS,
               LOOKSCENE_BOKEH, // lights out of focus
               LOOKSCENE_RAYS,
               LOOKSCENE_MOUNTAINS,
               LOOKSCENE_CITY,
               LOOKSCENE_AURORA,
               LOOKSCENE_CONTOURS, // as on a map
               LOOKSCENE_CHECKS,
               LOOKSCENE_CARBON,
               LOOKSCENE_PIXELS,
               LOOKSCENE_DIAMONDS,
               LOOKSCENE_CIRCUIT,
               LOOKSCENE_RAIN,
               LOOKSCENE_DUNES, // look_scene_more.h, to Halftone
               LOOKSCENE_SUNSET,
               LOOKSCENE_LIGHTNING,
               LOOKSCENE_TERRAIN,
               LOOKSCENE_CONSTELLATIONS,
               LOOKSCENE_LOWPOLY,
               LOOKSCENE_EQUALIZER,
               LOOKSCENE_BRICKS,
               LOOKSCENE_MAZE,
               LOOKSCENE_GAMEPADS,
               LOOKSCENE_PINES,
               LOOKSCENE_SNOW,
               LOOKSCENE_TRIANGLES,
               LOOKSCENE_HALFTONE,
               LOOKSCENE_ALIENS, // look_scene_extra.h, to Puzzle
               LOOKSCENE_CARTRIDGES,
               LOOKSCENE_CASSETTES,
               LOOKSCENE_ARCADE,
               LOOKSCENE_HEARTS,
               LOOKSCENE_SOUND,
               LOOKSCENE_POLKA,
               LOOKSCENE_TERRAZZO,
               LOOKSCENE_CAMO,
               LOOKSCENE_CRYSTALS,
               LOOKSCENE_ROCKETS,
               LOOKSCENE_COMETS,
               LOOKSCENE_PAPERCUT,
               LOOKSCENE_ORIGAMI,
               LOOKSCENE_CRT,
               LOOKSCENE_CODE,
               LOOKSCENE_GLASS,
               LOOKSCENE_PUZZLE,
               LOOKSCENE_COUNT } LookScene;

// Drawn from the small icons
static inline int lookscene_hasSheet(int scene)
{
    return scene == LOOKSCENE_APPS || scene == LOOKSCENE_LINES;
}

static inline void lookscene_mix(uint8_t *p, const uint8_t c[3], float k)
{
    for (int i = 0; i < 3; i++)
        p[i] = (uint8_t)(p[i] + (c[i] - p[i]) * k + 0.5f);
}

static inline float lookscene_clamp(float v)
{
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

// A soft disc, or with ring > 0 a circle that thick, over the picture
static inline void lookscene_disc(uint8_t *rgba, float cx, float cy, float radius, float ring, const uint8_t c[3], float k)
{
    for (int y = (int)(cy - radius - 1); y <= cy + radius + 1; y++)
        for (int x = (int)(cx - radius - 1); x <= cx + radius + 1; x++) {
            if (x < 0 || y < 0 || x >= LOOKSCENE_W || y >= LOOKSCENE_H)
                continue;
            const float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
            float on = lookscene_clamp(radius - d + 0.5f);
            if (ring > 0)
                on *= lookscene_clamp(d - radius + ring + 0.5f);
            if (on > 0)
                lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, c, k * on);
        }
}

// A light out of focus: soft at the edge, a little stronger just inside it
static inline void lookscene_light(uint8_t *rgba, float cx, float cy, float radius, const uint8_t c[3], float k)
{
    for (int y = (int)(cy - radius); y <= cy + radius; y++)
        for (int x = (int)(cx - radius); x <= cx + radius; x++) {
            if (x < 0 || y < 0 || x >= LOOKSCENE_W || y >= LOOKSCENE_H)
                continue;
            const float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)), rim = lookscene_clamp((d / radius - 0.6f) / 0.4f);
            lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, c, k * lookscene_clamp((radius - d) / 4) * (0.55f + 0.45f * rim));
        }
}

static inline void lookscene_rect(uint8_t *rgba, int x0, int y0, int w, int h, const uint8_t c[3], float k)
{
    for (int y = y0 < 0 ? 0 : y0; y < y0 + h && y < LOOKSCENE_H; y++)
        for (int x = x0 < 0 ? 0 : x0; x < x0 + w && x < LOOKSCENE_W; x++)
            lookscene_mix(rgba + ((size_t)y * LOOKSCENE_W + x) * 4, c, k);
}

static inline float lookscene_height(float x, float y) // the ground Contours is the map of
{
    return sinf(x * 0.011f + 0.6f) * cosf(y * 0.013f) + 0.6f * sinf(x * 0.019f - y * 0.012f + 2) + 0.35f * cosf(x * 0.006f + y * 0.027f);
}

// The backgrounds from Satin on: dark enough everywhere for white text
static inline void lookscene_draw2(uint8_t *rgba, LookScene scene, const uint8_t acc[3], float strength)
{
    static const uint8_t black[3] = {0, 0, 0}, night[3] = {8, 8, 10};
    uint8_t next[3], light[3];
    float edge[3][LOOKSCENE_W + 1];
    uint32_t seed = 462;
    shade_hue(acc, -38, next);
    for (int k = 0; k < 3; k++)
        light[k] = (uint8_t)(acc[k] + (255 - acc[k]) * 45 / 100);
    if (scene == LOOKSCENE_MOUNTAINS)
        for (int i = 0; i < 3; i++)
            for (int x = 0; x <= LOOKSCENE_W; x++) {
                float at = 0, size = 190 - 40 * i, wide = 150 - 24 * i;
                for (int o = 0; o < 4; o++, size *= 0.46f, wide *= 0.45f) { // peaks, and smaller ones on them
                    const float f = x / wide + 0.37f * i + 0.21f * o, part = f - floorf(f);
                    const float a = shade_noise((int)floorf(f), i * 9 + o), b = shade_noise((int)floorf(f) + 1, i * 9 + o);
                    at += size * (a + (b - a) * part);
                }
                edge[i][x] = 372 + 62 * i - at;
            }
    else if (scene == LOOKSCENE_AURORA)
        for (int i = 0; i < 3; i++)
            for (int x = 0; x <= LOOKSCENE_W; x++)
                edge[i][x] = 190 + 70 * i + 46 * sinf(x * (0.0085f + 0.002f * i) + 2.1f * i) + 16 * sinf(x * 0.027f + i);
    for (int y = 0; y < LOOKSCENE_H; y++) {
        const float down = y / 479.0f;
        uint8_t row[3] = {night[0], night[1], night[2]};
        lookscene_mix(row, acc,
                      scene == LOOKSCENE_SATIN       ? 0.20f
                      : scene == LOOKSCENE_MOUNTAINS ? 0.10f + 0.50f * down
                      : scene == LOOKSCENE_CITY      ? 0.06f + 0.48f * down * down
                      : scene == LOOKSCENE_CARBON    ? 0.05f
                      : scene == LOOKSCENE_CONTOURS  ? 0.12f
                                                     : 0.07f + 0.08f * down);
        for (int x = 0; x < LOOKSCENE_W; x++) {
            uint8_t *p = rgba + ((size_t)y * LOOKSCENE_W + x) * 4;
            p[0] = row[0], p[1] = row[1], p[2] = row[2], p[3] = 255;
            switch (scene) {
            case LOOKSCENE_SATIN: {
                const float k = sinf(x * 0.0075f + y * 0.0045f + 0.9f * sinf(y * 0.0062f + x * 0.002f));
                lookscene_mix(p, k > 0 ? acc : black, (k > 0 ? 0.24f * k * k : 0.30f * k * k) * strength);
                break;
            }
            case LOOKSCENE_HEXAGONS: {
                const float u = x / 46.0f, v = y / 46.0f, high = 1.7320508f;
                const float ax = u - floorf(u) - 0.5f, ay = v - high * floorf(v / high) - high / 2;
                const float bu = u - 0.5f, bv = v - high / 2;
                const float bx = bu - floorf(bu) - 0.5f, by = bv - high * floorf(bv / high) - high / 2;
                const int a = ax * ax + ay * ay < bx * bx + by * by;
                const float hx = fabsf(a ? ax : bx), hy = fabsf(a ? ay : by);
                const float in = 0.5f - fmaxf(hx, hx * 0.5f + hy * 0.8660254f); // 0 on the edge
                const float tone = shade_noise((int)floorf((a ? u : bu)) * 2 + a, (int)floorf((a ? v : bv) / high) * 2 + a);
                lookscene_mix(p, acc, (in * 46 < 1.6f ? 0.02f : 0.05f + 0.20f * tone * tone) * strength);
                break;
            }
            case LOOKSCENE_RAYS: {
                const float dx = x - 319.5f, dy = 520.0f - y, far = sqrtf(dx * dx + dy * dy);
                const float turn = atan2f(dx, dy) * 24 / 6.2831853f, part = fabsf(turn - floorf(turn) - 0.5f) * 2;
                const float soft = far * 0.1309f; // half a ray here, px
                lookscene_mix(p, acc, 0.27f * lookscene_clamp((part - 0.5f) * soft + 0.5f) * lookscene_clamp(1.15f - far / 620) * strength);
                break;
            }
            case LOOKSCENE_MOUNTAINS:
                for (int i = 0; i < 3; i++) {
                    uint8_t rock[3] = {night[0], night[1], night[2]};
                    lookscene_mix(rock, acc, 0.24f - 0.09f * i);
                    lookscene_mix(p, rock, lookscene_clamp(y - edge[i][x]) * strength);
                }
                break;
            case LOOKSCENE_AURORA:
                for (int i = 0; i < 3; i++) {
                    const float up = edge[i][x] - y;
                    const float k = up < 0 ? lookscene_clamp(1 + up / 14) : expf(-up / (70 + 18 * i));
                    lookscene_mix(p, i == 1 ? next : acc, k * (0.24f + 0.08f * sinf(x * 0.09f + 5 * i)) * strength);
                }
                break;
            case LOOKSCENE_CONTOURS: {
                const float at = lookscene_height(x, y) * 5, gx = lookscene_height(x + 1, y) * 5 - at, gy = lookscene_height(x, y + 1) * 5 - at;
                const float off = fabsf(at - floorf(at + 0.5f)) / (sqrtf(gx * gx + gy * gy) + 0.0005f);
                lookscene_mix(p, acc, 0.34f * lookscene_clamp(1.4f - off) * strength);
                break;
            }
            case LOOKSCENE_CHECKS:
                if ((x / 40 + y / 40) % 2)
                    lookscene_mix(p, acc, (0.05f + 0.16f * down) * strength);
                break;
            case LOOKSCENE_CARBON: { // a weave
                const int cx = x / 8, cy = y / 8, across = (cx + cy) % 2;
                const float in = across ? (x % 8) / 7.0f : (y % 8) / 7.0f;
                lookscene_mix(p, acc, (across ? 0.08f : 0.26f) * (0.35f + 0.65f * sinf(in * 3.1416f)) * strength);
                break;
            }
            case LOOKSCENE_PIXELS: {
                const float tone = shade_noise(x / 20, y / 20);
                if (tone < 0.12f + 0.75f * down * down)
                    lookscene_mix(p, acc, (0.06f + 0.24f * shade_noise(y / 20, x / 20 + 50)) * strength);
                break;
            }
            case LOOKSCENE_DIAMONDS: { // quilted: lit from the upper left
                const float u = (x + y) / 48.0f, v = (x - y + 480) / 48.0f;
                const float a = u - floorf(u), b = v - floorf(v), seam = fminf(fminf(a, 1 - a), fminf(b, 1 - b));
                lookscene_mix(p, acc, (0.04f + 0.20f * (1 - a) * seam * 2) * strength);
                if (seam < 0.05f)
                    lookscene_mix(p, black, 0.5f * strength);
                break;
            }
            default:
                break;
            }
        }
    }
    if (scene == LOOKSCENE_BOKEH)
        for (int n = 0; n < 34; n++) { // more of them towards the foot
            const float x = shade_next(&seed, 640), y = 72 + 408 * sqrtf(shade_next(&seed, 1000) / 1000.0f), radius = 20 + shade_next(&seed, 41);
            lookscene_light(rgba, x, y, radius, n % 4 ? acc : next, (0.08f + 0.0018f * shade_next(&seed, 100)) * strength);
        }
    else if (scene == LOOKSCENE_CITY)
        for (int i = 0; i < 2; i++)
            for (int x = -10; x < LOOKSCENE_W;) {
                const int w = 34 + (int)shade_next(&seed, 40), h = (i ? 70 : 130) + (int)shade_next(&seed, i ? 90 : 130), top = 480 - h;
                uint8_t wall[3] = {night[0], night[1], night[2]};
                lookscene_mix(wall, acc, i ? 0.05f : 0.17f);
                lookscene_rect(rgba, x, top, w, h, wall, strength);
                for (int wy = top + 8; i && wy < 474; wy += 13)
                    for (int wx = x + 6; wx + 5 <= x + w - 5; wx += 10)
                        if (shade_next(&seed, 100) < 38)
                            lookscene_rect(rgba, wx, wy, 5, 6, light, 0.34f * strength);
                x += w + (i ? (int)shade_next(&seed, 22) : 0);
            }
    else if (scene == LOOKSCENE_CIRCUIT)
        for (int n = 0; n < 46; n++) {
            int x = 16 * (int)shade_next(&seed, 41), y = 16 * (int)shade_next(&seed, 31), dir = (int)shade_next(&seed, 4);
            const float k = (0.14f + 0.012f * shade_next(&seed, 10)) * strength;
            lookscene_disc(rgba, x, y, 5, 2, acc, k * 1.8f);
            for (int part = 0; part < 4; part++) {
                static const int go[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
                const int steps = 16 * (1 + (int)shade_next(&seed, 5));
                for (int i = part || steps < 6 ? 0 : 6; i < steps; i++)
                    lookscene_rect(rgba, x + go[dir][0] * i - (go[dir][0] == 0), y + go[dir][1] * i - (go[dir][1] == 0),
                                   go[dir][0] ? 1 : 2, go[dir][1] ? 1 : 2, acc, k);
                x += go[dir][0] * steps, y += go[dir][1] * steps;
                dir = (dir + (shade_next(&seed, 2) ? 1 : 3)) % 4;
            }
            lookscene_disc(rgba, x, y, 4, 0, acc, k * 1.8f);
        }
    else if (scene == LOOKSCENE_RAIN)
        for (int n = 0; n < 190; n++) {
            const int x = (int)shade_next(&seed, 760), y = (int)shade_next(&seed, 520) - 40, size = 14 + (int)shade_next(&seed, 44);
            const float k = (0.12f + 0.0035f * shade_next(&seed, 100)) * strength;
            for (int i = 0; i < size; i++) // brighter where it falls to
                lookscene_rect(rgba, x - i / 3, y + i, size > 40 ? 2 : 1, 1, light, k * i / size);
        }
}

#include "./look_scene_more.h"
#include "./look_scene_extra.h"

static inline void lookscene_draw3(uint8_t *rgba, LookScene scene, const uint8_t acc[3], float strength)
{
    uint8_t light[3];
    for (int k = 0; k < 3; k++)
        light[k] = (uint8_t)(acc[k] + (255 - acc[k]) * 45 / 100);
    switch (scene) {
    case LOOKSCENE_DUNES:
        lookscene_dunes(rgba, acc, strength);
        break;
    case LOOKSCENE_SUNSET:
        lookscene_sunset(rgba, acc, strength);
        break;
    case LOOKSCENE_LIGHTNING:
        lookscene_lightning(rgba, acc, light, strength);
        break;
    case LOOKSCENE_TERRAIN:
        lookscene_terrain(rgba, acc, strength);
        break;
    case LOOKSCENE_CONSTELLATIONS:
        lookscene_constellations(rgba, acc, light, strength);
        break;
    case LOOKSCENE_LOWPOLY:
        lookscene_lowpoly(rgba, acc, strength);
        break;
    case LOOKSCENE_EQUALIZER:
        lookscene_equalizer(rgba, acc, strength);
        break;
    case LOOKSCENE_BRICKS:
        lookscene_bricks(rgba, acc, strength);
        break;
    case LOOKSCENE_MAZE:
        lookscene_maze(rgba, acc, strength);
        break;
    case LOOKSCENE_GAMEPADS:
        lookscene_gamepads(rgba, acc, strength);
        break;
    case LOOKSCENE_PINES:
        lookscene_pines(rgba, acc, strength);
        break;
    case LOOKSCENE_SNOW:
        lookscene_snow(rgba, acc, light, strength);
        break;
    case LOOKSCENE_TRIANGLES:
        lookscene_triangles(rgba, acc, strength);
        break;
    case LOOKSCENE_HALFTONE:
        lookscene_halftone(rgba, acc, strength);
        break;
    case LOOKSCENE_ALIENS:
        lookscene_aliens(rgba, acc, strength);
        break;
    case LOOKSCENE_CARTRIDGES:
        lookscene_cartridges(rgba, acc, strength);
        break;
    case LOOKSCENE_CASSETTES:
        lookscene_cassettes(rgba, acc, strength);
        break;
    case LOOKSCENE_ARCADE:
        lookscene_arcade(rgba, acc, strength);
        break;
    case LOOKSCENE_HEARTS:
        lookscene_hearts(rgba, acc, strength);
        break;
    case LOOKSCENE_SOUND:
        lookscene_sound(rgba, acc, strength);
        break;
    case LOOKSCENE_POLKA:
        lookscene_polka(rgba, acc, strength);
        break;
    case LOOKSCENE_TERRAZZO:
        lookscene_terrazzo(rgba, acc, strength);
        break;
    case LOOKSCENE_CAMO:
        lookscene_camo(rgba, acc, strength);
        break;
    case LOOKSCENE_CRYSTALS:
        lookscene_crystals(rgba, acc, strength);
        break;
    case LOOKSCENE_ROCKETS:
        lookscene_rockets(rgba, acc, strength);
        break;
    case LOOKSCENE_COMETS:
        lookscene_comets(rgba, acc, light, strength);
        break;
    case LOOKSCENE_PAPERCUT:
        lookscene_papercut(rgba, acc, strength);
        break;
    case LOOKSCENE_ORIGAMI:
        lookscene_origami(rgba, acc, strength);
        break;
    case LOOKSCENE_CRT:
        lookscene_crt(rgba, acc, strength);
        break;
    case LOOKSCENE_CODE:
        lookscene_code(rgba, acc, light, strength);
        break;
    case LOOKSCENE_GLASS:
        lookscene_glass(rgba, acc, strength);
        break;
    case LOOKSCENE_PUZZLE:
        lookscene_puzzle(rgba, acc, strength);
        break;
    default:
        break;
    }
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
    if (scene >= LOOKSCENE_DUNES) {
        lookscene_draw3(rgba, scene, acc, strength);
        return;
    }
    if (scene >= LOOKSCENE_SATIN) {
        lookscene_draw2(rgba, scene, acc, strength);
        return;
    }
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
