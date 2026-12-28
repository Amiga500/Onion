// input_wait(): a pause that ends as soon as a key comes. A FIFO is the
// input device.

#include "onion_test.h"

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

// The Look editor waits for a key and for a picture of its second process
TEST(ends_when_the_other_one_has_something)
{
    int keys = open(device, O_RDWR), other[2];
    ASSERT_TRUE(keys >= 0 && pipe(other) == 0);
    input_wait_also = other[0];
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
    from = now();
    ASSERT_FALSE(input_wait(30));
    ASSERT_TRUE(since(from) >= 29);
    close(other[0]);
    close(other[1]);
    close(keys);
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
    RUN_TEST(ends_when_the_other_one_has_something);
    unlink(device);
    TEST_REPORT();
    return test_failures;
}
