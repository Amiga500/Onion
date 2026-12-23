/**
 * @file test_kids_large_cover.c
 * @brief Kids Mode's large covers, read a row at a time and made smaller
 * (src/kidsMode/artwork_large.h).
 *
 * Build and run: make -f Makefile.unit test_kids_large_cover
 */

#include "../src/kidsMode/artwork_large.h"
#include "onion_test.h"

typedef struct {
    unsigned char *data;
    size_t size;
} Png;

static void put(Png *p, const void *bytes, size_t n)
{
    p->data = realloc(p->data, p->size + n + 1);
    memcpy(p->data + p->size, bytes, n);
    p->size += n;
}

static void put32(Png *p, unsigned v)
{
    unsigned char b[4] = {(unsigned char)(v >> 24), (unsigned char)(v >> 16),
                          (unsigned char)(v >> 8), (unsigned char)v};
    put(p, b, 4);
}

static void chunk(Png *p, const char *type, const void *bytes, size_t n)
{
    put32(p, (unsigned)n);
    size_t start = p->size;
    put(p, type, 4);
    put(p, bytes, n);
    put32(p, (unsigned)crc32(0, p->data + start, (uInt)(n + 4)));
}

/* The sample in the picture at x, y, channel c: smooth, never flat */
static unsigned sample(unsigned x, unsigned y, int c, int depth)
{
    unsigned v = (x / 8 + y / 8 * 3 + (unsigned)c * 50) & 255;
    return depth >= 8 ? v : v >> (8 - depth);
}

/* A w x h PNG with the five filters in turn, its IDAT in pieces */
static Png make_png(unsigned w, unsigned h, int type, int depth, int interlace)
{
    static const int channels_of[7] = {1, 0, 3, 1, 2, 0, 4};
    int channels = channels_of[type];
    size_t stride = ((size_t)w * channels * depth + 7) / 8;
    size_t bpp = (size_t)(channels * depth) / 8;
    if (bpp == 0)
        bpp = 1;
    unsigned char *raw = calloc(h, stride), *out = malloc((stride + 1) * h);
    for (unsigned y = 0; y < h; y++) {
        unsigned char *r = raw + y * stride;
        for (unsigned x = 0; x < w; x++)
            for (int c = 0; c < channels; c++) {
                unsigned v = sample(x, y, c, depth);
                size_t i = (size_t)x * channels + c;
                if (depth == 16)
                    r[i * 2] = (unsigned char)v, r[i * 2 + 1] = (unsigned char)(x * 7);
                else if (depth == 8)
                    r[i] = (unsigned char)v;
                else
                    r[i * depth / 8] |= (unsigned char)(v << (8 - depth - i * depth % 8));
            }
        unsigned char *o = out + y * (stride + 1);
        int f = (int)(y % 5);
        o[0] = (unsigned char)f;
        for (size_t i = 0; i < stride; i++) {
            int l = i >= bpp ? r[i - bpp] : 0;
            int u = y > 0 ? r[(long)i - (long)stride] : 0;
            int ul = y > 0 && i >= bpp ? r[(long)i - (long)stride - (long)bpp] : 0;
            int pl = abs(u - ul), pu = abs(l - ul), pc = abs(l + u - 2 * ul);
            int paeth = pl <= pu && pl <= pc ? l : pu <= pc ? u : ul;
            int from[5] = {0, l, u, (l + u) / 2, paeth};
            o[i + 1] = (unsigned char)(r[i] - from[f]);
        }
    }
    uLongf packed = compressBound((stride + 1) * h);
    unsigned char *z = malloc(packed);
    compress2(z, &packed, out, (stride + 1) * h, 1);

    Png p = {NULL, 0};
    put(&p, "\x89PNG\r\n\x1a\n", 8);
    unsigned char ihdr[13] = {(unsigned char)(w >> 24), (unsigned char)(w >> 16),
                              (unsigned char)(w >> 8), (unsigned char)w,
                              (unsigned char)(h >> 24), (unsigned char)(h >> 16),
                              (unsigned char)(h >> 8), (unsigned char)h,
                              (unsigned char)depth, (unsigned char)type, 0, 0,
                              (unsigned char)interlace};
    chunk(&p, "IHDR", ihdr, 13);
    chunk(&p, "tEXt", "Title\0Cover", 11);
    if (type == 3) {
        unsigned char pal[768], alpha[2] = {0, 128};
        for (int i = 0; i < 256; i++)
            pal[i * 3] = (unsigned char)i, pal[i * 3 + 1] = (unsigned char)(255 - i), pal[i * 3 + 2] = 9;
        chunk(&p, "PLTE", pal, (size_t)3 << depth);
        chunk(&p, "tRNS", alpha, 2);
    }
    size_t third = packed / 3;
    chunk(&p, "IDAT", z, third);
    chunk(&p, "IDAT", z, 0);
    chunk(&p, "IDAT", z + third, packed - third);
    chunk(&p, "IEND", "", 0);
    free(raw);
    free(out);
    free(z);
    return p;
}

/* The pixels as read, or NULL; the caller frees them */
static uint8_t *read_png(const unsigned char *data, size_t size, ArtworkLarge *a)
{
    FILE *fp = tmpfile();
    fwrite(data, 1, size, fp);
    rewind(fp);
    uint8_t *px = NULL;
    if (artworkLarge_open(a, fp)) {
        px = malloc((size_t)a->out_w * a->out_h * 4);
        if (!artworkLarge_read(a, px, (size_t)a->out_w * 4)) {
            free(px);
            px = NULL;
        }
    }
    fclose(fp);
    return px;
}

/* What the n x n pixels at column, row of the small picture average to */
static void expected(const ArtworkLarge *a, unsigned ox, unsigned oy, int out[4])
{
    double sum[4] = {0}, count = 0;
    for (unsigned y = oy * a->factor; y < (oy + 1) * a->factor && y < a->height; y++)
        for (unsigned x = ox * a->factor; x < (ox + 1) * a->factor && x < a->width; x++) {
            double c[4];
            unsigned v = sample(x, y, 0, a->depth), max = a->depth < 8 ? (1u << a->depth) - 1 : 255;
            c[0] = c[1] = c[2] = v * 255 / max;
            c[3] = 255;
            if (a->type == 2 || a->type == 6)
                for (int i = 0; i < (a->type == 6 ? 4 : 3); i++)
                    c[i] = sample(x, y, i, 8);
            else if (a->type == 4)
                c[3] = sample(x, y, 1, 8);
            else if (a->type == 3)
                c[0] = v, c[1] = 255 - v, c[2] = 9, c[3] = v == 0 ? 0 : v == 1 ? 128 : 255;
            for (int i = 0; i < 3; i++)
                sum[i] += c[i] * c[3];
            sum[3] += c[3];
            count++;
        }
    for (int i = 0; i < 3; i++)
        out[i] = sum[3] > 0 ? (int)(sum[i] / sum[3] + 0.5) : 0;
    out[3] = (int)(sum[3] / count + 0.5);
}

/* 1 when every pixel is the average of those it stands for */
static int shown_right(unsigned w, unsigned h, int type, int depth)
{
    Png p = make_png(w, h, type, depth, 0);
    ArtworkLarge a;
    uint8_t *px = read_png(p.data, p.size, &a);
    int good = px != NULL;
    for (unsigned y = 0; good && y < a.out_h; y++)
        for (unsigned x = 0; good && x < a.out_w; x++) {
            int want[4];
            expected(&a, x, y, want);
            for (int c = 0; c < 4; c++)
                if (abs(want[c] - px[(y * a.out_w + x) * 4 + c]) > 1)
                    good = 0;
        }
    free(px);
    free(p.data);
    return good;
}

/* Veuks' covers: 2000 x 3000, left out since 4.6.0-b9 */
TEST(a_poster_of_2000x3000_is_shown)
{
    Png p = make_png(2000, 3000, 2, 8, 0);
    ArtworkLarge a;
    ASSERT_FALSE(artwork_size_ok(p.data, p.size, NULL, NULL));
    uint8_t *px = read_png(p.data, p.size, &a);
    ASSERT_NOT_NULL(px);
    ASSERT_EQ(a.out_w, 667);
    ASSERT_EQ(a.out_h, 1000);
    free(px);
    free(p.data);
    ASSERT_TRUE(shown_right(2000, 3000, 2, 8));
}

TEST(every_kind_of_png_is_read)
{
    static const int kinds[][2] = {{0, 1}, {0, 2}, {0, 4}, {0, 8}, {0, 16}, {2, 8}, {2, 16}, {3, 1}, {3, 2}, {3, 4}, {3, 8}, {4, 8}, {4, 16}, {6, 8}, {6, 16}};
    for (size_t i = 0; i < sizeof(kinds) / sizeof(*kinds); i++) {
        if (!shown_right(2051, 130, kinds[i][0], kinds[i][1]))
            printf("    type %d, %d bits\n", kinds[i][0], kinds[i][1]);
        ASSERT_TRUE(shown_right(2051, 130, kinds[i][0], kinds[i][1]));
    }
    ASSERT_TRUE(shown_right(97, 2500, 6, 8));
}

/* At most 1024 a side, whatever the cover's size */
TEST(the_picture_in_memory_stays_small)
{
    static const unsigned sizes[][2] = {{2049, 10}, {4000, 3000}, {10, 8192}, {8192, 5}};
    for (size_t i = 0; i < 4; i++) {
        Png p = make_png(sizes[i][0], sizes[i][1], 0, 8, 0);
        ArtworkLarge a;
        uint8_t *px = read_png(p.data, p.size, &a);
        ASSERT_NOT_NULL(px);
        ASSERT_TRUE(a.out_w >= 1 && a.out_w <= ARTWORK_LARGE_OUT);
        ASSERT_TRUE(a.out_h >= 1 && a.out_h <= ARTWORK_LARGE_OUT);
        free(px);
        free(p.data);
    }
}

TEST(what_cannot_be_read_is_left_out)
{
    ArtworkLarge a;
    Png p = make_png(2100, 40, 2, 8, 1); /* interlaced */
    ASSERT_NULL(read_png(p.data, p.size, &a));
    free(p.data);
    p = make_png(8193, 2, 0, 8, 0); /* too large */
    ASSERT_NULL(read_png(p.data, p.size, &a));
    free(p.data);
    p = make_png(2100, 40, 2, 8, 0);
    for (size_t cut = 0; cut + 200 < p.size; cut += 97) /* cut short */
        ASSERT_NULL(read_png(p.data, cut, &a));
    free(p.data);
}

/* Any byte changed: a picture or none, never a crash (under ASan too) */
TEST(damaged_files_do_no_harm)
{
    static const int kinds[][2] = {{2, 8}, {3, 4}, {6, 16}};
    unsigned seed = 7;
    for (size_t k = 0; k < 3; k++) {
        Png p = make_png(2100, 12, kinds[k][0], kinds[k][1], 0);
        for (int i = 0; i < 1500; i++) {
            seed = seed * 1103515245u + 12345u;
            size_t at = 8 + (seed >> 8) % ((i & 1) ? 120 : p.size - 8);
            unsigned char was = p.data[at];
            p.data[at] ^= (unsigned char)(1u << (seed >> 4 & 7));
            ArtworkLarge a;
            free(read_png(p.data, p.size, &a));
            p.data[at] = was;
        }
        free(p.data);
    }
    ASSERT_TRUE(true);
}

int main(void)
{
    RUN_TEST(a_poster_of_2000x3000_is_shown);
    RUN_TEST(every_kind_of_png_is_read);
    RUN_TEST(the_picture_in_memory_stays_small);
    RUN_TEST(what_cannot_be_read_is_left_out);
    RUN_TEST(damaged_files_do_no_harm);
    TEST_REPORT();
    return test_failures;
}
