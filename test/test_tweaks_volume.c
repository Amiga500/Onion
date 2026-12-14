/**
 * @file test_tweaks_volume.c
 * @brief Tests for src/tweaks/volume_item.h
 *
 * Tweaks > Advanced > Volume, for a device whose volume buttons broke.
 *
 * Build and run: cc -o /tmp/t test_tweaks_volume.c && /tmp/t
 * (test_scripts.sh: tweaks_volume_without_buttons)
 */

#include "../src/tweaks/volume_item.h"
#include "onion_test.h"

TEST(the_buttons_steps)
{
    ASSERT_EQ(TWEAKS_VOLUME_MAX, 20);
    ASSERT_EQ(tweaks_volumeToApply(0, false), 0);
    ASSERT_EQ(tweaks_volumeToApply(12, false), 12);
    ASSERT_EQ(tweaks_volumeToApply(20, false), 20);
}

TEST(out_of_range_is_kept_in_it)
{
    ASSERT_EQ(tweaks_volumeToApply(25, false), 20);
    ASSERT_EQ(tweaks_volumeToApply(-1, false), 0);
}

TEST(nothing_while_muted)
{
    ASSERT_EQ(tweaks_volumeToApply(15, true), 0);
}

int main(void)
{
    RUN_TEST(the_buttons_steps);
    RUN_TEST(out_of_range_is_kept_in_it);
    RUN_TEST(nothing_while_muted);
    TEST_REPORT();
    return test_failures;
}
