/**
 * @file test_theme_panel.c
 * @brief Tests for src/common/theme/render/panel_slices.h
 *
 * The box of the dialogs and pop menus made from a theme's one picture: its
 * corners are kept, its middle is repeated, and nothing is left out or
 * drawn outside, for every size.
 */

#include "../src/common/theme/render/panel_slices.h"
#include "onion_test.h"

/* The pieces of a side, one after the other: each inside the picture, the
 * first and the last of a corner's length, together the whole side. */
static bool side_ok(int size, int pic)
{
    int corner = pic / 3, pos = 0, src = -1, len = 0, steps = 0;
    while (pos < size) {
        len = panel_slice(size, pic, pos, &src);
        if (len <= 0 || src < 0 || src + len > pic || steps++ > size)
            return false;
        if (pos == 0 && (src != 0 || len != corner))
            return false;
        if (pos >= corner && pos < size - corner && (src != corner || src + len > pic - corner))
            return false;
        pos += len;
    }
    return pos == size && src == pic - corner && len == corner;
}

TEST(every_size_is_covered_exactly)
{
    int pics[] = {3, 71, 72, 73, 85}; /* 85: 72 on a 752x560 screen */
    for (int p = 0; p < 5; p++)
        for (int size = 2 * (pics[p] / 3); size <= 760; size++)
            ASSERT_TRUE(side_ok(size, pics[p]));
}

TEST(a_box_with_no_room_for_the_corners_is_not_made)
{
    ASSERT_TRUE(panel_pictureUsable(72, 72, 48, 48));
    ASSERT_FALSE(panel_pictureUsable(72, 72, 47, 200));
    ASSERT_FALSE(panel_pictureUsable(72, 72, 200, 47));
}

TEST(a_picture_that_is_not_square_is_not_used)
{
    ASSERT_FALSE(panel_pictureUsable(72, 60, 300, 200));
    ASSERT_FALSE(panel_pictureUsable(2, 2, 300, 200));
    ASSERT_FALSE(panel_pictureUsable(0, 0, 300, 200));
}

int main(void)
{
    RUN_TEST(every_size_is_covered_exactly);
    RUN_TEST(a_box_with_no_room_for_the_corners_is_not_made);
    RUN_TEST(a_picture_that_is_not_square_is_not_used);
    TEST_REPORT();
    return test_failures;
}
