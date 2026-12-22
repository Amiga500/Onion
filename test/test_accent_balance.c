/**
 * @file test_accent_balance.c
 * @brief The custom accent made readable (Tweaks' Balance)
 *
 * Runs theme/accent_balance.h: the 15 colours of the palette are readable
 * and kept as they are; a colour too light for white text (POGMAN's
 * #FCB161) or too dark for its light shade is moved, with its hue, to the
 * closest readable one; every hue has one.
 *
 * Build and run: make -f Makefile.unit test_accent_balance
 */
#include "onion_test.h"
#include <stdlib.h>

#include "theme/accent_balance.h"

static double hue(uint32_t c)
{
    double hsv[3];
    agen_target(c, hsv);
    return hsv[0];
}

// hues as Python's colorsys gives them, from 8-bit channels: within a step
static int same_hue(uint32_t a, uint32_t b)
{
    double d = fabs(hue(a) - hue(b));
    if (d > 0.5)
        d = 1 - d;
    return d < 0.01;
}

TEST(the_palette_is_readable_and_kept)
{
    const uint32_t palette[15] = {0x9E2C45, 0x1F6AD6, 0x6A3FA0, 0x1A7A60, 0xA83A78, 0xB5541C, 0x39853C, 0x917016,
                                  0x5E6470, 0xC8463F, 0x8C5B38, 0x5E6A12, 0x168191, 0x3C509E, 0xBF2699};
    for (int i = 0; i < 15; i++) {
        ASSERT_TRUE(agen_readable(palette[i]));
        ASSERT_EQ(agen_balance(palette[i], NULL), palette[i]);
    }
}

TEST(a_light_colour_is_darkened_with_its_hue)
{
    double w, l;
    agen_readability(0xFCB161, &w, &l);
    ASSERT_TRUE(w < 2.0); // 1.8:1
    int found = 0;
    uint32_t b = agen_balance(0xFCB161, &found);
    ASSERT_TRUE(found);
    ASSERT_TRUE(agen_readable(b));
    ASSERT_TRUE(same_hue(b, 0xFCB161));
    ASSERT_TRUE(agen_luminance(b) < agen_luminance(0xFCB161));
    printf("    FCB161 -> %06X\n", b);
}

TEST(a_dark_colour_is_brightened_for_its_light_shade)
{
    double w, l;
    agen_readability(0x10183A, &w, &l);
    ASSERT_TRUE(w >= AGEN_MIN_TEXT);
    ASSERT_TRUE(l < AGEN_MIN_LIGHT);
    uint32_t b = agen_balance(0x10183A, NULL);
    ASSERT_TRUE(agen_readable(b));
    ASSERT_TRUE(same_hue(b, 0x10183A));
    ASSERT_TRUE(agen_luminance(b) > agen_luminance(0x10183A));
}

TEST(every_hue_has_a_readable_colour)
{
    // the corners of each hue: bright and pale, bright and full, dark
    const double sv[][2] = {{1, 1}, {0.3, 1}, {1, 0.15}, {0.05, 0.05}, {0, 1}};
    for (int h = 0; h < 360; h += 5)
        for (size_t k = 0; k < sizeof(sv) / sizeof(sv[0]); k++) {
            uint32_t c = agen_fromHsv(h / 360.0, sv[k][0], sv[k][1]);
            int found = 0;
            uint32_t b = agen_balance(c, &found);
            if (!found || !agen_readable(b))
                fprintf(stderr, "    %06X -> %06X not readable\n", c, b);
            ASSERT_TRUE(found);
            ASSERT_TRUE(agen_readable(b));
        }
}

TEST(contrast_as_wcag)
{
    ASSERT_TRUE(fabs(agen_contrast(0xFFFFFF, 0x000000) - 21.0) < 1e-9);
    ASSERT_TRUE(fabs(agen_contrast(0xFFFFFF, 0xFFFFFF) - 1.0) < 1e-9);
    // white on #FCB161: 1.81 (measured with Python for the site)
    ASSERT_TRUE(fabs(agen_contrast(0xFFFFFF, 0xFCB161) - 1.81) < 0.01);
}

// The search as it was, every colour tried: the readable colour closest to accent with its hue: accent itself when
// it is readable. 0 in *found (when given) if no colour of that hue is.
static uint32_t exact_balance(uint32_t accent, int *found)
{
    accent &= 0xFFFFFF;
    if (found)
        *found = 1;
    if (agen_readable(accent))
        return accent;
    double hsv[3], want[3];
    agen_target(accent, hsv);
    agen_oklab(accent, want);
    uint32_t best = accent;
    double best_d = -1;
    for (int si = 0; si <= 255; si++)
        for (int vi = 0; vi <= 255; vi++) {
            uint32_t c = agen_fromHsv(hsv[0], si / 255.0, vi / 255.0);
            double lab[3];
            agen_oklab(c, lab);
            double d = (lab[0] - want[0]) * (lab[0] - want[0]) + (lab[1] - want[1]) * (lab[1] - want[1]) +
                       (lab[2] - want[2]) * (lab[2] - want[2]);
            if ((best_d < 0 || d < best_d) && agen_readable(c)) {
                best = c;
                best_d = d;
            }
        }
    if (best_d < 0 && found)
        *found = 0;
    return best;
}

TEST(the_quick_search_as_the_whole_one)
{
    int tried = 0, other = 0;
    double worst = 0;
    unsigned int x = 1;
    for (int i = 0; i < 700; i++) {
        x = x * 1103515245u + 12345u;
        uint32_t c = (x >> 8) & 0xFFFFFF;
        if (agen_readable(c))
            continue;
        double want[3];
        agen_oklab(c, want);
        uint32_t a = exact_balance(c, NULL), b = agen_balance(c, NULL);
        ASSERT_TRUE(agen_readable(b));
        double more = sqrt(agen_labDistance(b, want)) - sqrt(agen_labDistance(a, want));
        if (more > worst)
            worst = more;
        tried++;
        other += a != b;
    }
    printf("    %d colours, %d not the very closest, at most %.4f farther\n", tried, other, worst);
    ASSERT_TRUE(tried > 400);
    ASSERT_TRUE(other * 50 < tried);
    ASSERT_TRUE(worst < 0.005); // 0.02 is about the least seen
}

int main(void)
{
    RUN_TEST(contrast_as_wcag);
    RUN_TEST(the_palette_is_readable_and_kept);
    RUN_TEST(a_light_colour_is_darkened_with_its_hue);
    RUN_TEST(a_dark_colour_is_brightened_for_its_light_shade);
    RUN_TEST(every_hue_has_a_readable_colour);
    RUN_TEST(the_quick_search_as_the_whole_one);
    TEST_REPORT();
    return test_failures;
}
