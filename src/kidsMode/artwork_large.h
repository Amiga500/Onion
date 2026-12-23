#ifndef KIDS_ARTWORK_LARGE_H__
#define KIDS_ARTWORK_LARGE_H__
// kidui's large covers (over ARTWORK_MAX_SIDE, artwork_size.h): the image
// library opens a picture whole, 23 MB for a 2000x3000 poster, 46 MB for
// 4000x3000, on a console with 100 MB. Here the PNG is read a row at a
// time and made smaller on the way (the average of n x n pixels), to at
// most ARTWORK_LARGE_OUT a side: 4 MB at most. Any PNG but an interlaced
// one, whose rows come in seven rounds. Needs zlib, not SDL: tested on the
// PC (test/test_kids_large_cover.c).
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "artwork_size.h"

#define ARTWORK_LARGE_SIDE 8192u // a larger one takes too long to read
#define ARTWORK_LARGE_OUT 1024u

typedef struct {
    FILE *fp;
    unsigned width, height;
    unsigned factor, out_w, out_h;
    int depth, type, channels;
    size_t stride; // bytes of a row, without its filter byte
    int bpp;       // bytes from a pixel to the one before it, at least 1
    uint8_t palette[256][4];
    unsigned colours;
    unsigned chunk_left; // of the IDAT being read
} ArtworkLarge;

static inline bool artworkLarge_chunk(ArtworkLarge *a, unsigned *size, char type[5])
{
    unsigned char head[8];
    if (fread(head, 1, 8, a->fp) != 8)
        return false;
    *size = artwork_be32(head);
    memcpy(type, head + 4, 4);
    type[4] = '\0';
    return *size < 0x7ffffff0u; // with the CRC it still fits a long
}

// Reads up to the first IDAT. False when this reader cannot show the file;
// the caller closes fp either way.
static bool artworkLarge_open(ArtworkLarge *a, FILE *fp)
{
    unsigned char head[ARTWORK_HEAD_BYTES + 9];
    memset(a, 0, sizeof(*a));
    a->fp = fp;
    if (fp == NULL || fread(head, 1, sizeof(head), fp) != sizeof(head))
        return false;
    artwork_size_ok(head, sizeof(head), &a->width, &a->height);
    a->depth = head[24];
    a->type = head[25];
    if (a->width == 0 || a->height == 0 || a->width > ARTWORK_LARGE_SIDE ||
        a->height > ARTWORK_LARGE_SIDE || artwork_be32(head + 8) != 13 ||
        head[26] != 0 || head[27] != 0 || head[28] != 0)
        return false;

    bool small = a->depth == 1 || a->depth == 2 || a->depth == 4;
    bool usual = a->depth == 8 || a->depth == 16;
    switch (a->type) {
    case 0:
        a->channels = 1;
        break;
    case 2:
        a->channels = 3;
        small = false;
        break;
    case 3:
        a->channels = 1;
        usual = a->depth == 8;
        break;
    case 4:
        a->channels = 2;
        small = false;
        break;
    case 6:
        a->channels = 4;
        small = false;
        break;
    default:
        return false;
    }
    if (!small && !usual)
        return false;
    unsigned bits = (unsigned)a->channels * (unsigned)a->depth;
    a->stride = ((size_t)a->width * bits + 7) / 8;
    a->bpp = bits < 8 ? 1 : (int)(bits / 8);

    unsigned side = a->width > a->height ? a->width : a->height;
    a->factor = (side + ARTWORK_LARGE_OUT - 1) / ARTWORK_LARGE_OUT;
    a->out_w = (a->width + a->factor - 1) / a->factor;
    a->out_h = (a->height + a->factor - 1) / a->factor;

    unsigned size;
    char type[5];
    while (artworkLarge_chunk(a, &size, type)) {
        if (strcmp(type, "IDAT") == 0) {
            a->chunk_left = size;
            return a->type != 3 || a->colours > 0;
        }
        if (strcmp(type, "IEND") == 0)
            return false;
        long skip = (long)size;
        if (a->type == 3 && strcmp(type, "PLTE") == 0 && size <= 768) {
            unsigned char rgb[768];
            if (fread(rgb, 1, size, fp) != size)
                return false;
            skip = 0;
            a->colours = size / 3;
            for (unsigned i = 0; i < a->colours; i++) {
                memcpy(a->palette[i], rgb + i * 3, 3);
                a->palette[i][3] = 255;
            }
        }
        else if (a->type == 3 && strcmp(type, "tRNS") == 0 && size <= a->colours) {
            for (unsigned i = 0; i < size; i++) {
                int alpha = fgetc(fp);
                if (alpha == EOF)
                    return false;
                a->palette[i][3] = (uint8_t)alpha;
            }
            skip = 0;
        }
        if (fseek(fp, skip + 4, SEEK_CUR) != 0) // and the CRC
            return false;
    }
    return false;
}

// The next compressed bytes, through the IDATs one after the other
static size_t artworkLarge_input(ArtworkLarge *a, unsigned char *buf, size_t max)
{
    while (a->chunk_left == 0) {
        unsigned size;
        char type[5];
        if (fseek(a->fp, 4, SEEK_CUR) != 0 || !artworkLarge_chunk(a, &size, type) ||
            strcmp(type, "IDAT") != 0)
            return 0;
        a->chunk_left = size;
    }
    size_t want = a->chunk_left < max ? a->chunk_left : max;
    size_t got = fread(buf, 1, want, a->fp);
    a->chunk_left -= (unsigned)got;
    return got;
}

static inline bool artworkLarge_unfilter(int filter, uint8_t *row, const uint8_t *up,
                                         size_t n, size_t bpp)
{
    size_t i;
    switch (filter) {
    case 0:
        return true;
    case 1:
        for (i = bpp; i < n; i++)
            row[i] = (uint8_t)(row[i] + row[i - bpp]);
        return true;
    case 2:
        for (i = 0; i < n; i++)
            row[i] = (uint8_t)(row[i] + up[i]);
        return true;
    case 3:
        for (i = 0; i < n; i++)
            row[i] = (uint8_t)(row[i] + (((i >= bpp ? row[i - bpp] : 0) + up[i]) >> 1));
        return true;
    case 4:
        for (i = 0; i < n; i++) {
            int l = i >= bpp ? row[i - bpp] : 0, u = up[i], c = i >= bpp ? up[i - bpp] : 0;
            int pl = abs(u - c), pu = abs(l - c), pc = abs(l + u - 2 * c);
            row[i] = (uint8_t)(row[i] + (pl <= pu && pl <= pc ? l : pu <= pc ? u : c));
        }
        return true;
    default:
        return false;
    }
}

static inline void artworkLarge_pixel(const ArtworkLarge *a, const uint8_t *row,
                                      unsigned x, uint8_t out[4])
{
    if (a->depth < 8) {
        unsigned bit = x * (unsigned)a->depth, max = (1u << a->depth) - 1;
        unsigned v = (row[bit >> 3] >> (8 - a->depth - (bit & 7))) & max;
        if (a->type == 3)
            memcpy(out, a->palette[v], 4);
        else {
            out[0] = out[1] = out[2] = (uint8_t)(v * 255 / max);
            out[3] = 255;
        }
        return;
    }
    // 16 bits: the high byte of each
    int step = a->depth / 8;
    const uint8_t *p = row + (size_t)x * (size_t)a->channels * (size_t)step;
    switch (a->type) {
    case 0:
    case 4:
        out[0] = out[1] = out[2] = p[0];
        out[3] = a->type == 4 ? p[step] : 255;
        break;
    case 3:
        memcpy(out, a->palette[p[0]], 4);
        break;
    default:
        out[0] = p[0];
        out[1] = p[step];
        out[2] = p[2 * step];
        out[3] = a->type == 6 ? p[3 * step] : 255;
        break;
    }
}

// Writes out_w x out_h pixels (bytes R G B A) at `pixels`, `pitch` bytes a
// row. False when the file is damaged or cut short.
static bool artworkLarge_read(ArtworkLarge *a, uint8_t *pixels, size_t pitch)
{
    size_t line = a->stride + 1;
    uint8_t *rows = calloc(2, line);
    uint32_t *sums = calloc(a->out_w, 4 * sizeof(*sums));
    unsigned char *in = malloc(16384);
    z_stream z;
    memset(&z, 0, sizeof(z));
    bool ready = rows != NULL && sums != NULL && in != NULL && inflateInit(&z) == Z_OK;
    bool ok = ready;
    uint8_t *row = rows, *up = rows + (rows != NULL ? line : 0);

    for (unsigned y = 0; ok && y < a->height; y++) {
        z.next_out = row;
        z.avail_out = (uInt)line;
        while (ok && z.avail_out > 0) {
            if (z.avail_in == 0) {
                z.next_in = in;
                z.avail_in = (uInt)artworkLarge_input(a, in, 16384);
                if (z.avail_in == 0) {
                    ok = false;
                    break;
                }
            }
            int rc = inflate(&z, Z_NO_FLUSH);
            if (rc != Z_OK && !(rc == Z_STREAM_END && z.avail_out == 0))
                ok = false;
        }
        if (!ok || !artworkLarge_unfilter(row[0], row + 1, up + 1, a->stride, (size_t)a->bpp)) {
            ok = false;
            break;
        }
        // Colours weigh as much as they are opaque
        unsigned column = 0, in_column = 0;
        for (unsigned x = 0; x < a->width; x++) {
            uint8_t px[4];
            artworkLarge_pixel(a, row + 1, x, px);
            uint32_t *s = sums + column * 4;
            s[0] += (uint32_t)px[0] * px[3];
            s[1] += (uint32_t)px[1] * px[3];
            s[2] += (uint32_t)px[2] * px[3];
            s[3] += px[3];
            if (++in_column == a->factor) {
                in_column = 0;
                column++;
            }
        }
        if ((y + 1) % a->factor == 0 || y + 1 == a->height) {
            unsigned tall = y % a->factor + 1;
            uint8_t *out = pixels + (size_t)(y / a->factor) * pitch;
            for (unsigned x = 0; x < a->out_w; x++, out += 4) {
                uint32_t *s = sums + x * 4;
                unsigned wide = a->width - x * a->factor;
                unsigned n = (wide < a->factor ? wide : a->factor) * tall;
                for (int c = 0; c < 3; c++)
                    out[c] = (uint8_t)(s[3] > 0 ? (s[c] + s[3] / 2) / s[3] : 0);
                out[3] = (uint8_t)((s[3] + n / 2) / n);
            }
            memset(sums, 0, (size_t)a->out_w * 4 * sizeof(*sums));
        }
        uint8_t *swap = row;
        row = up;
        up = swap;
    }
    if (ready)
        inflateEnd(&z);
    free(rows);
    free(sums);
    free(in);
    return ok;
}

#endif // KIDS_ARTWORK_LARGE_H__
