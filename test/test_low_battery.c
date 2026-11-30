/**
 * @file test_low_battery.c
 * @brief Tests for src/keymon/low_battery.h (production header)
 *
 * "Low battery: save and quit": no reading (-1) never counts as the level
 * reached, and only a game in front is saved and closed.
 *
 * Build and run: make -f Makefile.unit test_low_battery
 */

#include "../src/keymon/low_battery.h"
#include "onion_test.h"

TEST(level_reached_at_or_under_the_setting)
{
    ASSERT_TRUE(lowBattery_levelReached(20, 20));
    ASSERT_TRUE(lowBattery_levelReached(4, 5));
    ASSERT_TRUE(lowBattery_levelReached(0, 1));
    ASSERT_FALSE(lowBattery_levelReached(21, 20));
    ASSERT_FALSE(lowBattery_levelReached(6, 5));
}

TEST(no_reading_is_not_the_level)
{
    /* battery_chargingLevel(): -1 with /tmp/percBat missing or unreadable */
    ASSERT_FALSE(lowBattery_levelReached(-1, 5));
    ASSERT_FALSE(lowBattery_levelReached(-1, 20));
}

TEST(off_never_fires)
{
    ASSERT_FALSE(lowBattery_levelReached(0, 0));
    ASSERT_FALSE(lowBattery_levelReached(-1, 0));
}

TEST(only_a_game_is_closed)
{
    ASSERT_TRUE(lowBattery_inGame(MODE_GAME));
    ASSERT_TRUE(lowBattery_inGame(MODE_DRASTIC));
    ASSERT_FALSE(lowBattery_inGame(MODE_MAIN_UI));
    ASSERT_FALSE(lowBattery_inGame(MODE_SWITCHER));
    ASSERT_FALSE(lowBattery_inGame(MODE_APPS));
    ASSERT_FALSE(lowBattery_inGame(MODE_ADVMENU));
    ASSERT_FALSE(lowBattery_inGame(MODE_UNKNOWN));
}

/* keymon removes a .lowBat left behind; it shut the device down after a
 * later game (lowbat.h, ksielick) */
TEST(a_flag_left_behind_goes_with_the_charger_or_the_option_off)
{
    ASSERT_TRUE(lowBattery_flagStale(3, 4, true));
    ASSERT_TRUE(lowBattery_flagStale(3, 0, false));
}

/* Not just above the level: the reading rises a little once the closed
 * game's load is gone, and runtime.sh must still find the flag (its
 * low_battery_shutdown_due allows the same 2 %). */
TEST(a_flag_left_behind_goes_above_the_level_plus_2)
{
    ASSERT_FALSE(lowBattery_flagStale(4, 4, false));
    ASSERT_FALSE(lowBattery_flagStale(5, 4, false));
    ASSERT_FALSE(lowBattery_flagStale(6, 4, false));
    ASSERT_TRUE(lowBattery_flagStale(7, 4, false));
    ASSERT_FALSE(lowBattery_flagStale(-1, 4, false)); /* no reading */
}

int main(void)
{
    printf("\n=== Low battery save and quit ===\n\n");
    RUN_TEST(level_reached_at_or_under_the_setting);
    RUN_TEST(no_reading_is_not_the_level);
    RUN_TEST(off_never_fires);
    RUN_TEST(only_a_game_is_closed);
    RUN_TEST(a_flag_left_behind_goes_with_the_charger_or_the_option_off);
    RUN_TEST(a_flag_left_behind_goes_above_the_level_plus_2);
    TEST_REPORT();
    return test_failures;
}
