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

int main(void)
{
    RUN_TEST(text_readable_on_the_fill);
    TEST_REPORT();
    return test_failures;
}
