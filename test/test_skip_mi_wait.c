// skip_mi_wait (robcodedev): against a small copy of the driver's open and
// close, which wait and wake through one "disconnected" flag.
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "onion_test.h"

static int disconnected, others, opens, missing;

static long t_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

static int mock_open(const char *path, int flags)
{
    (void)flags;
    opens++;
    if (missing || strcmp(path, "/dev/mi_sys") != 0) {
        errno = ENOENT;
        return -1;
    }
    if (!disconnected) { // up to 2 s, or a signal
        struct timespec wait = {2, 0};
        nanosleep(&wait, NULL);
    }
    disconnected = 0;
    return 1000;
}

static int mock_close(int fd)
{
    (void)fd;
    disconnected = 1;
    if (others > 0) { // a program waiting in open wakes, and takes the flag
        others--;
        disconnected = 0;
    }
    return 0;
}

#undef _GNU_SOURCE // it has its own
#define open mock_open
#define close mock_close
#define main skip_main
#include "../src/skip_mi_wait/skip_mi_wait.c"
#undef main
#undef close
#undef open

static void driver(int flag, int waiting)
{
    disconnected = flag, others = waiting, opens = 0, missing = 0;
}

TEST(the_wait_is_cut_short_and_the_flag_left_set)
{
    driver(0, 0); // audioserver holds the device
    long start = t_ms();
    ASSERT_EQ(skip_main(), 0);
    ASSERT_TRUE(t_ms() - start < 500); // not 2 s
    ASSERT_EQ(disconnected, 1);        // the next program does not wait
    ASSERT_EQ(opens, 2);               // the second one was at once
}

TEST(ready_already_is_one_open)
{
    driver(1, 0);
    ASSERT_EQ(skip_main(), 0);
    ASSERT_EQ(opens, 1);
    ASSERT_EQ(disconnected, 1);
}

TEST(another_program_waiting_takes_the_flag_first)
{
    driver(0, 2);
    ASSERT_EQ(skip_main(), 0);
    ASSERT_EQ(disconnected, 1);
    ASSERT_EQ(opens, 4);
}

TEST(it_always_ends)
{
    driver(0, 1000);
    long start = t_ms();
    ASSERT_EQ(skip_main(), 1);
    ASSERT_EQ(opens, MAX_ROUNDS);
    ASSERT_TRUE(t_ms() - start < 2000);
    driver(0, 0);
    missing = 1;
    ASSERT_EQ(skip_main(), 1);
}

int main(void)
{
    printf("=== skip_mi_wait ===\n");
    RUN_TEST(the_wait_is_cut_short_and_the_flag_left_set);
    RUN_TEST(ready_already_is_one_open);
    RUN_TEST(another_program_waiting_takes_the_flag_first);
    RUN_TEST(it_always_ends);
    TEST_REPORT();
    return test_failures;
}
