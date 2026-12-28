/**
 * @file test_back_key.c
 * @brief Tests for src/common/utils/back_key.h (production header) and its use
 *
 * B pressed quickly to go up through many folders stops at the top one: only
 * a B after a pause leaves the app.
 *
 * Build and run: make -f Makefile.unit test_back_key
 */

#include "../src/common/utils/back_key.h"
#include "onion_test.h"
#include <stdio.h>
#include <string.h>

TEST(the_first_one_at_the_top_leaves)
{
    BackKey b = {0};
    ASSERT_TRUE(back_leaves(&b, 100, true));
}

// The taps of a real console: 0.2 to 0.3 s from one to the next
TEST(quick_ones_stop_at_the_top)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 1000, false));
    ASSERT_FALSE(back_leaves(&b, 1300, false));
    ASSERT_FALSE(back_leaves(&b, 1580, true));
    ASSERT_FALSE(back_leaves(&b, 1840, true));
    ASSERT_FALSE(back_leaves(&b, 2339, true)); // each counts from the one before
    ASSERT_TRUE(back_leaves(&b, 2839, true));
}

TEST(after_a_pause_it_leaves)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 1000, false));
    ASSERT_TRUE(back_leaves(&b, 1000 + BACK_KEY_PAUSE, true));
}

TEST(never_from_a_folder)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 1000, false));
    ASSERT_FALSE(back_leaves(&b, 9000, false));
}

TEST(the_milliseconds_start_again_from_zero)
{
    BackKey b = {0};
    ASSERT_FALSE(back_leaves(&b, 0xFFFFFF00u, false));
    ASSERT_FALSE(back_leaves(&b, 0x10, true));
    ASSERT_TRUE(back_leaves(&b, 0x10 + BACK_KEY_PAUSE, true));
}

TEST(file_explorer_uses_it)
{
    static char text[1 << 18];
    FILE *fp = fopen("../src/fileExplorer/main.c", "r");
    ASSERT_NOT_NULL(fp);
    if (!fp)
        return;
    fread(text, 1, sizeof(text) - 1, fp);
    fclose(fp);
    ASSERT_NOT_NULL(strstr(text, "const bool top_dir = !marked() && strcmp(cwd, fe_root) == 0;\n"
                                 "            if (back_leaves(&back, SDL_GetTicks(), top_dir))\n"
                                 "                break;\n"));
}

int main(void)
{
    printf("\n=== back_key.h Unit Tests ===\n\n");
    RUN_TEST(the_first_one_at_the_top_leaves);
    RUN_TEST(quick_ones_stop_at_the_top);
    RUN_TEST(after_a_pause_it_leaves);
    RUN_TEST(never_from_a_folder);
    RUN_TEST(the_milliseconds_start_again_from_zero);
    RUN_TEST(file_explorer_uses_it);
    TEST_REPORT();
    return test_failures;
}
