/**
 * @file test_sdl_keymaps.c
 * @brief The keyboard tables SDL_Init may read (utils/sdl_keymaps.h): only
 * the first reaches the kernel; every other call goes on as it is.
 */

#include <fcntl.h>
#include <linux/kd.h>
#include <linux/keyboard.h>
#include <stddef.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define PLATFORM_MIYOOMINI
#include "../src/common/utils/sdl_keymaps.h"
#include "onion_test.h"

// 0 when the call answers; its errno otherwise
static int ask(int fd, int table, int key)
{
    struct kbentry entry = {(unsigned char)table, (unsigned char)key, 0};
    errno = 0;
    return ioctl(fd, KDGKBENT, &entry) == 0 ? 0 : errno;
}

TEST(only_the_first_table_is_asked_for)
{
    // not a keyboard: a call that reaches the kernel says so (ENOTTY)
    int fd = open("/dev/null", O_RDONLY);
    ASSERT_TRUE(fd >= 0);
    for (int key = 0; key < 256; key++)
        ASSERT_EQ(ask(fd, 0, key), ENOTTY);
    for (int table = 1; table < 256; table++)
        for (int key = 0; key < 256; key += 51)
            ASSERT_EQ(ask(fd, table, key), EINVAL);
    close(fd);
}

TEST(the_numbers_are_the_kernels)
{
    ASSERT_EQ(SDL_KEYMAPS_KDGKBENT, KDGKBENT);
    ASSERT_EQ((int)offsetof(struct kbentry, kb_table), 0);
    ASSERT_EQ((int)sizeof(((struct kbentry *)0)->kb_table), 1);
}

TEST(the_other_calls_go_on)
{
    int ends[2], waiting = -1;
    ASSERT_EQ(pipe(ends), 0);
    ASSERT_EQ((int)write(ends[1], "onion", 5), 5);
    ASSERT_EQ(ioctl(ends[0], FIONREAD, &waiting), 0);
    ASSERT_EQ(waiting, 5);
    close(ends[0]);
    close(ends[1]);
    errno = 0;
    ASSERT_EQ(ioctl(-1, FIONREAD, &waiting), -1);
    ASSERT_EQ(errno, EBADF);
}

int main(void)
{
    printf("\n=== SDL's keyboard tables ===\n\n");
    RUN_TEST(only_the_first_table_is_asked_for);
    RUN_TEST(the_numbers_are_the_kernels);
    RUN_TEST(the_other_calls_go_on);
    TEST_REPORT();
    return test_failures;
}
