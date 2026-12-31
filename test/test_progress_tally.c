/**
 * @file test_progress_tally.c
 * @brief Tests for src/progressUI/tally.h (production header)
 *
 * progressUI's FOUND / NOT FOUND / ALREADY THERE: one outcome per item,
 * the last one it gave; every ScreenScraper failure counts as not found.
 *
 * Build and run: make -f Makefile.unit test_progress_tally
 */

#include "../src/progressUI/tally.h"
#include "onion_test.h"

static void lines(ProgressTally *t, const char *const *l, int n)
{
    for (int i = 0; i < n; i++) {
        if (strncmp(l[i], "@@item", 6) == 0)
            progress_tallyNextItem(t);
        else
            progress_tallyAdd(t, progress_lineOutcome(l[i]));
    }
}

/* Daytona USA (Saturn, 285 MB): no name match, too big for a checksum.
 * NOT FOUND stayed at 0, "none so far". */
TEST(too_big_for_a_checksum_is_not_found)
{
    ProgressTally t = {0};
    const char *l[] = {"@@item 1 Daytona USA (Europe)",
                       "Rom is too big to make a checksum."};
    lines(&t, l, 2);
    ASSERT_EQ(t.notfound, 1);
    ASSERT_EQ(t.found + t.skipped, 0);
}

TEST(other_failures_are_not_found)
{
    const char *f[] = {"Failed to get game ID", "Request failed",
                       "Download failed.", "Picture could not be converted.",
                       "Game matches but no media found!",
                       "The Screenscraper API is currently down, please try again later.",
                       "ScreenScraper refused the request", "Game not looked up: try again later."};
    for (int i = 0; i < 8; i++)
        ASSERT_TRUE(progress_lineOutcome(f[i]) == PROGRESS_NOTFOUND);
    ASSERT_TRUE(progress_lineOutcome("CRC check... 1A2B3C4D") == PROGRESS_NONE);
    ASSERT_TRUE(progress_lineOutcome("gameID = 1234") == PROGRESS_NONE);
}

/* Name, then checksum: "No match found" twice, then "Failed to get game
 * ID". One game, one NOT FOUND. */
TEST(one_game_counts_once)
{
    ProgressTally t = {0};
    const char *l[] = {"@@item 1 Unknown Hack", "No match found",
                       "CRC check... 0", "No match found", "Failed to get game ID"};
    lines(&t, l, 5);
    ASSERT_EQ(t.notfound, 1);
}

/* Not found by name, found by checksum: found only */
TEST(the_last_outcome_wins)
{
    ProgressTally t = {0};
    const char *l[] = {"@@item 1 Some Game", "No match found", "Scraped!"};
    lines(&t, l, 3);
    ASSERT_EQ(t.found, 1);
    ASSERT_EQ(t.notfound, 0);
}

TEST(each_item_counts)
{
    ProgressTally t = {0};
    const char *l[] = {"@@item 1 A", "Scraped!",
                       "@@item 2 B", "already Scraped !",
                       "@@item 3 C", "No match found",
                       "@@item 4 D", "Rom is too big to make a checksum."};
    lines(&t, l, 8);
    ASSERT_EQ(t.found, 1);
    ASSERT_EQ(t.skipped, 1);
    ASSERT_EQ(t.notfound, 2);
}

/* "already Scraped" holds "Scraped" too: skipped, not found */
TEST(already_scraped_is_skipped)
{
    ASSERT_TRUE(progress_lineOutcome("already Scraped !") == PROGRESS_SKIPPED);
    ASSERT_TRUE(progress_lineOutcome("Scraped!") == PROGRESS_FOUND);
}

/* @@found / @@notfound / @@skipped go through the same tally */
TEST(commands_and_lines_agree)
{
    ProgressTally t = {0};
    progress_tallyNextItem(&t);
    progress_tallyAdd(&t, PROGRESS_FOUND);
    progress_tallyAdd(&t, progress_lineOutcome("Scraped!"));
    ASSERT_EQ(t.found, 1);
    progress_tallyAdd(&t, PROGRESS_NONE);
    ASSERT_EQ(t.found, 1);
}

int main(void)
{
    printf("\n=== progressUI tally.h Unit Tests ===\n\n");
    RUN_TEST(too_big_for_a_checksum_is_not_found);
    RUN_TEST(other_failures_are_not_found);
    RUN_TEST(one_game_counts_once);
    RUN_TEST(the_last_outcome_wins);
    RUN_TEST(each_item_counts);
    RUN_TEST(already_scraped_is_skipped);
    RUN_TEST(commands_and_lines_agree);
    TEST_REPORT();
    return test_failures;
}
