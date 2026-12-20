#ifndef ACCENTGEN_PNG_ZLIB_H__
#define ACCENTGEN_PNG_ZLIB_H__

// The PNG data compressed by zlib (level 1) instead of stb_image_write's
// own deflate, and one filter (Sub) for every row instead of trying the
// five on each: 188 pictures in 0.23 s instead of 1.0 s on a PC, files
// smaller (1.20 MB against 1.42), the same pixels. stb's deflate was two
// thirds of accentgen's time, its filter choice another fifth.
// Include before stb_image_write.h's implementation, then call
// png_zlib_setup() once.

#include <stdlib.h>
#include <zlib.h>

#define PNG_ZLIB_LEVEL 1
#define PNG_ZLIB_FILTER 1 // Sub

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

#define png_zlib_setup() (stbi_write_force_png_filter = PNG_ZLIB_FILTER)

#endif // ACCENTGEN_PNG_ZLIB_H__
