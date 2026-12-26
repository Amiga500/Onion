/**
 * @file test_batmon_watch.c
 * @brief Tests for src/keymon/batmon_watch.h (production header) and its use
 *
 * keymon starts batmon again when it is gone, every 15 s, except once a
 * shutdown has been ordered. Without it, a batmon that died during a game
 * left /tmp/percBat stale or missing until the game ended, and the low
 * battery save and quit never fired.
 *
 * Build and run: make -f Makefile.unit test_batmon_watch
 */

#include "../src/keymon/batmon_watch.h"
#include "../src/keymon/volume_recheck.h"
#include "onion_test.h"

#include <stdio.h>
#include <string.h>

TEST(gone_is_started_again)
{
    ASSERT_TRUE(batmonWatch_shouldStart(false, false));
}

TEST(running_is_left_alone)
{
    ASSERT_FALSE(batmonWatch_shouldStart(true, false));
    ASSERT_FALSE(batmonWatch_shouldStart(true, true));
}

TEST(not_during_a_shutdown)
{
    ASSERT_FALSE(batmonWatch_shouldStart(false, true));
}

/* keymon.c asks it in the 15 s block, with the real process and shutdown
 * checks, and starts batmon detached (no zombie, keymon never waits). */
TEST(keymon_asks_it_every_15_s)
{
    FILE *fp = fopen("../src/keymon/keymon.c", "r");
    ASSERT_TRUE(fp != NULL);
    static char src[1 << 18];
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    const char *block = strstr(src, "if (elapsed_sec < CHECK_SEC)");
    const char *call = strstr(src, "batmonWatch_shouldStart(process_isRunning(\"batmon\"), shutdown_in_progress())");
    const char *reset = block ? strstr(block, "elapsed_sec = 0;") : NULL;
    ASSERT_TRUE(block != NULL && call != NULL && reset != NULL);
    ASSERT_TRUE(call > block && call < reset);
    const char *spawn = strstr(call, "process_spawn_detached(batmon_argv)");
    ASSERT_TRUE(spawn != NULL && spawn < reset);
}

/* Standby stops batmon even when keymon started it (parent init) */
TEST(standby_stops_a_detached_batmon)
{
    ASSERT_TRUE(batmonWatch_stopInStandby(1, "(batmon)"));
    ASSERT_TRUE(batmonWatch_stopInStandby(250, "(batmon)"));
    ASSERT_TRUE(batmonWatch_stopInStandby(1, "(audioserver)"));
    ASSERT_TRUE(batmonWatch_stopInStandby(250, "(audioserver)"));
}

TEST(standby_keeps_the_rule_for_the_others)
{
    ASSERT_TRUE(batmonWatch_stopInStandby(250, "(retroarch)"));
    ASSERT_FALSE(batmonWatch_stopInStandby(1, "(retroarch)"));
    ASSERT_FALSE(batmonWatch_stopInStandby(2, "(kworker/0:1)"));
    ASSERT_FALSE(batmonWatch_stopInStandby(1, "(batmonx)"));
}

/* suspend() asks it in place of its own parent check */
TEST(suspend_asks_it)
{
    FILE *fp = fopen("../src/keymon/keymon.c", "r");
    ASSERT_TRUE(fp != NULL);
    static char src[1 << 18];
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    const char *fn = strstr(src, "int suspend(uint32_t mode)");
    ASSERT_TRUE(fn != NULL);
    const char *ask = strstr(fn, "batmonWatch_stopInStandby(ppid, comm)");
    const char *stop = strstr(fn, "kill(pid, SIGSTOP)");
    ASSERT_TRUE(ask != NULL && stop != NULL && ask < stop);
}

/* The volume set at keymon's start is set again 1, 2 and 4 s later */
TEST(volume_set_again_after_the_start)
{
    VolumeRecheck check = {5000, 0};
    ASSERT_EQ(volumeRecheck_waitMs(&check, 5000), 1000);
    ASSERT_EQ(volumeRecheck_waitMs(&check, 5999), 1);
    ASSERT_EQ(volumeRecheck_waitMs(&check, 6000), 0);
    check.done++;
    ASSERT_EQ(volumeRecheck_waitMs(&check, 6000), 1000);
    /* late (a game's launch): made at once, one after the other */
    ASSERT_EQ(volumeRecheck_waitMs(&check, 9500), 0);
    check.done++;
    ASSERT_EQ(volumeRecheck_waitMs(&check, 9500), 0);
    check.done++;
    ASSERT_EQ(volumeRecheck_waitMs(&check, 9500), -1);
    ASSERT_EQ(volumeRecheck_waitMs(&check, 5000), -1);
    /* the clock's 32 bits run over */
    VolumeRecheck wrap = {0xFFFFFF00u, 0};
    ASSERT_EQ(volumeRecheck_waitMs(&wrap, 0x00000100u), 1000 - 512);
}

/* keymon.c: made in the main loop, with the mute, and the wait shortened */
TEST(keymon_sets_the_volume_again)
{
    static char src[200000];
    FILE *fp = fopen("../src/keymon/keymon.c", "r");
    ASSERT_TRUE(fp != NULL);
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    const char *due = strstr(src, "if (volumeRecheck_waitMs(&volume_recheck, (uint32_t)getMilliseconds()) == 0) {");
    ASSERT_TRUE(due != NULL);
    const char *set = strstr(due, "setVolume(settings.mute ? 0 : settings.volume);");
    const char *wait = strstr(due, "poll_timeout_ms = volume_wait;");
    const char *sleep = strstr(due, "poll(fds, 1, poll_timeout_ms)");
    ASSERT_TRUE(set != NULL && wait != NULL && sleep != NULL);
    ASSERT_TRUE(set < wait && wait < sleep);
}

int main(void)
{
    printf("\n=== keymon starts batmon again ===\n\n");
    RUN_TEST(gone_is_started_again);
    RUN_TEST(running_is_left_alone);
    RUN_TEST(not_during_a_shutdown);
    RUN_TEST(keymon_asks_it_every_15_s);
    RUN_TEST(standby_stops_a_detached_batmon);
    RUN_TEST(standby_keeps_the_rule_for_the_others);
    RUN_TEST(suspend_asks_it);
    RUN_TEST(volume_set_again_after_the_start);
    RUN_TEST(keymon_sets_the_volume_again);
    TEST_REPORT();
    return test_failures;
}
