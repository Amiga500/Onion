/**
 * @file test_selection_fit.c
 * @brief The theme's selected-row picture fitted to the new look's rows
 *
 * Runs selectionFit from theme/render/selection_fit.h, used by
 * ui_selectionPicture: Tweaks and the other RedOnion apps draw the theme's
 * own bg-list-s.png for the selected row, as MainUI does (Rob), in rows of
 * 56 px (50 with the note box).
 *
 * Build and run: make -f Makefile.unit test_selection_fit
 */
#include "onion_test.h"

#include "theme/render/selection_fit.h"

TEST(silky_bar_keeps_its_50_px_in_a_56_px_row)
{
    // Silky RedOnion: 640 x 60, the bar on rows 5-54
    double zy;
    int y = selectionFit(5, 50, 56, &zy);
    ASSERT_TRUE(zy == 1.0);
    ASSERT_EQ(y, 2); // rows 2-57 drawn: the bar 3 px from the top and bottom
}

TEST(silky_bar_fills_a_50_px_row)
{
    double zy;
    ASSERT_EQ(selectionFit(5, 50, 50, &zy), 5);
    ASSERT_TRUE(zy == 1.0);
}

TEST(a_full_picture_taller_than_the_row_is_made_smaller)
{
    // TechDweeb: 640 x 56, shown on all its rows
    double zy;
    ASSERT_EQ(selectionFit(0, 56, 56, &zy), 0);
    ASSERT_TRUE(zy == 1.0);
    ASSERT_EQ(selectionFit(0, 56, 50, &zy), 0);
    ASSERT_TRUE(zy > 0.89 && zy < 0.90);
}

TEST(a_short_picture_sits_in_the_middle)
{
    // 30 shown rows starting at 0, in a 56 px row: 13 px lower
    double zy;
    ASSERT_EQ(selectionFit(0, 30, 56, &zy), -13);
    ASSERT_TRUE(zy == 1.0);
}

TEST(nothing_shown_changes_nothing)
{
    double zy;
    selectionFit(0, 0, 56, &zy);
    ASSERT_TRUE(zy == 1.0);
}

int main(void)
{
    RUN_TEST(silky_bar_keeps_its_50_px_in_a_56_px_row);
    RUN_TEST(silky_bar_fills_a_50_px_row);
    RUN_TEST(a_full_picture_taller_than_the_row_is_made_smaller);
    RUN_TEST(a_short_picture_sits_in_the_middle);
    RUN_TEST(nothing_shown_changes_nothing);
    TEST_REPORT();
    return test_failures;
}
