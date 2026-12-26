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
    TEST_REPORT();
    return test_failures;
}
