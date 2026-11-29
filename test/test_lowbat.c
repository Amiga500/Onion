/**
 * @file test_lowbat.c
 * @brief src/keymon/lowbat.h: keymon's low battery level, confirmed before
 * it acts (by ksielick, fix/keymon-lowbat-confirm; his tests of the
 * header, ported).
 *
 * The level must be low on three checks in a row, with a battery voltage
 * that fits an empty cell on the Mini+ and Flip; the charger or a level
 * that is fine again resets the count.
 *
 * Build and run: make -f Makefile.unit test_lowbat
 */

#include "../src/keymon/lowbat.h"
#include "onion_test.h"
#define N 8

/* One check per entry: pct < 0 is "no level published", level low when
 * pct <= limit (what lowBattery_levelReached() answers). */
static void run(int limit, int n, const int *pct, const int *mv, const int *charging, LowBatResult *got)
{
    LowBatState s = {0};
    for (int i = 0; i < n; i++) {
        const bool known = pct[i] >= 0;
        const bool low = limit > 0 && known && pct[i] <= limit;
        got[i] = lowbat_check(&s, limit > 0, known, low, mv[i], charging[i] != 0);
    }
}

#define ASSERT_SEQ(n, got, want) \
    do { \
        for (int i_ = 0; i_ < (n); i_++) \
            ASSERT_EQ((int)(got)[i_], (int)(want)[i_]); \
    } while (0)

TEST(one_wrong_low_reading_at_4_volts_is_rejected)
{
    /* seen on a Mini+: a wrong low percentage with the cell at 4.0 V */
    const int p[] = {94, 1, 94, 94}, m[] = {4020, 4020, 4020, 4010}, c[] = {0, 0, 0, 0};
    const LowBatResult want[] = {LOWBAT_OFF, LOWBAT_REJECTED, LOWBAT_OFF, LOWBAT_OFF};
    LowBatResult got[N];
    run(4, 4, p, m, c, got);
    ASSERT_SEQ(4, got, want);
}

TEST(wrong_low_readings_in_a_row_at_4_volts_never_confirm)
{
    const int p[] = {1, 1, 1, 1, 1}, m[] = {4020, 4020, 4020, 4020, 4020}, c[] = {0, 0, 0, 0, 0};
    const LowBatResult want[] = {LOWBAT_REJECTED, LOWBAT_REJECTED, LOWBAT_REJECTED, LOWBAT_REJECTED, LOWBAT_REJECTED};
    LowBatResult got[N];
    run(4, 5, p, m, c, got);
    ASSERT_SEQ(5, got, want);
}

TEST(no_published_level_does_nothing)
{
    const int p[] = {-1, -1, -1, -1}, m[] = {3400, 3400, 3400, 3400}, c[] = {0, 0, 0, 0};
    const LowBatResult want[] = {LOWBAT_UNKNOWN, LOWBAT_UNKNOWN, LOWBAT_UNKNOWN, LOWBAT_UNKNOWN};
    LowBatResult got[N];
    run(4, 4, p, m, c, got);
    ASSERT_SEQ(4, got, want);
}

TEST(real_discharge_confirms_on_the_third_check)
{
    const int p[] = {5, 4, 4, 3, 3}, m[] = {3520, 3480, 3470, 3450, 3440}, c[] = {0, 0, 0, 0, 0};
    const LowBatResult want[] = {LOWBAT_OFF, LOWBAT_PENDING, LOWBAT_PENDING, LOWBAT_CONFIRMED, LOWBAT_CONFIRMED};
    LowBatResult got[N];
    run(4, 5, p, m, c, got);
    ASSERT_SEQ(5, got, want);
}

TEST(missing_level_between_low_readings_keeps_the_count)
{
    const int p[] = {2, -1, 2, 2}, m[] = {3450, 3450, 3450, 3450}, c[] = {0, 0, 0, 0};
    const LowBatResult want[] = {LOWBAT_PENDING, LOWBAT_UNKNOWN, LOWBAT_PENDING, LOWBAT_CONFIRMED};
    LowBatResult got[N];
    run(4, 4, p, m, c, got);
    ASSERT_SEQ(4, got, want);
}

TEST(isolated_low_readings_without_a_voltage_never_confirm)
{
    /* Mini v1-v4: no power chip, mv is -1 */
    const int p[] = {2, 50, 2, 50, 2}, m[] = {-1, -1, -1, -1, -1}, c[] = {0, 0, 0, 0, 0};
    const LowBatResult want[] = {LOWBAT_PENDING, LOWBAT_OFF, LOWBAT_PENDING, LOWBAT_OFF, LOWBAT_PENDING};
    LowBatResult got[N];
    run(4, 5, p, m, c, got);
    ASSERT_SEQ(5, got, want);
}

TEST(without_a_voltage_three_low_readings_confirm)
{
    const int p[] = {1, 1, 1}, m[] = {-1, -1, -1}, c[] = {0, 0, 0};
    const LowBatResult want[] = {LOWBAT_PENDING, LOWBAT_PENDING, LOWBAT_CONFIRMED};
    LowBatResult got[N];
    run(4, 3, p, m, c, got);
    ASSERT_SEQ(3, got, want);
}

TEST(charger_resets_the_count)
{
    const int p[] = {2, 2, 2, 2}, m[] = {3450, 3450, 3700, 3450}, c[] = {0, 0, 1, 0};
    const LowBatResult want[] = {LOWBAT_PENDING, LOWBAT_PENDING, LOWBAT_OFF, LOWBAT_PENDING};
    LowBatResult got[N];
    run(4, 4, p, m, c, got);
    ASSERT_SEQ(4, got, want);
}

TEST(charger_after_a_confirmed_low_level_clears_it)
{
    /* LOWBAT_OFF is what lets keymon remove a .lowBat left behind */
    const int p[] = {2, 2, 2, 2, 60}, m[] = {3450, 3450, 3450, 3900, 3900}, c[] = {0, 0, 0, 1, 0};
    const LowBatResult want[] = {LOWBAT_PENDING, LOWBAT_PENDING, LOWBAT_CONFIRMED, LOWBAT_OFF, LOWBAT_OFF};
    LowBatResult got[N];
    run(4, 5, p, m, c, got);
    ASSERT_SEQ(5, got, want);
}

TEST(switched_off_in_tweaks)
{
    const int p[] = {0, 0, 0}, m[] = {3300, 3300, 3300}, c[] = {0, 0, 0};
    const LowBatResult want[] = {LOWBAT_OFF, LOWBAT_OFF, LOWBAT_OFF};
    LowBatResult got[N];
    run(0, 3, p, m, c, got);
    ASSERT_SEQ(3, got, want);
}

TEST(voltage_limit_is_exclusive)
{
    LowBatState s = {0};
    ASSERT_EQ((int)lowbat_check(&s, true, true, true, LOWBAT_MAX_MV, false), (int)LOWBAT_REJECTED);
    ASSERT_EQ((int)lowbat_check(&s, true, true, true, LOWBAT_MAX_MV - 1, false), (int)LOWBAT_PENDING);
}

TEST(millivolts_from_the_adc_registers)
{
    /* 0xE4C = 3660 steps of 1.1 mV */
    ASSERT_EQ(lowbat_millivolts(0xE4, 0x0C), 4026);
    /* only the lower 4 bits of 79H count */
    ASSERT_EQ(lowbat_millivolts(0xE4, 0xFC), 4026);
    ASSERT_EQ(lowbat_millivolts(0xC6, 0x00), 3484);
}

TEST(millivolts_unknown_on_a_failed_read)
{
    ASSERT_EQ(lowbat_millivolts(-1, 0x0C), -1);
    ASSERT_EQ(lowbat_millivolts(0xE4, -1), -1);
    ASSERT_EQ(lowbat_millivolts(0, 0), -1);
}

/* ---- what keymon does once the level is confirmed (f72d09db) ---- */

TEST(menus_switch_off_at_once)
{
    ASSERT_EQ(lowbat_action(1, LOWBAT_IN_MENU, true), LOWBAT_ACT_POWER_OFF);
    ASSERT_EQ(lowbat_action(1, LOWBAT_IN_MENU, false), LOWBAT_ACT_POWER_OFF);
}

TEST(a_game_with_auto_save_is_closed)
{
    ASSERT_EQ(lowbat_action(1, LOWBAT_IN_GAME, true), LOWBAT_ACT_CLOSE_GAME);
    ASSERT_EQ(lowbat_action(LOWBAT_GRACE_CHECKS, LOWBAT_IN_GAME, true), LOWBAT_ACT_CLOSE_GAME);
}

TEST(a_game_without_auto_save_waits_for_the_grace)
{
    ASSERT_EQ(lowbat_action(1, LOWBAT_IN_GAME, false), LOWBAT_ACT_NONE);
    ASSERT_EQ(lowbat_action(LOWBAT_GRACE_CHECKS, LOWBAT_IN_GAME, false), LOWBAT_ACT_NONE);
    ASSERT_EQ(lowbat_action(LOWBAT_GRACE_CHECKS + 1, LOWBAT_IN_GAME, false), LOWBAT_ACT_POWER_OFF);
}

TEST(an_app_gets_the_flag_then_switches_off)
{
    ASSERT_EQ(lowbat_action(1, LOWBAT_IN_OTHER, true), LOWBAT_ACT_FLAG);
    ASSERT_EQ(lowbat_action(LOWBAT_GRACE_CHECKS, LOWBAT_IN_OTHER, false), LOWBAT_ACT_FLAG);
    ASSERT_EQ(lowbat_action(LOWBAT_GRACE_CHECKS + 1, LOWBAT_IN_OTHER, false), LOWBAT_ACT_POWER_OFF);
}

TEST(the_grace_is_ten_minutes)
{
    ASSERT_EQ(LOWBAT_GRACE_CHECKS * 15, 600);
}

int main(void)
{
    RUN_TEST(one_wrong_low_reading_at_4_volts_is_rejected);
    RUN_TEST(wrong_low_readings_in_a_row_at_4_volts_never_confirm);
    RUN_TEST(no_published_level_does_nothing);
    RUN_TEST(real_discharge_confirms_on_the_third_check);
    RUN_TEST(missing_level_between_low_readings_keeps_the_count);
    RUN_TEST(isolated_low_readings_without_a_voltage_never_confirm);
    RUN_TEST(without_a_voltage_three_low_readings_confirm);
    RUN_TEST(charger_resets_the_count);
    RUN_TEST(charger_after_a_confirmed_low_level_clears_it);
    RUN_TEST(switched_off_in_tweaks);
    RUN_TEST(voltage_limit_is_exclusive);
    RUN_TEST(millivolts_from_the_adc_registers);
    RUN_TEST(millivolts_unknown_on_a_failed_read);
    RUN_TEST(menus_switch_off_at_once);
    RUN_TEST(a_game_with_auto_save_is_closed);
    RUN_TEST(a_game_without_auto_save_waits_for_the_grace);
    RUN_TEST(an_app_gets_the_flag_then_switches_off);
    RUN_TEST(the_grace_is_ten_minutes);
    TEST_REPORT();
    return test_failures;
}
