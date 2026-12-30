#ifndef CANVAS_PICTURE_H__
#define CANVAS_PICTURE_H__

// Pictures of any size drawn in a box: File Explorer, Gallery. Include after
// stb_image.h with its implementation.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "theme/render/canvas_ui.h"

// Points. A photo of 12 million takes 55 to 75 MB while it is read (measured),
// a PNG twice as much for each point.
#define PICTURE_MAX (12 * 1024 * 1024)
#define PICTURE_MAX_PNG (6 * 1024 * 1024)
#define PICTURE_TOO_LARGE "This picture is too large"

// How large it is in a box of bw x bh
static inline void picture_size(int w, int h, int bw, int bh, int *tw, int *th)
{
    *tw = bw;
    *th = (int)((int64_t)h * bw / w);
    if (*th > bh) {
        *th = bh;
        *tw = (int)((int64_t)w * bh / h);
    }
    if (*tw < 1)
        *tw = 1;
    if (*th < 1)
        *th = 1;
    if (w * 4 <= bw && h * 4 <= bh) { // a small one: whole steps, sharp
        int k = bw / w < bh / h ? bw / w : bh / h;
        *tw = w * k;
        *th = h * k;
    }
}

// px (w x h, 3 bytes a point) as tw x th in to, each point the average of
// what it covers
static inline void picture_scale(const unsigned char *px, int w, int h, uint32_t *to, int pitch, int tw, int th)
{
    for (int y = 0; y < th; y++) {
        int sy = (int64_t)y * h / th, ey = (int64_t)(y + 1) * h / th;
        ey = ey > sy ? ey : sy + 1;
        for (int x = 0; x < tw; x++) {
            int sx = (int64_t)x * w / tw, ex = (int64_t)(x + 1) * w / tw;
            ex = ex > sx ? ex : sx + 1;
            unsigned r = 0, g = 0, b = 0, n = (ex - sx) * (ey - sy);
            for (int v = sy; v < ey; v++) {
                const unsigned char *p = px + ((size_t)v * w + sx) * 3;
                for (int u = sx; u < ex; u++, p += 3) {
                    r += p[0];
                    g += p[1];
                    b += p[2];
                }
            }
            to[y * pitch + x] = CUI_RGB(r / n, g / n, b / n);
        }
    }
}

// The file's points, 3 bytes each (stbi_image_free), or why there are none.
// back: the colour seen through a transparent one.
static inline unsigned char *picture_read(const char *path, uint32_t back, int *w, int *h, const char **why)
{
    int n;
    *why = "This picture cannot be read";
    if (!stbi_info(path, w, h, &n) || *w < 1 || *h == 0 || *h < -0x7FFFFFFF)
        return NULL;
    if (*h < 0) // a BMP written from the top down
        *h = -*h;
    unsigned char two[2] = {0};
    FILE *f = fopen(path, "rb");
    if (f) {
        if (fread(two, 1, 2, f) != 2)
            two[0] = 0;
        fclose(f);
    }
    if ((int64_t)*w * *h > (two[0] == 0xFF && two[1] == 0xD8 ? PICTURE_MAX : PICTURE_MAX_PNG)) {
        *why = PICTURE_TOO_LARGE;
        return NULL;
    }
    const bool clear = n == 2 || n == 4;
    unsigned char *px = stbi_load(path, w, h, &n, clear ? 4 : 3);
    if (px && clear) {
        const unsigned char *p = px, *end = px + (size_t)*w * *h * 4;
        const unsigned r = back >> 16 & 255, g = back >> 8 & 255, b = back & 255;
        for (unsigned char *to = px; p < end; p += 4, to += 3) {
            const unsigned a = p[3], z = 255 - a;
            to[0] = (p[0] * a + r * z + 127) / 255;
            to[1] = (p[1] * a + g * z + 127) / 255;
            to[2] = (p[2] * a + b * z + 127) / 255;
        }
    }
    return px;
}

#endif // CANVAS_PICTURE_H__
