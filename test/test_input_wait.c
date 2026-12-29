// input_wait(): a pause that ends as soon as a key comes. A FIFO is the
// input device.

#include "onion_test.h"

#include <signal.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>

static char device[] = "/tmp/onion_input_XXXXXX";
#define INPUT_WAIT_DEVICE device
#include "utils/input_wait.h"

static int since(struct timespec from)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - from.tv_sec) * 1000 + (t.tv_nsec - from.tv_nsec) / 1000000;
}

static struct timespec now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t;
}

TEST(no_device_is_a_plain_pause)
{
    pid_t child = fork(); // the device is opened once in a program
    if (child == 0) {
        strcpy(device, "/nowhere");
        struct timespec from = now();
        bool came = input_wait(30);
        _exit(came || since(from) < 29);
    }
    int status = 1;
    waitpid(child, &status, 0);
    ASSERT_EQ(status, 0);
}

TEST(ends_when_a_key_comes)
{
    int keys = open(device, O_RDWR);
    ASSERT_TRUE(keys >= 0);
    struct timespec from = now();
    ASSERT_FALSE(input_wait(30));
    ASSERT_TRUE(since(from) >= 29);

    pid_t child = fork();
    if (child == 0) {
        usleep(20000);
        _exit(write(keys, "key", 3) != 3);
    }
    from = now();
    ASSERT_TRUE(input_wait(10000));
    ASSERT_TRUE(since(from) < 5000);
    waitpid(child, NULL, 0);

    // The loop's own pause after updateKeystate()'s: not waited, once
    from = now();
    ASSERT_TRUE(input_wait(10000));
    ASSERT_TRUE(since(from) < 5000);
    ASSERT_FALSE(input_wait(10)); // and what came was taken off the device
    close(keys);
}

// SDL may have the key later than the descriptor here: no long pause for a
// second after one, whatever is asked (robcodedev)
TEST(short_pauses_after_a_key)
{
    int keys = open(device, O_RDWR);
    ASSERT_TRUE(keys >= 0);
    ASSERT_EQ(write(keys, "key", 3), 3);
    ASSERT_TRUE(input_wait(3000));
    ASSERT_TRUE(input_wait(3000));
    struct timespec from = now();
    ASSERT_FALSE(input_wait(3000));
    ASSERT_FALSE(input_wait(-1));
    ASSERT_TRUE(since(from) >= 2 * INPUT_WAIT_SHORT_MS - 2 && since(from) < 900);
    input_last.tv_sec -= 2; // long ago: as asked again
    from = now();
    ASSERT_FALSE(input_wait(60));
    ASSERT_TRUE(since(from) >= 59);
    close(keys);
}

static void nothing(int sig) { (void)sig; }

// A program told to close does it at once, not after one more pause
TEST(ends_when_a_signal_comes)
{
    int keys = open(device, O_RDWR);
    ASSERT_TRUE(keys >= 0);
    struct sigaction act = {.sa_handler = nothing};
    sigaction(SIGALRM, &act, NULL);
    ualarm(20000, 0);
    struct timespec from = now();
    ASSERT_FALSE(input_wait(3000));
    ASSERT_TRUE(since(from) < 1500);
    close(keys);
}

// The Look editor waits for a key and for a picture of its second process
TEST(ends_when_the_other_one_has_something)
{
    int keys = open(device, O_RDWR), other[2];
    ASSERT_TRUE(keys >= 0 && pipe(other) == 0);
    input_wait_also = other[0];
    input_last.tv_sec = 0; // the keys of the tests before
    struct timespec from = now();
    ASSERT_FALSE(input_wait(30));
    ASSERT_TRUE(since(from) >= 29);
    ASSERT_FALSE(input_other);

    ASSERT_EQ(write(other[1], "p", 1), 1);
    from = now();
    ASSERT_FALSE(input_wait(10000)); // no key came
    ASSERT_TRUE(since(from) < 5000);
    ASSERT_TRUE(input_other);
    char c = 0;
    ASSERT_EQ(read(other[0], &c, 1), 1); // left there for who reads it
    ASSERT_EQ(c, 'p');

    // both at once: the key is not lost
    ASSERT_EQ(write(other[1], "p", 1), 1);
    ASSERT_EQ(write(keys, "key", 3), 3);
    ASSERT_TRUE(input_wait(10000));
    ASSERT_TRUE(input_other);
    ASSERT_TRUE(input_wait(10)); // the pause after a key ends too, as before

    input_wait_also = -1; // not asked for any more
    input_last.tv_sec = 0;
    from = now();
    ASSERT_FALSE(input_wait(30));
    ASSERT_TRUE(since(from) >= 29);
    close(other[0]);
    close(other[1]);
    close(keys);
}

static int pieces;

static bool one_piece(void)
{
    return pieces > 0 && pieces-- > 0;
}

// File Explorer reads the numbers of its rows between two keys. A key let go
// while the folder opened made it wait for the next one, without them.
TEST(work_goes_on_after_a_key_let_go)
{
    int keys = open(device, O_RDWR);
    ASSERT_TRUE(keys >= 0);
    ASSERT_FALSE(input_wait(0));
    ASSERT_EQ(write(keys, "up", 2), 2);
    pieces = 5;
    ASSERT_EQ(input_wait_work(one_piece, 1000), WORK_INPUT); // look for a key
    ASSERT_EQ(pieces, 5);
    int turns = 0;
    while (input_wait_work(one_piece, 1000) == WORK_INPUT && turns < 5)
        turns++;
    ASSERT_TRUE(turns < 5);
    ASSERT_EQ(pieces, 0);
    ASSERT_EQ(input_wait_work(one_piece, 1000), WORK_DONE);
    close(keys);
}

TEST(work_is_left_when_its_time_is_over)
{
    pieces = 1000000000;
    struct timespec from = now();
    ASSERT_EQ(input_wait_work(one_piece, 20), WORK_MORE);
    ASSERT_TRUE(since(from) >= 19 && since(from) < 5000);
    ASSERT_TRUE(pieces > 0);
}

TEST(file_explorer_waits_only_with_nothing_left)
{
    static char text[1 << 18];
    FILE *fp = fopen("../src/fileExplorer/main.c", "r");
    ASSERT_NOT_NULL(fp);
    if (!fp)
        return;
    ASSERT_GT(fread(text, 1, sizeof(text) - 1, fp), 0);
    fclose(fp);
    ASSERT_NOT_NULL(strstr(text, "input_wait_work(read_one, 60);\n"
                                 "            draw = work_state == WORK_MORE;\n"
                                 "            if (work_state != WORK_DONE)\n"
                                 "                continue;\n"
                                 "            k = wait_key(-1);\n"));
}

int main(void)
{
    int fd = mkstemp(device);
    if (fd < 0)
        return 1;
    close(fd);
    unlink(device);
    if (mkfifo(device, 0600) != 0)
        return 1;
    RUN_TEST(no_device_is_a_plain_pause);
    RUN_TEST(ends_when_a_key_comes);
    RUN_TEST(short_pauses_after_a_key);
    RUN_TEST(ends_when_a_signal_comes);
    RUN_TEST(ends_when_the_other_one_has_something);
    RUN_TEST(work_goes_on_after_a_key_let_go);
    RUN_TEST(work_is_left_when_its_time_is_over);
    RUN_TEST(file_explorer_waits_only_with_nothing_left);
    unlink(device);
    TEST_REPORT();
    return test_failures;
}
