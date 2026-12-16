/**
 * @file test_batmon_single.c
 * @brief Tests for src/batmon/single.h (production header) and its use
 *
 * One batmon at a time: runtime.sh and keymon both start it again when it
 * is gone. A second one must leave at once, before atexit(cleanup) (which
 * removes /tmp/percBat), and the lock must not outlive batmon: not after
 * SIGKILL, nor in a program batmon started (axp_test, every 15 s).
 *
 * Build and run: make -f Makefile.unit test_batmon_single
 */

#define BATMON_LOCK_KEY "/tmp/onion-test-batmon-single"
#include "../src/batmon/single.h"
#include "onion_test.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* In a child process: 0 when it got the lock, 1 when not. */
static int take_in_child(void)
{
    pid_t pid = fork();
    if (pid == 0)
        _exit(batmon_takeOnlyLock() ? 0 : 1);
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

TEST(a_second_batmon_does_not_get_it)
{
    pid_t holder = fork();
    if (holder == 0) {
        if (!batmon_takeOnlyLock())
            _exit(2);
        pause();
        _exit(0);
    }
    usleep(200000);
    ASSERT_EQ(take_in_child(), 1);

    /* a crash: the kernel releases it */
    kill(holder, SIGKILL);
    waitpid(holder, NULL, 0);
    ASSERT_EQ(take_in_child(), 0);
}

TEST(a_program_batmon_started_does_not_keep_it)
{
    /* batmon takes the lock, starts a slow program (axp_test) and dies */
    pid_t batmon = fork();
    if (batmon == 0) {
        if (!batmon_takeOnlyLock())
            _exit(2);
        if (fork() == 0) {
            execlp("sleep", "sleep", "2", (char *)NULL);
            _exit(127);
        }
        _exit(0);
    }
    int status = 0;
    waitpid(batmon, &status, 0);
    ASSERT_EQ(WEXITSTATUS(status), 0);
    /* until exec the forked program shares batmon's descriptor: give it
     * time to reach exec (axp_test does at once). It still runs after. */
    usleep(300000);
    /* the program still runs: the lock must be free all the same */
    ASSERT_EQ(take_in_child(), 0);
}

/* batmon.c takes the lock first thing, before atexit(cleanup) and the
 * display, so a second batmon leaves the first one's files alone. */
TEST(batmon_takes_it_before_atexit)
{
    FILE *fp = fopen("../src/batmon/batmon.c", "r");
    ASSERT_TRUE(fp != NULL);
    static char src[1 << 16];
    size_t n = fread(src, 1, sizeof(src) - 1, fp);
    fclose(fp);
    src[n] = '\0';
    const char *lock = strstr(src, "if (!batmon_takeOnlyLock())");
    const char *at = strstr(src, "atexit(cleanup);");
    const char *disp = strstr(src, "display_init(");
    ASSERT_TRUE(lock != NULL);
    ASSERT_TRUE(at != NULL && disp != NULL);
    ASSERT_TRUE(lock < at);
    ASSERT_TRUE(lock < disp);
}

int main(void)
{
    printf("\n=== batmon: one at a time ===\n\n");
    RUN_TEST(a_second_batmon_does_not_get_it);
    RUN_TEST(a_program_batmon_started_does_not_keep_it);
    RUN_TEST(batmon_takes_it_before_atexit);
    TEST_REPORT();
    return test_failures;
}
