/**
 * @file test_osd_follow.c
 * @brief Tests for src/tweaks/osd_follow.h (production header)
 *
 * A volume key during Tweaks' bar preview: keymon's panel saved what was
 * behind it with Tweaks' preview in it, and put that back when it went
 * (Amiga500: "the OSD stays on screen", at the old level). Tweaks follows
 * keymon's values: it stops its preview at once, and redraws its screen
 * once keymon's bar is gone.
 *
 * Build and run: make -f Makefile.unit test_osd_follow
 */

#include "../src/tweaks/osd_follow.h"
#include "onion_test.h"

TEST(nothing_on_the_first_look_or_without_a_change)
{
    OsdFollow f = {0};
    ASSERT_EQ(osdFollow_update(&f, 10, 7, 1000), OSD_FOLLOW_NONE);
    ASSERT_EQ(osdFollow_update(&f, 10, 7, 1100), OSD_FOLLOW_NONE);
    ASSERT_EQ(osdFollow_update(&f, 10, 7, 9000), OSD_FOLLOW_NONE);
}

TEST(a_change_stops_the_preview_then_a_redraw_after_the_bar)
{
    OsdFollow f = {0};
    osdFollow_update(&f, 10, 7, 1000);
    ASSERT_EQ(osdFollow_update(&f, 11, 7, 2000), OSD_FOLLOW_CHANGED);
    ASSERT_EQ(osdFollow_update(&f, 11, 7, 2000 + OSD_FOLLOW_REDRAW_MS - 1), OSD_FOLLOW_NONE);
    ASSERT_EQ(osdFollow_update(&f, 11, 7, 2000 + OSD_FOLLOW_REDRAW_MS), OSD_FOLLOW_REDRAW);
    ASSERT_EQ(osdFollow_update(&f, 11, 7, 2000 + OSD_FOLLOW_REDRAW_MS + 50), OSD_FOLLOW_NONE);
}

TEST(each_change_counts_from_the_last_one)
{
    OsdFollow f = {0};
    osdFollow_update(&f, 10, 7, 1000);
    ASSERT_EQ(osdFollow_update(&f, 11, 7, 2000), OSD_FOLLOW_CHANGED);
    ASSERT_EQ(osdFollow_update(&f, 12, 7, 3000), OSD_FOLLOW_CHANGED);
    ASSERT_EQ(osdFollow_update(&f, 12, 7, 2000 + OSD_FOLLOW_REDRAW_MS), OSD_FOLLOW_NONE);
    ASSERT_EQ(osdFollow_update(&f, 12, 7, 3000 + OSD_FOLLOW_REDRAW_MS), OSD_FOLLOW_REDRAW);
}

TEST(the_brightness_too)
{
    OsdFollow f = {0};
    osdFollow_update(&f, 10, 7, 1000);
    ASSERT_EQ(osdFollow_update(&f, 10, 6, 1500), OSD_FOLLOW_CHANGED);
    ASSERT_EQ(osdFollow_update(&f, 10, 6, 1500 + OSD_FOLLOW_REDRAW_MS), OSD_FOLLOW_REDRAW);
}

TEST(tick_wraparound)
{
    OsdFollow f = {0};
    osdFollow_update(&f, 10, 7, 0xFFFFFF00u);
    ASSERT_EQ(osdFollow_update(&f, 9, 7, 0xFFFFFFF0u), OSD_FOLLOW_CHANGED);
    ASSERT_EQ(osdFollow_update(&f, 9, 7, 0x00000100u), OSD_FOLLOW_NONE);
    ASSERT_EQ(osdFollow_update(&f, 9, 7, 0xFFFFFFF0u + OSD_FOLLOW_REDRAW_MS), OSD_FOLLOW_REDRAW);
}

int main(void)
{
    printf("\n=== osd_follow.h Unit Tests ===\n\n");
    RUN_TEST(nothing_on_the_first_look_or_without_a_change);
    RUN_TEST(a_change_stops_the_preview_then_a_redraw_after_the_bar);
    RUN_TEST(each_change_counts_from_the_last_one);
    RUN_TEST(the_brightness_too);
    RUN_TEST(tick_wraparound);
    TEST_REPORT();
    return test_failures;
}
