/**
 * @file test_charging_power.c
 * @brief src/chargingState/power_key.h: POWER on the charging screen
 *
 * A press held started RedOnion while POWER was still down, and keymon
 * took it for a power-off: the console switched off as it came in
 * (Amiga500, Mini+). It now starts on the release.
 *
 * Build and run: make -f Makefile.unit test_charging_power
 */
#include "../src/chargingState/power_key.h"
#include "onion_test.h"

static ChargingPowerAction hold(ChargingPower *p, int repeats)
{
    ChargingPowerAction a = chargingState_powerKey(p, 1);
    for (int i = 0; i < repeats && a == CHARGING_POWER_NONE; i++)
        a = chargingState_powerKey(p, 2);
    return a;
}

TEST(held_it_starts_only_on_the_release)
{
    ChargingPower p = {0};
    ASSERT_EQ(hold(&p, 20), CHARGING_POWER_NONE); /* still down: not yet */
    ASSERT_EQ(chargingState_powerKey(&p, 0), CHARGING_POWER_START);
}

TEST(held_about_half_a_second)
{
    ChargingPower p = {0};
    hold(&p, CHARGING_POWER_HOLD_REPEATS);
    ASSERT_EQ(chargingState_powerKey(&p, 0), CHARGING_POWER_TOGGLE_SCREEN);
    ChargingPower q = {0};
    hold(&q, CHARGING_POWER_HOLD_REPEATS + 1);
    ASSERT_EQ(chargingState_powerKey(&q, 0), CHARGING_POWER_START);
}

TEST(a_short_press_turns_the_screen_off_and_on)
{
    ChargingPower p = {0};
    ASSERT_EQ(chargingState_powerKey(&p, 1), CHARGING_POWER_NONE);
    ASSERT_EQ(chargingState_powerKey(&p, 0), CHARGING_POWER_TOGGLE_SCREEN);
    ASSERT_EQ(chargingState_powerKey(&p, 1), CHARGING_POWER_NONE);
    ASSERT_EQ(chargingState_powerKey(&p, 0), CHARGING_POWER_TOGGLE_SCREEN);
}

TEST(a_release_without_its_press_does_nothing)
{
    ChargingPower p = {0};
    ASSERT_EQ(chargingState_powerKey(&p, 0), CHARGING_POWER_NONE);
}

int main(void)
{
    RUN_TEST(held_it_starts_only_on_the_release);
    RUN_TEST(held_about_half_a_second);
    RUN_TEST(a_short_press_turns_the_screen_off_and_on);
    RUN_TEST(a_release_without_its_press_does_nothing);
    TEST_REPORT();
    return test_failures;
}
