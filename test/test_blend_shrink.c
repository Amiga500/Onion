/**
 * @file test_blend_shrink.c
 * @brief Tests for src/common/utils/blend_shrink.h (production header)
 *
 * The quick loops give the same pixels as the plain ones, for any length and
 * place in memory, and the plain ones what is expected. On a computer they
 * are one and the same: "make unit-test-neon-arm" runs the console's.
 *
 * Build and run: make -f Makefile.unit test_blend_shrink
 */

#include "../src/common/utils/blend_shrink.h"
#include "onion_test.h"

static uint32_t seed = 462;
static uint32_t any(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

TEST(over_an_opaque_picture)
{
    uint32_t d[4] = {0x11204060, 0x11204060, 0x11204060, 0x11204060};
    const uint32_t s[4] = {0x00ffffff, 0xff010203, 0x80ff0000, 0x01000000};
    blend_over(d, s, 4, false);
    ASSERT_EQ(d[0], 0x11204060); // nothing there
    ASSERT_EQ(d[1], 0x11010203);
    ASSERT_EQ(d[2], 0x11902030); // half of each
    ASSERT_EQ(d[3], 0x11204060);
    d[0] = 0x11204060;
    blend_over(d, (const uint32_t[]){0xff010203}, 1, true);
    ASSERT_EQ(d[0], 0x11030201);
}

TEST(any_length_gives_the_same)
{
    static uint32_t s[700], a[700], b[700];
    for (int round = 0; round < 2000; round++) {
        const int n = any() % 600, at = any() % 9, kind = any() % 4;
        const bool swap = any() & 1;
        for (int i = 0; i < 700; i++) {
            s[i] = kind == 0 ? any() | 0xff000000 : kind == 1 ? any() & 0xffffff : i / 11 % 3 == 0 ? any() & 0xffffff : any();
            a[i] = b[i] = any();
        }
        blend_over(a + at, s + at, n, swap);
        blend_over_plain(b + at, s + at, n, swap);
        ASSERT_EQ(memcmp(a, b, sizeof(a)), 0);
    }
}

TEST(smaller_gives_the_same)
{
    static uint32_t px[12 * 700], a[700], b[700];
    for (int round = 0; round < 500; round++) {
        const int n = 1 + any() % 12, count = any() % 640, at = any() % 9;
        uint32_t share[12], left = 256;
        for (int k = 0; k < n; k++) {
            share[k] = k == n - 1 ? left : any() % (left + 1);
            left -= share[k];
        }
        for (int i = 0; i < 12 * 700; i++)
            px[i] = round == 0 ? 0xffffffff : any();
        memset(a, 7, sizeof(a));
        memset(b, 7, sizeof(b));
        shrink_down(a + at, px + at, 700 * 4, share, n, count);
        shrink_down_plain(b + at, px + at, 700 * 4, share, n, count);
        ASSERT_EQ(memcmp(a, b, sizeof(a)), 0);
        uint32_t one;
        shrink_across(&one, px + at, share, n);
        ASSERT_EQ(one, shrink_across_plain(px + at, share, n));
        if (round == 0)
            ASSERT_EQ(one, 0xffffffff); // white stays white
    }
}

int main(void)
{
    printf("\n=== blend_shrink.h Unit Tests ===\n\n");
    RUN_TEST(over_an_opaque_picture);
    RUN_TEST(any_length_gives_the_same);
    RUN_TEST(smaller_gives_the_same);
    TEST_REPORT();
    return test_failures;
}
