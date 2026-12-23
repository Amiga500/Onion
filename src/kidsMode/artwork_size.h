#ifndef KIDS_ARTWORK_SIZE_H__
#define KIDS_ARTWORK_SIZE_H__
// kidui's covers: a PNG too large to open whole is read a row at a time
// instead (artwork_large.h). A 4000x3000 PNG of 57 KB took kidui to 81 MB on a
// Mini Plus (100 MB in all, stability review b3); a bigger one would get
// it killed. The card shows a picture some 330 px high: 2048 a side is
// plenty, 16 MB once opened. Only the PNG header is read (width and
// height in the IHDR chunk, the first one). Other files are left to the
// image library (it cannot open JPEG on the Mini). Dependency-free:
// tested on the PC (test/test_kids_cover_size.c).
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define ARTWORK_MAX_SIDE 2048u
#define ARTWORK_HEAD_BYTES 24 // signature 8, IHDR length 4, type 4, w 4, h 4

static inline unsigned artwork_be32(const unsigned char *p)
{
    return ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) |
           ((unsigned)p[2] << 8) | (unsigned)p[3];
}

// True unless `b` (the first `n` bytes of a file) is a PNG whose IHDR
// says a side is over ARTWORK_MAX_SIDE. *w and *h (if given) get the
// size when it was read, else 0.
static inline bool artwork_size_ok(const unsigned char *b, size_t n,
                                   unsigned *w, unsigned *h)
{
    static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    if (w)
        *w = 0;
    if (h)
        *h = 0;
    if (b == NULL || n < ARTWORK_HEAD_BYTES || memcmp(b, sig, 8) != 0 ||
        memcmp(b + 12, "IHDR", 4) != 0)
        return true;
    unsigned width = artwork_be32(b + 16), height = artwork_be32(b + 20);
    if (w)
        *w = width;
    if (h)
        *h = height;
    return width <= ARTWORK_MAX_SIDE && height <= ARTWORK_MAX_SIDE;
}

#endif // KIDS_ARTWORK_SIZE_H__
