#ifndef THEME_LOOK_SHADE_H__
#define THEME_LOOK_SHADE_H__

// Shadows, glows, bevels and a second color for the Look editor's pictures
// (look_gen.h, look_scene.h). Colors are R, G, B(, A).

#include <math.h>
#include <stdint.h>

static inline float shade_clamp(float v)
{
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

// c with its hue turned by degrees
static inline void shade_hue(const uint8_t c[3], float degrees, uint8_t out[3])
{
    const float r = c[0], g = c[1], b = c[2];
    const float hi = fmaxf(r, fmaxf(g, b)), lo = fminf(r, fminf(g, b)), d = hi - lo;
    float h = d <= 0 ? 0 : hi == r ? (g - b) / d : hi == g ? 2 + (b - r) / d : 4 + (r - g) / d;
    h += degrees / 60;
    h -= 6 * floorf(h / 6);
    static const float at[3] = {5, 3, 1};
    for (int k = 0; k < 3; k++) {
        float t = at[k] + h;
        t -= 6 * floorf(t / 6);
        out[k] = (uint8_t)(hi - d * shade_clamp(fminf(t, 4 - t)) + 0.5f);
    }
}

// How far the middle of pixel (x, y) is from the edge of a rounded box: below
// 0 inside
static inline float shade_distance(int x, int y, float x0, float y0, float bw, float bh, float r)
{
    const float qx = fabsf(x + 0.5f - x0 - bw / 2) - bw / 2 + r, qy = fabsf(y + 0.5f - y0 - bh / 2) - bh / 2 + r;
    const float ox = fmaxf(qx, 0), oy = fmaxf(qy, 0);
    return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(qx, qy), 0) - r;
}

// A small generator of numbers, always the same: a drawing does not change
static inline uint32_t shade_next(uint32_t *seed, uint32_t n)
{
    *seed = *seed * 1103515245u + 12345u;
    return (*seed >> 8) % n;
}

static inline float shade_noise(int x, int y) // 0..1, by place
{
    uint32_t n = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return ((n ^ (n >> 16)) & 1023) / 1023.0f;
}

#endif // THEME_LOOK_SHADE_H__
