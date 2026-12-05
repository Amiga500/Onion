/**
 * @file test_pop_menu_size.c
 * @brief Tests for src/common/theme/render/pop_menu_size.h
 *
 * M, RetroRama and GBMini ship full screen bg-pop-menu pictures: the pop
 * menu's panel covered the screen. Such a picture is not used for the size.
 *
 * Build and run: cc -o /tmp/t test_pop_menu_size.c && /tmp/t
 * (test_scripts.sh: pop_menu_on_its_dark_panel)
 */

#include "../src/common/theme/render/pop_menu_size.h"
#include "onion_test.h"

TEST(full_screen_pictures_are_not_used)
{
    ASSERT_FALSE(popmenu_pictureSizeUsable(640, 480, 4, 1.0)); /* M */
    ASSERT_FALSE(popmenu_pictureSizeUsable(640, 420, 3, 1.0)); /* RetroRama */
    ASSERT_FALSE(popmenu_pictureSizeUsable(640, 180, 2, 1.0)); /* PAC-MIYOO */
}

TEST(a_menu_sized_picture_is_used)
{
    ASSERT_TRUE(popmenu_pictureSizeUsable(320, 240, 4, 1.0));
    ASSERT_TRUE(popmenu_pictureSizeUsable(320, 60, 1, 1.0));
    ASSERT_TRUE(popmenu_pictureSizeUsable(376, 282, 4, 1.175)); /* Mini v4 */
}

int main(void)
{
    RUN_TEST(full_screen_pictures_are_not_used);
    RUN_TEST(a_menu_sized_picture_is_used);
    TEST_REPORT();
    return test_failures;
}
