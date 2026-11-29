/**
 * @file test_progress_log_tidy.c
 * @brief The task's lines on the progress screen, without terminal frills
 *
 * Runs log_tidy from progressUI/log_tidy.h: the scraper's last lines showed
 * "******** Screenscraper scraping finished ********" and
 * "Game Info items     : 0" as written for a terminal.
 *
 * Build and run: make -f Makefile.unit test_progress_log_tidy
 */
#include "onion_test.h"

#include "../src/progressUI/log_tidy.h"

static const char *tidy(const char *in)
{
    static char buf[256];
    snprintf(buf, sizeof(buf), "%s", in);
    log_tidy(buf);
    return buf;
}

TEST(stars_around_a_line_go)
{
    ASSERT_STREQ(tidy("******** Screenscraper scraping finished ********"), "Screenscraper scraping finished");
    ASSERT_STREQ(tidy("--== RESULT ==--"), "RESULT");
    ASSERT_STREQ(tidy("==== Done"), "Done");
}

TEST(spaces_single_and_none_before_a_colon)
{
    ASSERT_STREQ(tidy("Failed or not found : 0"), "Failed or not found: 0");
    ASSERT_STREQ(tidy("Game Info items     : 0"), "Game Info items: 0");
    ASSERT_STREQ(tidy("  Current Region:   us  "), "Current Region: us");
}

TEST(a_single_mark_is_kept)
{
    ASSERT_STREQ(tidy("-5 degrees"), "-5 degrees");
    ASSERT_STREQ(tidy("Mario - World"), "Mario - World");
    ASSERT_STREQ(tidy("Final Fantasy III"), "Final Fantasy III");
    ASSERT_STREQ(tidy("box2dfront,box3d"), "box2dfront,box3d");
}

TEST(only_marks_or_empty)
{
    ASSERT_STREQ(tidy("********"), "");
    ASSERT_STREQ(tidy(""), "");
    ASSERT_STREQ(tidy("   "), "");
    log_tidy(NULL);
}

int main(void)
{
    RUN_TEST(stars_around_a_line_go);
    RUN_TEST(spaces_single_and_none_before_a_colon);
    RUN_TEST(a_single_mark_is_kept);
    RUN_TEST(only_marks_or_empty);
    TEST_REPORT();
    return test_failures;
}
