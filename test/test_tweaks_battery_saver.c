/**
 * @file test_tweaks_battery_saver.c
 * @brief Tweaks > System > Battery saver: what it changes, keeps and gives back
 *        (src/tweaks/battery_saver.h).
 *
 * Turned on, it lowers the brightness to 4 and turns Wi-Fi off. Turned off,
 * it gives back what it changed, but only what is still as it left it: a
 * brightness or a Wi-Fi state set by hand meanwhile stays.
 *
 * Build and run: make -f Makefile.unit test_tweaks_battery_saver
 */

#include "onion_test.h"
#include <stdbool.h>
#include <stdio.h>

#include "../src/tweaks/battery_saver.h"

TEST(lower_from_brightness_7_with_wifi)
{
    BatterySaverNow now = {7, 1};
    BatterySaverKept kept = batterySaver_lower(&now, true);
    ASSERT_EQ(now.brightness, 4);
    ASSERT_EQ(now.wifi_on, 0);
    ASSERT_EQ(kept.brightness, 7);
    ASSERT_TRUE(kept.wifi);
}

TEST(lower_never_raises_the_brightness)
{
    BatterySaverNow dim = {3, 1};
    BatterySaverKept kept = batterySaver_lower(&dim, true);
    ASSERT_EQ(dim.brightness, 3);
    ASSERT_EQ(kept.brightness, BATTERY_SAVER_NOT_KEPT);

    BatterySaverNow same = {BATTERY_SAVER_BRIGHTNESS, 1};
    kept = batterySaver_lower(&same, true);
    ASSERT_EQ(same.brightness, 4);
    ASSERT_EQ(kept.brightness, BATTERY_SAVER_NOT_KEPT);
}

TEST(lower_leaves_wifi_alone_when_already_off)
{
    BatterySaverNow now = {7, 0};
    BatterySaverKept kept = batterySaver_lower(&now, true);
    ASSERT_EQ(now.wifi_on, 0);
    ASSERT_FALSE(kept.wifi);
}

/* A Mini has no Wi-Fi: whatever its system.json says stays. */
TEST(lower_leaves_wifi_alone_without_wifi)
{
    BatterySaverNow now = {7, 1};
    BatterySaverKept kept = batterySaver_lower(&now, false);
    ASSERT_EQ(now.brightness, 4);
    ASSERT_EQ(now.wifi_on, 1);
    ASSERT_FALSE(kept.wifi);
}

TEST(restore_gives_both_back)
{
    BatterySaverNow now = {4, 0};
    batterySaver_restore(&now, (BatterySaverKept){7, true});
    ASSERT_EQ(now.brightness, 7);
    ASSERT_EQ(now.wifi_on, 1);
}

TEST(restore_keeps_a_brightness_set_by_hand)
{
    BatterySaverNow raised = {6, 0};
    batterySaver_restore(&raised, (BatterySaverKept){7, true});
    ASSERT_EQ(raised.brightness, 6);
    ASSERT_EQ(raised.wifi_on, 1);

    BatterySaverNow lowered = {2, 0};
    batterySaver_restore(&lowered, (BatterySaverKept){7, true});
    ASSERT_EQ(lowered.brightness, 2);
    ASSERT_EQ(lowered.wifi_on, 1);
}

TEST(restore_keeps_wifi_turned_on_by_hand)
{
    BatterySaverNow now = {4, 1};
    batterySaver_restore(&now, (BatterySaverKept){7, true});
    ASSERT_EQ(now.brightness, 7);
    ASSERT_EQ(now.wifi_on, 1);
}

TEST(restore_touches_nothing_it_did_not_change)
{
    BatterySaverNow now = {3, 0};
    batterySaver_restore(&now, (BatterySaverKept){BATTERY_SAVER_NOT_KEPT, false});
    ASSERT_EQ(now.brightness, 3);
    ASSERT_EQ(now.wifi_on, 0);
}

/* A brightness it kept is one it lowered: above 4, and 10 at most. */
TEST(restore_ignores_a_damaged_kept_brightness)
{
    const int damaged[] = {99, -5, 4, 0, 11};
    for (int i = 0; i < 5; i++) {
        BatterySaverNow now = {4, 0};
        batterySaver_restore(&now, (BatterySaverKept){damaged[i], false});
        ASSERT_EQ(now.brightness, 4);
        ASSERT_EQ(now.wifi_on, 0);
    }
}

int main(void)
{
    printf("\n=== Tweaks battery saver Unit Tests ===\n\n");
    RUN_TEST(lower_from_brightness_7_with_wifi);
    RUN_TEST(lower_never_raises_the_brightness);
    RUN_TEST(lower_leaves_wifi_alone_when_already_off);
    RUN_TEST(lower_leaves_wifi_alone_without_wifi);
    RUN_TEST(restore_gives_both_back);
    RUN_TEST(restore_keeps_a_brightness_set_by_hand);
    RUN_TEST(restore_keeps_wifi_turned_on_by_hand);
    RUN_TEST(restore_touches_nothing_it_did_not_change);
    RUN_TEST(restore_ignores_a_damaged_kept_brightness);
    TEST_REPORT();
    return test_failures;
}
