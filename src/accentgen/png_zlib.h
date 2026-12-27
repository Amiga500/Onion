#ifndef ACCENTGEN_PNG_ZLIB_H__
#define ACCENTGEN_PNG_ZLIB_H__

// The PNG data compressed by zlib (level 1) instead of stb_image_write's
// own deflate, and no filter on the rows instead of trying the five on
// each: stb's deflate was two thirds of accentgen's time, its filter choice
// another fifth. Rows without a filter also load faster, and Open MainUI
// loads these pictures at every start (robcodedev): 54 backgrounds in 48 ms
// instead of 102 on a PC, the same pixels.
// Include before stb_image_write.h's implementation, then call
// png_zlib_setup() once and write with png_zlib_write().

#include <stdlib.h>
#include <zlib.h>

#define PNG_ZLIB_LEVEL 1
#define PNG_ZLIB_FILTER 0 // None

static unsigned char *png_zlib_compress(unsigned char *data, int len, int *out_len, int quality)
{
    (void)quality;
    uLongf size = compressBound((uLong)len);
    unsigned char *out = (unsigned char *)malloc(size);
    if (out == NULL)
        return NULL;
    if (compress2(out, &size, data, (uLong)len, PNG_ZLIB_LEVEL) != Z_OK) {
        free(out);
        return NULL;
    }
    *out_len = (int)size;
    return out;
}

#define STBIW_ZLIB_COMPRESS png_zlib_compress

#include "../pngresize/stb_image_write.h"

#define png_zlib_setup() (stbi_write_force_png_filter = PNG_ZLIB_FILTER)

// RGBA pixels as a PNG, without the alpha when every pixel is opaque (a
// background). Out of memory for the copy: with it, the same picture.
static int png_zlib_write(const char *path, int w, int h, const unsigned char *px)
{
    const size_t n = (size_t)w * h;
    size_t i = 0;
    while (i < n && px[i * 4 + 3] == 255)
        i++;
    unsigned char *rgb = i == n ? (unsigned char *)malloc(n * 3) : NULL;
    if (rgb == NULL)
        return stbi_write_png(path, w, h, 4, px, w * 4);
    for (i = 0; i < n; i++) {
        rgb[i * 3] = px[i * 4];
        rgb[i * 3 + 1] = px[i * 4 + 1];
        rgb[i * 3 + 2] = px[i * 4 + 2];
    }
    int ok = stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb);
    return ok;
}

#endif // ACCENTGEN_PNG_ZLIB_H__
