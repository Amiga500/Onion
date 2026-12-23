/**
 * @file test_kids_cover_size.c
 * @brief Kids Mode's covers: a PNG too large to open whole is told
 * (src/kidsMode/artwork_size.h).
 *
 * Build and run: make -f Makefile.unit test_kids_cover_size
 */

#include "../src/kidsMode/artwork_size.h"
#include "onion_test.h"

/* The first 24 bytes of a PNG of w x h */
static void png_head(unsigned char *b, unsigned w, unsigned h)
{
    static const unsigned char start[16] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n',
                                            0, 0, 0, 13, 'I', 'H', 'D', 'R'};
    memcpy(b, start, 16);
    for (int i = 0; i < 4; i++) {
        b[16 + i] = (unsigned char)(w >> (24 - 8 * i));
        b[20 + i] = (unsigned char)(h >> (24 - 8 * i));
    }
}

/* Covers of any usual size are opened */
TEST(usual_covers_are_opened)
{
    unsigned char b[ARTWORK_HEAD_BYTES];
    unsigned w, h;
    png_head(b, 500, 500);
    ASSERT_TRUE(artwork_size_ok(b, sizeof(b), &w, &h));
    ASSERT_EQ(w, 500);
    ASSERT_EQ(h, 500);
    png_head(b, 2048, 2048);
    ASSERT_TRUE(artwork_size_ok(b, sizeof(b), NULL, NULL));
}

/* The one tried on the Mini Plus (81 MB) and larger ones are not opened whole */
TEST(huge_covers_are_left_out)
{
    unsigned char b[ARTWORK_HEAD_BYTES];
    unsigned w, h;
    png_head(b, 4000, 3000);
    ASSERT_FALSE(artwork_size_ok(b, sizeof(b), &w, &h));
    ASSERT_EQ(w, 4000);
    ASSERT_EQ(h, 3000);
    png_head(b, 2049, 100);
    ASSERT_FALSE(artwork_size_ok(b, sizeof(b), NULL, NULL));
    png_head(b, 100, 2049);
    ASSERT_FALSE(artwork_size_ok(b, sizeof(b), NULL, NULL));
    png_head(b, 0xffffffffu, 0xffffffffu);
    ASSERT_FALSE(artwork_size_ok(b, sizeof(b), NULL, NULL));
}

/* Not a PNG, or too short to tell: left to the image library */
TEST(other_files_left_to_the_library)
{
    unsigned char b[ARTWORK_HEAD_BYTES];
    unsigned w = 1, h = 1;
    png_head(b, 4000, 3000);
    ASSERT_TRUE(artwork_size_ok(b, 23, &w, &h));
    ASSERT_EQ(w, 0);
    ASSERT_EQ(h, 0);
    ASSERT_TRUE(artwork_size_ok(NULL, 0, NULL, NULL));
    b[1] = 'X'; /* a JPEG or anything else */
    ASSERT_TRUE(artwork_size_ok(b, sizeof(b), NULL, NULL));
    png_head(b, 4000, 3000);
    memcpy(b + 12, "IDAT", 4); /* damaged: no IHDR first */
    ASSERT_TRUE(artwork_size_ok(b, sizeof(b), NULL, NULL));
}

int main(void)
{
    RUN_TEST(usual_covers_are_opened);
    RUN_TEST(huge_covers_are_left_out);
    RUN_TEST(other_files_left_to_the_library);
    TEST_REPORT();
    return test_failures;
}
