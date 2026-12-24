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
    // Silky RedOnion before 4.6.0 beta 6: 640 x 60, the bar on rows 5-54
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

TEST(silky_full_bar_fits_every_row)
{
    // Silky RedOnion since 4.6.0 beta 6: the bar on all 60 rows, 90 for
    // the large rows
    double zy;
    ASSERT_EQ(selectionFit(0, 60, 56, &zy), 0); // 56 px, from the row's top
    ASSERT_TRUE(zy > 0.933 && zy < 0.934);
    ASSERT_EQ(selectionFit(0, 60, 50, &zy), 0); // the note box's rows
    ASSERT_TRUE(zy > 0.833 && zy < 0.834);
    ASSERT_EQ(selectionFit(0, 90, 90, &zy), 0); // large rows: as it is
    ASSERT_TRUE(zy == 1.0);
    ASSERT_EQ(selectionFit(0, 60, 65, &zy), -2); // Mini v4: centred, kept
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

TEST(the_bar_is_no_taller_than_its_row)
{
    // The GameSwitcher's menu: 5 rows in the room of 4 are 48 px each, and
    // the 56 px bar of the first went over the panel's top and its corner
    ASSERT_EQ(selectionBarHeight(56, 48), 48);
    ASSERT_EQ(selectionBarHeight(56, 60), 56); // 4 rows: as it was
    ASSERT_EQ(selectionBarHeight(56, 56), 56);
}

TEST(silky_shadow_does_not_count)
{
    // Silky RedOnion's bg-list-s.png: each row's highest alpha
    unsigned char a[60];
    for (int y = 0; y < 60; y++)
        a[y] = 255;
    const unsigned char edge[6] = {0, 0, 1, 3, 17, 238};
    for (int i = 0; i < 6; i++) {
        a[i] = edge[i];
        a[59 - i] = edge[i];
    }
    int first, count;
    selectionRows(a, 60, &first, &count);
    ASSERT_EQ(first, 5);
    ASSERT_EQ(count, 50);
    // so in a 50 px row it keeps its size
    double zy;
    ASSERT_EQ(selectionFit(first, count, 50, &zy), 5);
    ASSERT_TRUE(zy == 1.0);
}

TEST(a_line_stays_where_it_is_in_the_picture)
{
    // The Look editor's Underline: a glow under half opaque, then a line on
    // the last 3 rows. It was centred, through the text of the row
    unsigned char a[60];
    for (int y = 0; y < 60; y++)
        a[y] = y < 57 ? 77 : 255;
    int first, count;
    selectionRows(a, 60, &first, &count);
    ASSERT_EQ(first, 0);
    ASSERT_EQ(count, 60);
    const int heights[] = {48, 50, 56, 60};
    for (int i = 0; i < 4; i++) {
        double zy;
        const int crop_y = selectionFit(first, count, heights[i], &zy);
        ASSERT_EQ((int)(60 * zy + 0.5) - crop_y, heights[i]); // its end: the row's
    }
    // half the picture is a bar still, and centred
    for (int y = 0; y < 60; y++)
        a[y] = y < 30 ? 255 : 0;
    selectionRows(a, 60, &first, &count);
    ASSERT_EQ(first, 0);
    ASSERT_EQ(count, 30);
}

TEST(a_thin_marker_keeps_its_place)
{
    // RetroRama: 5 opaque rows, 31-35, on a see-through 640 x 60 picture
    unsigned char a[60] = {0};
    for (int y = 31; y < 36; y++)
        a[y] = 255;
    int first, count;
    selectionRows(a, 60, &first, &count);
    ASSERT_EQ(first, 0);
    ASSERT_EQ(count, 60);
}

TEST(a_picture_too_faint_to_see_shows_nothing)
{
    unsigned char a[4] = {0, 10, 31, 0};
    int first, count;
    selectionRows(a, 4, &first, &count);
    ASSERT_EQ(count, 0);
}

TEST(a_see_through_row_is_measured_as_a_solid_one)
{
    // The Look editor's row at 75%, 50% and 25%: at 50% and 25% no row was
    // half opaque, and Tweaks and the GameSwitcher drew a solid pill
    const int highest[] = {255, 191, 127, 63};
    for (int i = 0; i < 4; i++) {
        // a bar on rows 5-54 with a faint shadow around it
        unsigned char a[60];
        for (int y = 0; y < 60; y++)
            a[y] = (y < 5 || y > 54 ? 17 : 255) * highest[i] / 255;
        int first, count;
        selectionRows(a, 60, &first, &count);
        ASSERT_EQ(first, 5);
        ASSERT_EQ(count, 50);
        // Underline: a glow, then the line on the last 3 rows
        for (int y = 0; y < 60; y++)
            a[y] = (y < 57 ? 77 : 255) * highest[i] / 255;
        selectionRows(a, 60, &first, &count);
        ASSERT_EQ(first, 0);
        ASSERT_EQ(count, 60);
    }
}

int main(void)
{
    RUN_TEST(the_bar_is_no_taller_than_its_row);
    RUN_TEST(silky_shadow_does_not_count);
    RUN_TEST(a_see_through_row_is_measured_as_a_solid_one);
    RUN_TEST(a_line_stays_where_it_is_in_the_picture);
    RUN_TEST(a_thin_marker_keeps_its_place);
    RUN_TEST(a_picture_too_faint_to_see_shows_nothing);
    RUN_TEST(silky_bar_keeps_its_50_px_in_a_56_px_row);
    RUN_TEST(silky_bar_fills_a_50_px_row);
    RUN_TEST(silky_full_bar_fits_every_row);
    RUN_TEST(a_full_picture_taller_than_the_row_is_made_smaller);
    RUN_TEST(a_short_picture_sits_in_the_middle);
    RUN_TEST(nothing_shown_changes_nothing);
    TEST_REPORT();
    return test_failures;
}
