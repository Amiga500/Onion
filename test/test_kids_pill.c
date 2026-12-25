/**
 * @file test_kids_pill.c
 * @brief Kids Mode's parent menu: the timer pill in the header is readable
 * with any theme (src/kidsMode/header_pill.h). Its text was the theme's hint
 * colour on a fixed dark fill: a theme with dark text hid it (zazzagone).
 *
 * Build and run: make -f Makefile.unit test_kids_pill
 */

#include <math.h>

#include "../src/kidsMode/header_pill.h"
#include "onion_test.h"

static double channel(int c)
{
    double s = c / 255.0;
    return s <= 0.03928 ? s / 12.92 : pow((s + 0.055) / 1.055, 2.4);
}

static double luminance(int r, int g, int b)
{
    return 0.2126 * channel(r) + 0.7152 * channel(g) + 0.0722 * channel(b);
}

/* WCAG contrast of at least 4.5:1, as for normal text */
TEST(text_readable_on_the_fill)
{
    double text = luminance(KIDS_PILL_TEXT_R, KIDS_PILL_TEXT_G, KIDS_PILL_TEXT_B);
    double fill = luminance(KIDS_PILL_FILL_R, KIDS_PILL_FILL_G, KIDS_PILL_FILL_B);
    double ratio = (text + 0.05) / (fill + 0.05);
    ASSERT_TRUE(ratio >= 4.5);
}

/* Left of the battery, with the gap, whatever its width: NanoSwitch's
 * percentage on the left of the icon made it ~118 px wide at 640x480 */
TEST(right_edge_left_of_the_battery)
{
    int widths[] = {60, 100, 118, 160};
    for (int i = 0; i < 4; i++) {
        int battery_left = 596 - widths[i] / 2;
        ASSERT_EQ(kids_pill_right(596, widths[i], 8, 200, 540), battery_left - 8);
    }
    /* the old fixed edge was under a 118 px battery */
    ASSERT_TRUE(540 > 596 - 118 / 2);
}

/* System 9's battery picture is a 982x900 frame: the fixed edge */
TEST(a_frame_is_not_a_battery)
{
    ASSERT_EQ(kids_pill_right(596, 982, 8, 200, 540), 540);
    ASSERT_EQ(kids_pill_right(596, 200, 8, 200, 540), 596 - 100 - 8); /* RetroRama */
}

/* Silky RedOnion's title and pill at 640x480, and Hippo Stock's */
TEST(long_title_only_where_it_fits)
{
    ASSERT_FALSE(kids_title_under_pill(60, 296, 379, 8));
    ASSERT_FALSE(kids_title_under_pill(60, 296, 364, 8));
    ASSERT_TRUE(kids_title_under_pill(60, 296, 363, 8));
    ASSERT_TRUE(kids_title_under_pill(60, 420, 397, 8));
}

TEST(footer_hints_stay_on_the_screen)
{
    int gap = 30;
    int fit[] = {70, 100, 100, 130};
    ASSERT_EQ(kids_hints_that_fit(fit, 4, 600, 12, &gap), 4);
    ASSERT_EQ(gap, 30); /* room enough: the usual gap */
    int tight[] = {90, 135, 132, 175}; /* 532: 68 left for three gaps */
    ASSERT_EQ(kids_hints_that_fit(tight, 4, 600, 12, &gap), 4);
    ASSERT_EQ(gap, 22);
    gap = 30;
    int wide[] = {120, 160, 160, 190}; /* the last one goes */
    ASSERT_EQ(kids_hints_that_fit(wide, 4, 600, 12, &gap), 3);
    ASSERT_EQ(gap, 30);
    int huge[] = {700};
    ASSERT_EQ(kids_hints_that_fit(huge, 1, 600, 12, &gap), 1);
    ASSERT_EQ(kids_hints_that_fit(huge, 0, 600, 12, &gap), 0);
}

/* The accent of Controls & tips and "Wrong PIN" on the mean of the themes'
 * backgrounds */
TEST(accent_told_from_the_background)
{
    ASSERT_TRUE(kids_colorShows(0x9e, 0x2e, 0x46, 0x1c, 0x1c, 0x1e));  /* Silky RedOnion */
    ASSERT_TRUE(kids_colorShows(0x73, 0x48, 0xc2, 0x24, 0x26, 0x30));  /* Silky */
    ASSERT_TRUE(kids_colorShows(0xc1, 0x22, 0x06, 0x21, 0x21, 0x21));  /* Hippo Stock */
    ASSERT_FALSE(kids_colorShows(0xdb, 0xa2, 0x33, 0xdd, 0xc4, 0x97)); /* RetroRama */
    ASSERT_FALSE(kids_colorShows(0xc4, 0x3b, 0x59, 0x4f, 0x4b, 0x4e)); /* RPO */
    ASSERT_FALSE(kids_colorShows(0x30, 0x68, 0x50, 0x0f, 0x28, 0x2a)); /* Onionboy HD */
    ASSERT_FALSE(kids_colorShows(0x69, 0x56, 0x30, 0x2e, 0x1a, 0x04)); /* TechDweeb */
    ASSERT_TRUE(kids_colorShows(0xc4, 0x3b, 0x59, 0x0f, 0x28, 0x2a));  /* the fallback */
    ASSERT_TRUE(kids_colorShows(0xc4, 0x3b, 0x59, 0x2e, 0x1a, 0x04));
    ASSERT_TRUE(kids_colorShows(0xc4, 0x3b, 0x59, 0xdd, 0xc4, 0x97));
}

int main(void)
{
    RUN_TEST(text_readable_on_the_fill);
    RUN_TEST(right_edge_left_of_the_battery);
    RUN_TEST(a_frame_is_not_a_battery);
    RUN_TEST(long_title_only_where_it_fits);
    RUN_TEST(footer_hints_stay_on_the_screen);
    RUN_TEST(accent_told_from_the_background);
    TEST_REPORT();
    return test_failures;
}
