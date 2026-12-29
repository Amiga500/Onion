#ifndef THEME_STORE_SCALED_H__
#define THEME_STORE_SCALED_H__

#include <stdint.h>
#include <stdlib.h>

// Smaller: averages the pixels each new one covers. Larger: blends the four
// around it, or a 480x360 preview shows steps on the whole screen.
static uint32_t *scaled(const uint8_t *from, int fw, int fh, int w, int h)
{
    uint32_t *to = malloc((size_t)w * h * 4);
    if (to && w > fw && h > fh) {
        const int sx = (fw - 1) * 256 / (w - 1), sy = (fh - 1) * 256 / (h - 1);
        for (int y = 0; y < h; y++) {
            const int y0 = y * sy >> 8, fy = y * sy & 255;
            const uint8_t *row = from + (size_t)y0 * fw * 3, *below = y0 + 1 < fh ? row + fw * 3 : row;
            for (int x = 0; x < w; x++) {
                const int x0 = x * sx >> 8, fx = x * sx & 255, x1 = x0 + 1 < fw ? 3 : 0;
                const uint8_t *a = row + x0 * 3, *b = below + x0 * 3;
                uint32_t c = 0;
                for (int i = 0; i < 3; i++)
                    c = c << 8 | ((a[i] * (256 - fx) + a[i + x1] * fx) * (256 - fy) + (b[i] * (256 - fx) + b[i + x1] * fx) * fy) >> 16;
                to[y * w + x] = c;
            }
        }
        return to;
    }
    for (int y = 0; to && y < h; y++)
        for (int x = 0; x < w; x++) {
            const int x0 = x * fw / w, y0 = y * fh / h;
            int x1 = (x + 1) * fw / w, y1 = (y + 1) * fh / h;
            unsigned r = 0, g = 0, b = 0;
            x1 += x1 == x0, y1 += y1 == y0;
            const unsigned n = (x1 - x0) * (y1 - y0);
            for (int yy = y0; yy < y1; yy++)
                for (const uint8_t *p = from + ((size_t)yy * fw + x0) * 3, *end = p + (x1 - x0) * 3; p < end; p += 3)
                    r += p[0], g += p[1], b += p[2];
            to[y * w + x] = r / n << 16 | g / n << 8 | b / n;
        }
    return to;
}

#endif // THEME_STORE_SCALED_H__
