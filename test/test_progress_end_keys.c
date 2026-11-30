/**
 * @file test_progress_end_keys.c
 * @brief progressUI's last screen: what A and B do (src/progressUI/end_keys.h)
 *
 * The scraper runs its sources one after the other (ScreenScraper,
 * LaunchBox, RetroArch), each on its own progress screen. Its last screen
 * said "A CLOSE" and A (B too) went on to the next source: the scraping
 * seemed to start over (AyeChihuahua, 4.5.1 beta 9). With a next source
 * (-n), A goes on and B stops (exit 3); without one, A and B close (0).
 *
 * Build and run: make -f Makefile.unit test_progress_end_keys
 */

#include "onion_test.h"
#include "../src/progressUI/end_keys.h"

TEST(next_source_a_goes_on_b_stops)
{
    ASSERT_EQ(progress_endCode(PROGRESS_KEY_A, true), PROGRESS_END_CLOSE);
    ASSERT_EQ(progress_endCode(PROGRESS_KEY_BACK, true), PROGRESS_END_STOP);
    ASSERT_EQ(PROGRESS_END_STOP, 3);
}

TEST(last_source_a_and_b_close)
{
    ASSERT_EQ(progress_endCode(PROGRESS_KEY_A, false), PROGRESS_END_CLOSE);
    ASSERT_EQ(progress_endCode(PROGRESS_KEY_BACK, false), PROGRESS_END_CLOSE);
    ASSERT_EQ(PROGRESS_END_CLOSE, 0);
}

TEST(other_keys_do_nothing)
{
    ASSERT_EQ(progress_endCode(PROGRESS_KEY_OTHER, true), PROGRESS_END_NONE);
    ASSERT_EQ(progress_endCode(PROGRESS_KEY_OTHER, false), PROGRESS_END_NONE);
}

int main(void)
{
    printf("\n=== progressUI last screen keys (progressUI/end_keys.h) ===\n\n");
    RUN_TEST(next_source_a_goes_on_b_stops);
    RUN_TEST(last_source_a_and_b_close);
    RUN_TEST(other_keys_do_nothing);
    TEST_REPORT();
    return test_failures;
}
