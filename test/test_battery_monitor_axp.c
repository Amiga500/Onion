/**
 * @file test_battery_monitor_axp.c
 * @brief Battery Monitor: when the PMIC's coulomb counter may be set to
 *        100 % (src/batteryMonitorUI/axp_logic.h).
 */
#include <stdbool.h>

#include "../src/batteryMonitorUI/axp_logic.h"
#include "../src/batteryMonitorUI/battery_estimate.h"
#include "onion_test.h"

TEST(sync_threshold_follows_the_charge_limit)
{
    /* 4.10 V limit (code 0): a full cell rests near 4.08 V */
    ASSERT_EQ(axp_sync_check(true, true, false, 4050, 0), AXP_SYNC_OK);
    ASSERT_EQ(axp_sync_check(true, true, false, 3990, 0), AXP_SYNC_NOT_FULL);
    /* 4.20 V limit (code 2): 4.00-4.09 V is a cell at roughly 80-90 %,
     * not a full one; setting the counter to 100 % there makes the gauge
     * read high and the low battery warning come late */
    ASSERT_EQ(axp_sync_check(true, true, false, 4050, 2), AXP_SYNC_NOT_FULL);
    ASSERT_EQ(axp_sync_check(true, true, false, 4150, 2), AXP_SYNC_OK);
    /* limit not read: the stricter threshold */
    ASSERT_EQ(axp_sync_check(true, true, false, 4050, -1), AXP_SYNC_NOT_FULL);
    ASSERT_EQ(axp_sync_check(true, true, false, 4150, -1), AXP_SYNC_OK);
}

TEST(sync_refusals_kept)
{
    ASSERT_EQ(axp_sync_check(false, true, false, 4150, 2), AXP_SYNC_NO_PMIC);
    ASSERT_EQ(axp_sync_check(true, false, false, 4150, 2), AXP_SYNC_NO_CAP);
    ASSERT_EQ(axp_sync_check(true, true, true, 4150, 2), AXP_SYNC_CHARGING);
    ASSERT_EQ(axp_sync_check(true, true, false, 0, 2), AXP_SYNC_NOT_FULL);
}

TEST(poll_with_a_failed_status_or_voltage_read_is_not_usable)
{
    /* B8H, B9H, 78H (voltage) and 01H (charging) all read */
    ASSERT_TRUE(axp_poll_usable(0xC0, 0x64, 0x0E10, 0x40));
    /* 01H failed: it used to read as "not charging", and the counter sync,
     * the capacity save and the battery test went on with the charger in */
    ASSERT_FALSE(axp_poll_usable(0xC0, 0x64, 0x0E10, -1));
    /* 78H failed: the voltage read 0 V (the test's 3.5 V abort skipped it) */
    ASSERT_FALSE(axp_poll_usable(0xC0, 0x64, -1, 0x40));
    ASSERT_FALSE(axp_poll_usable(-1, 0x64, 0x0E10, 0x40));
    ASSERT_FALSE(axp_poll_usable(0xC0, -1, 0x0E10, 0x40));
}

TEST(left_estimate_with_damaged_levels_stays_in_bounds)
{
    /* a damaged log: negative levels used to index sum[] and cnt[] below 0 */
    log_row rows[] = {
        {80, 600, false}, {79, 600, false}, {78, 600, false},
        {-3, 600, false}, {-5, 600, false},
        {100, 0, true},
        {70, 300, false},
    };
    int n = (int)(sizeof(rows) / sizeof(rows[0]));
    int left = estimate_left_seconds(rows, n);
    ASSERT_TRUE(left >= 0);
    /* the good rows alone give the same estimate: the bad ones are skipped */
    log_row good[] = {
        {80, 600, false}, {79, 600, false}, {78, 600, false},
        {100, 0, true},
        {70, 300, false},
    };
    ASSERT_EQ(left, estimate_left_seconds(good, 5));
}

TEST(current_level_text)
{
    char t[10];
    battery_level_text(73, t, sizeof(t));
    ASSERT_STREQ(t, "73%");
    battery_level_text(100, t, sizeof(t));
    ASSERT_STREQ(t, "100%");
    /* batmon logs 500 on the Mini while charging: not a percentage */
    battery_level_text(500, t, sizeof(t));
    ASSERT_STREQ(t, "Charging");
    /* a damaged log: nothing past the 10-byte buffer, no made-up level */
    battery_level_text(123456789, t, sizeof(t));
    ASSERT_STREQ(t, "Charging");
    battery_level_text(-1, t, sizeof(t));
    ASSERT_STREQ(t, "-");
}

TEST(default_capacity_is_the_console_s_own)
{
    ASSERT_EQ(axp_default_capacity(285), 2500); /* Mini Flip: it was 3000 */
    ASSERT_EQ(axp_default_capacity(354), 3000); /* Mini Plus */
}

/* Charged while the console was off: batmon logs nothing, the level only comes
 * back higher. It was not taken for a charge: the time since the last charge
 * held the use before it too (5 h 17 for 2 h), and LEFT was too long. */
TEST(a_charge_with_the_console_off_ends_the_session)
{
    log_row seen[260], unseen[260];
    int s = 0, u = 0;
    log_row c = {60, 300, true};
    s = log_add(seen, s, c);
    u = log_add(unseen, u, c);
    for (int level = 90; level >= 5; level--) {
        log_row r = {level, 140, false};
        s = log_add(seen, s, r);
        u = log_add(unseen, u, r);
    }
    log_row charge = {100, 0, true};
    s = log_add(seen, s, charge); /* the same charge, with the console on */
    for (int level = 100; level >= 66; level--) {
        log_row r = {level, 200, false};
        s = log_add(seen, s, r);
        u = log_add(unseen, u, r);
    }
    ASSERT_EQ(s, u);
    for (int i = 0; i < s; i++) {
        ASSERT_EQ(seen[i].level, unseen[i].level);
        ASSERT_EQ(seen[i].charging, unseen[i].charging);
    }
    ASSERT_EQ(estimate_left_seconds(seen, s), estimate_left_seconds(unseen, u));
}

TEST(only_a_clear_rise_on_battery_is_a_charge_not_seen)
{
    ASSERT_TRUE(log_charge_unseen(5, false, 100, false));
    ASSERT_TRUE(log_charge_unseen(40, false, 40 + LOG_CHARGE_UNSEEN_MIN, false));
    ASSERT_FALSE(log_charge_unseen(92, false, 94, false));  /* the gauge alone */
    ASSERT_FALSE(log_charge_unseen(50, false, 49, false));
    ASSERT_FALSE(log_charge_unseen(20, true, 90, false));   /* logged as a charge */
    ASSERT_FALSE(log_charge_unseen(20, false, 90, true));
    ASSERT_FALSE(log_charge_unseen(20, false, 500, false)); /* "charging" on the Mini */
    ASSERT_FALSE(log_charge_unseen(-1, false, 90, false));  /* a damaged log */
}

int main(void)
{
    RUN_TEST(sync_threshold_follows_the_charge_limit);
    RUN_TEST(sync_refusals_kept);
    RUN_TEST(poll_with_a_failed_status_or_voltage_read_is_not_usable);
    RUN_TEST(left_estimate_with_damaged_levels_stays_in_bounds);
    RUN_TEST(current_level_text);
    RUN_TEST(default_capacity_is_the_console_s_own);
    RUN_TEST(a_charge_with_the_console_off_ends_the_session);
    RUN_TEST(only_a_clear_rise_on_battery_is_a_charge_not_seen);
    TEST_REPORT();
    return test_failures;
}
