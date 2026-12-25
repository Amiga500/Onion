/**
 * @file test_title_edge.c
 * @brief Tests for src/common/theme/render/title_edge.h
 *
 * The header's title ends at 540 px, or before a battery wider than the
 * room left of it; a battery frame (System 9) does not move it.
 *
 * Build and run: cc -o /tmp/t test_title_edge.c && /tmp/t
 * (test_scripts.sh: header_title_before_the_battery)
 */

#include "../src/common/theme/render/title_edge.h"
#include "onion_test.h"

TEST(a_small_battery_keeps_540)
{
    /* Silky RedOnion's battery, about 70 px wide, centred at 596 */
    ASSERT_EQ(540, header_titleRight(596, 70, 8, 200, 540));
}

TEST(a_wide_battery_moves_the_edge_left)
{
    /* a percentage beside the icon: 140 px, its left edge at 526 */
    ASSERT_EQ(518, header_titleRight(596, 140, 8, 200, 540));
}

TEST(a_frame_is_not_a_battery)
{
    /* System 9: a 982 px picture over the whole screen */
    ASSERT_EQ(540, header_titleRight(596, 982, 8, 200, 540));
}

TEST(something_drawn_before_the_battery)
{
    /* Kids Mode's time left, from 387 on */
    ASSERT_EQ(379, header_titleRightLimit(540, 379));
    ASSERT_EQ(518, header_titleRightLimit(518, 530));
    ASSERT_EQ(540, header_titleRightLimit(540, 0));
}

TEST(only_another_themes_bar_has_art)
{
    ASSERT_FALSE(header_barIsArt(0, 40, 1720, 0, 560));
    ASSERT_TRUE(header_barIsArt(0, 157, 1720, 0, 560)); /* 9.1 in 100 */
    ASSERT_TRUE(header_barIsArt(0, 40, 1720, 40, 560)); /* a small logo */
    ASSERT_FALSE(header_barIsArt(0, 0, 0, 0, 0));
    /* Silky RedOnion with the Contours background: as sharp, not art */
    ASSERT_FALSE(header_barIsArt(1, 157, 1720, 40, 560));
}

int main(void)
{
    RUN_TEST(a_small_battery_keeps_540);
    RUN_TEST(a_wide_battery_moves_the_edge_left);
    RUN_TEST(a_frame_is_not_a_battery);
    RUN_TEST(something_drawn_before_the_battery);
    RUN_TEST(only_another_themes_bar_has_art);
    TEST_REPORT();
    return test_failures;
}
