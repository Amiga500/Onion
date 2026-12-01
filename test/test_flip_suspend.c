/**
 * @file test_flip_suspend.c
 * @brief Tests for src/keymon/flip_suspend.h (production header)
 *
 * The Mini Flip suspend loop: the lid wakes it, the timeout powers it off
 * (also on the charger).
 *
 * Build and run: make -f Makefile.unit test_flip_suspend
 */

#include "../src/keymon/flip_suspend.h"
#include "onion_test.h"

TEST(unchanged_lid_before_timeout_is_idle)
{
    ASSERT_TRUE(flipSuspend_nothingToDo(0, 0, false));
    ASSERT_TRUE(flipSuspend_nothingToDo(1, 1, false));
    ASSERT_TRUE(flipSuspend_nothingToDo(-1, -1, false));
}

TEST(lid_opened_needs_check)
{
    ASSERT_FALSE(flipSuspend_nothingToDo(1, 0, false));
}

TEST(lid_closed_or_unreadable_change_needs_check)
{
    /* The saved state is updated in these cases. */
    ASSERT_FALSE(flipSuspend_nothingToDo(0, 1, false));
    ASSERT_FALSE(flipSuspend_nothingToDo(-1, 0, false));
    ASSERT_FALSE(flipSuspend_nothingToDo(0, -1, false));
}

TEST(timeout_needs_check)
{
    ASSERT_FALSE(flipSuspend_nothingToDo(0, 0, true));
    ASSERT_FALSE(flipSuspend_nothingToDo(1, 1, true));
}

/* flipSuspend_step: the lid wakes the Flip, charging or not (a charging
 * Flip used to ignore it, known issue in beta 8); the charger is not
 * looked at any more. */

TEST(lid_open_wakes)
{
    int saved = 0;
    ASSERT_TRUE(flipSuspend_step(1, &saved, false) == FLIP_SUSPEND_WAKE);
    saved = 0;
    ASSERT_TRUE(flipSuspend_step(1, &saved, true) == FLIP_SUSPEND_WAKE);
}

TEST(idle_iteration_stays)
{
    int saved = 0;
    ASSERT_TRUE(flipSuspend_step(0, &saved, false) == FLIP_SUSPEND_STAY);
}

TEST(lid_change_is_recorded)
{
    /* Closed again after an unreadable read: the saved state follows, so a
     * later opening is seen as one. */
    int saved = -1;
    ASSERT_TRUE(flipSuspend_step(0, &saved, false) == FLIP_SUSPEND_STAY);
    ASSERT_TRUE(saved == 0);
    ASSERT_TRUE(flipSuspend_step(1, &saved, false) == FLIP_SUSPEND_WAKE);
}

/* The timeout powers off on the charger too: axp_test says charging (3)
 * even with the battery full (Mini Plus, 79 % to 100 %), so a Flip left in
 * standby on the charger never powered off. */
TEST(timeout_powers_off_also_on_the_charger)
{
    int saved = 0;
    ASSERT_TRUE(flipSuspend_step(0, &saved, true) == FLIP_SUSPEND_POWER_OFF);
    saved = 1;
    ASSERT_TRUE(flipSuspend_step(1, &saved, true) == FLIP_SUSPEND_POWER_OFF);
}

/* Lid close action vs Power "single press: Shutdown" (#228). */

TEST(lid_suspend_ignores_power_shutdown_setting)
{
    /* The #228 combination: lid = Suspend, Power = Shutdown. */
    ASSERT_TRUE(flipLid_onClose(FLIP_LID_SUSPEND, true, false) == FLIP_LID_SUSPEND);
    ASSERT_TRUE(flipLid_onClose(FLIP_LID_SUSPEND, false, false) == FLIP_LID_SUSPEND);
}

TEST(lid_action_matrix)
{
    const int actions[] = {FLIP_LID_SUSPEND, FLIP_LID_SHUTDOWN, FLIP_LID_NOTHING};
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(flipLid_onClose(actions[i], false, false) == (FlipLidAction)actions[i]);
        ASSERT_TRUE(flipLid_onClose(actions[i], true, false) == (FlipLidAction)actions[i]);
    }
}

TEST(lid_unknown_action_does_nothing)
{
    ASSERT_TRUE(flipLid_onClose(-1, false, false) == FLIP_LID_NOTHING);
    ASSERT_TRUE(flipLid_onClose(3, true, false) == FLIP_LID_NOTHING);
    ASSERT_TRUE(flipLid_onClose(99, false, false) == FLIP_LID_NOTHING);
}

/* Lid closed right after Power off (zazzagone, Mini Flip): the shutdown
 * already started must win, whatever the lid setting. */
TEST(lid_ignored_once_shutdown_started)
{
    const int actions[] = {FLIP_LID_SUSPEND, FLIP_LID_SHUTDOWN, FLIP_LID_NOTHING, 99};
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(flipLid_onClose(actions[i], false, true) == FLIP_LID_NOTHING);
        ASSERT_TRUE(flipLid_onClose(actions[i], true, true) == FLIP_LID_NOTHING);
    }
}

int main(void)
{
    printf("\n=== flip_suspend.h Unit Tests ===\n\n");
    RUN_TEST(unchanged_lid_before_timeout_is_idle);
    RUN_TEST(lid_opened_needs_check);
    RUN_TEST(lid_closed_or_unreadable_change_needs_check);
    RUN_TEST(timeout_needs_check);
    RUN_TEST(lid_open_wakes);
    RUN_TEST(idle_iteration_stays);
    RUN_TEST(lid_change_is_recorded);
    RUN_TEST(timeout_powers_off_also_on_the_charger);
    RUN_TEST(lid_suspend_ignores_power_shutdown_setting);
    RUN_TEST(lid_action_matrix);
    RUN_TEST(lid_unknown_action_does_nothing);
    RUN_TEST(lid_ignored_once_shutdown_started);
    TEST_REPORT();
    return test_failures;
}
