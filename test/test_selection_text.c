/**
 * @file test_selection_text.c
 * @brief Tests for src/common/theme/render/selection_text.h
 *
 * RetroRama's bg-list-s is a marker (5 opaque rows, see-through middle):
 * the selected row shows the list's beige background, but its text was
 * made for the fallback crimson accent, white. With a see-through middle
 * the text takes the list's colour.
 *
 * Build and run: cc -o /tmp/t test_selection_text.c && /tmp/t
 * (test_scripts.sh: selection_text_on_a_see_through_selection)
 */

#include "../src/common/theme/render/selection_text.h"
#include "onion_test.h"

TEST(a_see_through_marker_puts_the_text_on_the_list)
{
    ASSERT_TRUE(selection_textOnList(640, 60, 5, 0)); /* RetroRama */
    ASSERT_TRUE(selection_textOnList(640, 60, 60, 100));
}

TEST(a_filled_selection_keeps_the_accent_text)
{
    ASSERT_FALSE(selection_textOnList(640, 60, 50, 255)); /* Silky RedOnion */
    ASSERT_FALSE(selection_textOnList(640, 60, 60, 128));
}

TEST(no_picture_means_the_drawn_pill)
{
    ASSERT_FALSE(selection_textOnList(1, 1, 1, 0)); /* 1x1 placeholder */
    ASSERT_FALSE(selection_textOnList(640, 60, 0, 0)); /* all see-through */
}

int main(void)
{
    RUN_TEST(a_see_through_marker_puts_the_text_on_the_list);
    RUN_TEST(a_filled_selection_keeps_the_accent_text);
    RUN_TEST(no_picture_means_the_drawn_pill);
    TEST_REPORT();
    return test_failures;
}
