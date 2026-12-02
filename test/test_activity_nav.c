/**
 * @file test_activity_nav.c
 * @brief Tests for src/playActivityUI/activity_nav.h (production header)
 *
 * The Activity Tracker had pages only: a cursor chooses the game X removes.
 *
 * Build and run: make -f Makefile.unit test_activity_nav
 */

#include "../src/playActivityUI/activity_nav.h"
#include "onion_test.h"

TEST(up_and_down_one_game_within_the_list)
{
    ASSERT_EQ(activity_move(0, 10, ACTIVITY_DOWN), 1);
    ASSERT_EQ(activity_move(3, 10, ACTIVITY_DOWN), 4); /* onto the next page */
    ASSERT_EQ(activity_page(4), 1);
    ASSERT_EQ(activity_move(9, 10, ACTIVITY_DOWN), 9);
    ASSERT_EQ(activity_move(0, 10, ACTIVITY_UP), 0);
    ASSERT_EQ(activity_move(4, 10, ACTIVITY_UP), 3);
}

TEST(left_and_right_a_page)
{
    ASSERT_EQ(activity_move(1, 10, ACTIVITY_RIGHT), 5);
    ASSERT_EQ(activity_move(5, 10, ACTIVITY_RIGHT), 9); /* last page is short */
    ASSERT_EQ(activity_move(9, 10, ACTIVITY_RIGHT), 9); /* already there */
    ASSERT_EQ(activity_move(6, 10, ACTIVITY_LEFT), 2);
    ASSERT_EQ(activity_move(2, 10, ACTIVITY_LEFT), 0);
    ASSERT_EQ(activity_move(2, 4, ACTIVITY_RIGHT), 2);  /* one page only */
}

TEST(empty_or_shrunk_list)
{
    ASSERT_EQ(activity_move(0, 0, ACTIVITY_DOWN), 0);
    ASSERT_EQ(activity_move(5, 0, ACTIVITY_RIGHT), 0);
    /* the last game removed: the cursor on the new last one */
    ASSERT_EQ(activity_move(7, 7, ACTIVITY_DOWN), 6);
    ASSERT_EQ(activity_move(7, 7, ACTIVITY_UP), 6);
}

int main(void)
{
    printf("\n=== activity_nav.h Unit Tests ===\n\n");
    RUN_TEST(up_and_down_one_game_within_the_list);
    RUN_TEST(left_and_right_a_page);
    RUN_TEST(empty_or_shrunk_list);
    TEST_REPORT();
    return test_failures;
}
