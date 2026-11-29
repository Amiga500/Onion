/**
 * @file test_accent_recolour.c
 * @brief A picture's red moved to the accent chosen in Tweaks
 *
 * Runs accent_recolourPixel from theme/accent.h, used by
 * accent_recolourSurface (theme/render/accent_surface.h) for installUI's
 * tips and by the Battery Monitor: with blue chosen, the theme's red
 * becomes blue, and the greys, white and other hues stay as they are.
 *
 * Build and run: make -f Makefile.unit test_accent_recolour
 */
#include "onion_test.h"
#include <stdlib.h>

#define ACCENT_RGB_FILE "/tmp/test_accent_recolour.txt"
#define ACCENT_THEME_FILE "/tmp/test_accent_recolour.theme"
#include "theme/accent.h"

static uint32_t map(uint32_t c)
{
    uint8_t r = c >> 16, g = c >> 8, b = c;
    accent_recolourPixel(&r, &g, &b);
    return (uint32_t)(r << 16 | g << 8 | b);
}

static int near(uint32_t a, uint32_t b)
{
    for (int sh = 0; sh <= 16; sh += 8) {
        int d = (int)((a >> sh) & 0xFF) - (int)((b >> sh) & 0xFF);
        if (d < -2 || d > 2)
            return 0;
    }
    return 1;
}

TEST(the_red_becomes_the_accent)
{
    ASSERT_TRUE(accent_isCustom());
    ASSERT_TRUE(near(map(0x9E2C45), 0x2F5FB3));
    // the light red of the tips' words: blue's light one (palette.txt)
    ASSERT_TRUE(near(map(0xD65670), 0x5E94F2));
}

TEST(greys_white_and_other_hues_stay)
{
    ASSERT_EQ(map(0xFFFFFF), 0xFFFFFF);
    ASSERT_EQ(map(0x2E2E31), 0x2E2E31);
    ASSERT_EQ(map(0xA3A3A8), 0xA3A3A8);
    ASSERT_EQ(map(0x39853C), 0x39853C); // green
    ASSERT_EQ(map(0x2F5FB3), 0x2F5FB3); // blue
}

/* keymon's volume bar reads the colour at each key (accent_rgb_now): a
 * change made in Tweaks shows without a restart; red with no file. */
TEST(the_colour_now_follows_the_file)
{
    ASSERT_EQ(accent_rgb_now(ACCENT_LIGHT), 0x5E94F2u);
    FILE *f = fopen(ACCENT_RGB_FILE, "w");
    fputs("39853C 5FB462 2A652D\n", f);
    fclose(f);
    ASSERT_EQ(accent_rgb_now(ACCENT_LIGHT), 0x5FB462u);
    ASSERT_EQ(accent_rgb_now(ACCENT_MAIN), 0x39853Cu);
    remove(ACCENT_RGB_FILE);
    ASSERT_EQ(accent_rgb_now(ACCENT_LIGHT), 0xD65670u);
    f = fopen(ACCENT_RGB_FILE, "w");
    fputs("2F5FB3 5E94F2 224788\n", f);
    fclose(f);
}

/* keymon's volume bar takes the accent only while Silky RedOnion is
 * active (the flag file); Onion's green with another theme, where
 * accentRGB is red. */
TEST(the_theme_flag_read_now)
{
    remove(ACCENT_THEME_FILE);
    ASSERT_EQ(accent_themeActive_now(), 0);
    FILE *f = fopen(ACCENT_THEME_FILE, "w");
    fclose(f);
    ASSERT_EQ(accent_themeActive_now(), 1);
    remove(ACCENT_THEME_FILE);
    ASSERT_EQ(accent_themeActive_now(), 0);
}

int main(void)
{
    FILE *f = fopen(ACCENT_RGB_FILE, "w");
    fputs("2F5FB3 5E94F2 224788\n", f);
    fclose(f);
    RUN_TEST(the_red_becomes_the_accent);
    RUN_TEST(greys_white_and_other_hues_stay);
    RUN_TEST(the_colour_now_follows_the_file);
    RUN_TEST(the_theme_flag_read_now);
    remove(ACCENT_RGB_FILE);
    TEST_REPORT();
    return test_failures;
}
