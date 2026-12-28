/**
 * @file test_fbmode_hold.c
 * @brief fbmode --hold, the program itself on a screen made here: the mode is
 * set back when another program (the Mini Flip's firmware) changes it.
 */

#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static struct fb_var_screeninfo screen;
static int looks, change_at, puts_done, pans_done, maps_done;
static unsigned char alpha_set[6];
static int alphas_done;

static int screen_open(const char *path, int flags)
{
    (void)path;
    (void)flags;
    return 100;
}

static int screen_close(int fd)
{
    (void)fd;
    return 0;
}

static int screen_ioctl(int fd, unsigned long request, ...)
{
    va_list list;
    va_start(list, request);
    void *arg = va_arg(list, void *);
    va_end(list);
    (void)fd;

    if (request == FBIOGET_VSCREENINFO) {
        if (++looks == change_at) { // the firmware
            screen.xres = screen.xres_virtual = 752;
            screen.yres = 560;
            screen.yres_virtual = 1120;
        }
        memcpy(arg, &screen, sizeof(screen));
    }
    else if (request == FBIOGET_FSCREENINFO) {
        struct fb_fix_screeninfo *fix = arg;
        memset(fix, 0, sizeof(*fix));
        fix->smem_len = 6291456;
        fix->line_length = screen.xres * 4;
    }
    else if (request == FBIOPUT_VSCREENINFO) {
        memcpy(&screen, arg, sizeof(screen));
        puts_done++;
    }
    else if (request == FBIOPAN_DISPLAY)
        pans_done++;
    else if (request == _IOC(_IOC_WRITE, 'F', 0x65, 6)) {
        memcpy(alpha_set, arg, 6);
        alphas_done++;
    }
    return 0;
}

static void *screen_mmap(void *a, size_t l, int p, int f, int fd, off_t o)
{
    (void)a, (void)l, (void)p, (void)f, (void)fd, (void)o;
    maps_done++;
    return MAP_FAILED;
}

#define open screen_open
#define close screen_close
#define ioctl screen_ioctl
#define mmap screen_mmap
#define main fbmode_main
#include "../src/fbmode/fbmode.c"
#undef main
#undef open
#undef close
#undef ioctl
#undef mmap

#include "onion_test.h"

static int hold(const char *ms, int firmware_at)
{
    char *argv[] = {"fbmode", "640x480", "--pages", "3", "--hold", (char *)ms, NULL};
    memset(&screen, 0, sizeof(screen));
    screen.xres = screen.xres_virtual = 640;
    screen.yres = 480;
    screen.yres_virtual = 1440;
    screen.bits_per_pixel = 32;
    looks = puts_done = pans_done = maps_done = 0;
    change_at = firmware_at;
    return fbmode_main(6, argv);
}

TEST(set_back_when_another_program_changes_it)
{
    ASSERT_EQ(hold("5000", 10), 0);
    ASSERT_EQ(puts_done, 1);
    ASSERT_EQ((int)screen.xres, 640);
    ASSERT_EQ((int)screen.yres, 480);
    ASSERT_EQ((int)screen.xres_virtual, 640);
    ASSERT_EQ((int)screen.yres_virtual, 1440);
    ASSERT_EQ(maps_done, 0); // the menu is on the screen: not cleared
}

TEST(changed_before_the_first_look)
{
    ASSERT_EQ(hold("5000", 1), 0);
    ASSERT_EQ(puts_done, 1);
    ASSERT_EQ((int)screen.xres, 640);
}

TEST(nobody_changes_it_nothing_is_done)
{
    long start = now_ms();
    ASSERT_EQ(hold("150", 0), 0);
    ASSERT_TRUE(now_ms() - start >= 150);
    ASSERT_TRUE(looks > 2);
    ASSERT_EQ(puts_done, 0);
    ASSERT_EQ(pans_done, 0);
    ASSERT_EQ(maps_done, 0);
}

TEST(opaque_changes_only_the_transparency)
{
    char *argv[] = {"fbmode", "--opaque", NULL};
    // as the firmware leaves it (robcodedev's Mini Flip, Mini+)
    const unsigned char off[6] = {0, 1, 0, 0, 0xff, 0};
    looks = puts_done = pans_done = maps_done = alphas_done = 0;
    ASSERT_EQ(fbmode_main(2, argv), 0);
    ASSERT_EQ(alphas_done, 1);
    ASSERT_EQ(memcmp(alpha_set, off, 6), 0);
    ASSERT_EQ(puts_done + pans_done + maps_done, 0);
}

int main(void)
{
    printf("\n=== fbmode --hold ===\n\n");
    RUN_TEST(set_back_when_another_program_changes_it);
    RUN_TEST(changed_before_the_first_look);
    RUN_TEST(nobody_changes_it_nothing_is_done);
    RUN_TEST(opaque_changes_only_the_transparency);
    TEST_REPORT();
    return test_failures;
}
