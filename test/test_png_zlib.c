/**
 * @file test_png_zlib.c
 * @brief accentgen's PNG writing through zlib (src/accentgen/png_zlib.h)
 *
 * accentgen took about 9 s on a Mini+ for the 188 pictures of a custom
 * accent, two thirds of it in stb_image_write's own deflate. Its pictures
 * are now compressed by zlib at level 1 with the Sub filter on every row.
 * Written and read back: the same pixels; the zlib stream is zlib's level 1
 * one (78 01; stb's own starts 78 5E) and every row has filter 1.
 *
 * Build and run: make -f Makefile.unit test_png_zlib
 */
#include "onion_test.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "../src/pngresize/stb_image.h"
#include "../src/accentgen/png_zlib.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/pngresize/stb_image_write.h"

#define W 61
#define H 37

static void picture(uint8_t *px)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = px + (y * W + x) * 4;
            p[0] = (uint8_t)(x * 4);
            p[1] = (uint8_t)(y * 7);
            p[2] = (uint8_t)((x * y) ^ 0x5A);
            p[3] = (uint8_t)(x < 5 ? 0 : 255 - y); // see-through edge
        }
}

static uint32_t be32(const uint8_t *b) { return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }

// The IDAT data of a PNG written by stb (one IDAT chunk)
static const uint8_t *idat(const uint8_t *png, int len, uint32_t *size)
{
    for (int i = 8; i + 8 <= len;) {
        uint32_t n = be32(png + i);
        if (memcmp(png + i + 4, "IDAT", 4) == 0) {
            *size = n;
            return png + i + 8;
        }
        i += 12 + (int)n;
    }
    return NULL;
}

TEST(same_pixels_read_back)
{
    static uint8_t px[W * H * 4];
    picture(px);
    png_zlib_setup();
    int len = 0;
    unsigned char *png = stbi_write_png_to_mem(px, W * 4, W, H, 4, &len);
    ASSERT_TRUE(png != NULL);
    int w, h, n;
    uint8_t *back = stbi_load_from_memory(png, len, &w, &h, &n, 4);
    ASSERT_TRUE(back != NULL);
    ASSERT_EQ(w, W);
    ASSERT_EQ(h, H);
    ASSERT_TRUE(memcmp(back, px, sizeof(px)) == 0);
    stbi_image_free(back);
    STBIW_FREE(png);
}

TEST(zlib_level_1_and_sub_filter)
{
    static uint8_t px[W * H * 4];
    picture(px);
    png_zlib_setup();
    int len = 0;
    unsigned char *png = stbi_write_png_to_mem(px, W * 4, W, H, 4, &len);
    ASSERT_TRUE(png != NULL);
    uint32_t size = 0;
    const uint8_t *z = idat(png, len, &size);
    ASSERT_TRUE(z != NULL && size > 2);
    ASSERT_EQ(z[0], 0x78);
    ASSERT_EQ(z[1], 0x01); // zlib, level 1 (stb's own deflate: 0x5E)
    // the rows, inflated: each starts with its filter
    uLongf raw_len = (uLongf)H * (W * 4 + 1);
    uint8_t *raw = malloc(raw_len);
    ASSERT_EQ(uncompress(raw, &raw_len, z, size), Z_OK);
    ASSERT_EQ((int)raw_len, H * (W * 4 + 1));
    int sub = 0;
    for (int y = 0; y < H; y++)
        sub += raw[y * (W * 4 + 1)] == 1;
    ASSERT_EQ(sub, H);
    free(raw);
    STBIW_FREE(png);
}

// A full card (/dev/full: every write says no space left): not written, and
// said so. It said yes, and the cut file took the place of the good one.
TEST(a_full_card_is_an_error)
{
    static uint8_t px[W * H * 4];
    picture(px);
    ASSERT_EQ(stbi_write_png("/dev/full", W, H, 4, px, W * 4), 0);
    char path[] = "/tmp/onion_test_png_XXXXXX";
    int fd = mkstemp(path);
    ASSERT_TRUE(fd >= 0);
    close(fd);
    ASSERT_EQ(stbi_write_png(path, W, H, 4, px, W * 4), 1);
    unlink(path);
}

int main(void)
{
    printf("\n=== png_zlib.h Unit Tests ===\n\n");
    RUN_TEST(same_pixels_read_back);
    RUN_TEST(zlib_level_1_and_sub_filter);
    RUN_TEST(a_full_card_is_an_error);
    TEST_REPORT();
    return test_failures;
}
