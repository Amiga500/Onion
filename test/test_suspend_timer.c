/**
 * @file test_suspend_timer.c
 * @brief Tests for src/keymon/suspend_timer.h (production header)
 *
 * Standby on the Mini and Mini Plus: the wait before the power-off counts
 * from the start of the standby, so input events cannot put it off forever.
 *
 * Build and run: make -f Makefile.unit test_suspend_timer
 */

#include "../src/keymon/suspend_timer.h"
#include "onion_test.h"

TEST(full_timeout_at_the_start)
{
    ASSERT_EQ(suspendTimer_remaining(60000, 0), 60000);
    ASSERT_EQ(suspendTimer_remaining(360000, 0), 360000);
}

TEST(events_do_not_restart_the_wait)
{
    /* An event 50 s in: the next poll waits the 10 s left, not 60 s again */
    ASSERT_EQ(suspendTimer_remaining(60000, 50000), 10000);
    ASSERT_EQ(suspendTimer_remaining(60000, 59999), 1);
}

TEST(elapsed_is_zero_left)
{
    ASSERT_EQ(suspendTimer_remaining(60000, 60000), 0);
    ASSERT_EQ(suspendTimer_remaining(60000, 3600000), 0);
}

TEST(no_timeout_stays_awake)
{
    /* /tmp/stay_awake or sleep timer Off: poll(-1) */
    ASSERT_EQ(suspendTimer_remaining(-1, 0), -1);
    ASSERT_EQ(suspendTimer_remaining(-1, 3600000), -1);
}

TEST(clock_gone_back_counts_from_now)
{
    ASSERT_EQ(suspendTimer_remaining(60000, -5000), 60000);
}

/* RedAmp playing in standby (stay_awake): no power-off timeout, so keymon
 * looks at the flag every 5 s instead of waiting forever. */
TEST(waiting_for_a_player_checks_every_5_s)
{
    ASSERT_EQ(suspendTimer_pollMs(-1, 0, 1), SUSPEND_PLAYER_CHECK_MS);
    ASSERT_EQ(suspendTimer_pollMs(-1, 3600000, 1), 5000);
}

/* The player let go: the usual wait, from when it did. */
TEST(after_the_player_the_usual_wait)
{
    ASSERT_EQ(suspendTimer_pollMs(360000, 0, 0), 360000);
    ASSERT_EQ(suspendTimer_pollMs(360000, 350000, 0), 10000);
    ASSERT_EQ(suspendTimer_pollMs(-1, 0, 0), -1); /* no timer asked: stays awake */
}

/* Sleep timer off: still awake every 5 minutes for a look at the battery. */
TEST(the_battery_is_looked_at)
{
    ASSERT_EQ(suspendTimer_withBatteryMs(-1, 0), 300000);
    ASSERT_EQ(suspendTimer_withBatteryMs(-1, 299000), 1000);
    ASSERT_EQ(suspendTimer_withBatteryMs(-1, 400000), 0);
    ASSERT_EQ(suspendTimer_withBatteryMs(10000, 0), 10000); /* the power-off comes first */
    ASSERT_EQ(suspendTimer_withBatteryMs(360000, 0), 300000);
    ASSERT_EQ(suspendTimer_withBatteryMs(500, 0), 500); /* the Mini Flip's lid */
}

int main(void)
{
    printf("\n=== Standby power-off timer ===\n\n");
    RUN_TEST(full_timeout_at_the_start);
    RUN_TEST(events_do_not_restart_the_wait);
    RUN_TEST(elapsed_is_zero_left);
    RUN_TEST(no_timeout_stays_awake);
    RUN_TEST(clock_gone_back_counts_from_now);
    RUN_TEST(waiting_for_a_player_checks_every_5_s);
    RUN_TEST(after_the_player_the_usual_wait);
    RUN_TEST(the_battery_is_looked_at);
    TEST_REPORT();
    return test_failures;
}
