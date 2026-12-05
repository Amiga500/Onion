/**
 * @file test_progress_dot.c
 * @brief Tests for src/common/theme/render/progress_dot.h
 *
 * The progress dialog's dots are drawn in the accent colour, or near white
 * when the accent would not stand out on the dialog's dark panel.
 *
 * Build and run: cc -o /tmp/t test_progress_dot.c && /tmp/t
 * (test_scripts.sh: progress_dots_drawn)
 */

#include "../src/common/theme/render/progress_dot.h"
#include "onion_test.h"

TEST(silky_redonion_red_is_kept)
{
    ASSERT_TRUE(progress_dotUsesAccent(196, 59, 89));
}

TEST(a_dark_accent_gives_white_dots)
{
    ASSERT_FALSE(progress_dotUsesAccent(38, 38, 38)); /* 3DS mini */
    ASSERT_FALSE(progress_dotUsesAccent(51, 51, 51)); /* GBMini */
    ASSERT_FALSE(progress_dotUsesAccent(0, 0, 0));
}

int main(void)
{
    RUN_TEST(silky_redonion_red_is_kept);
    RUN_TEST(a_dark_accent_gives_white_dots);
    TEST_REPORT();
    return test_failures;
}
