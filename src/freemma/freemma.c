// Frees the graphics memory programs left behind: it is not given back when
// they end, and the next one finds none. Only with none of them running.
//
//   freemma          the screen goes black
//   freemma --keep   its picture stays, until the next program draws
//
// Written for RedOnion in place of a program whose source was not here. It
// cleared the whole screen, which was then black until an app's first page.
#include <fcntl.h>
#include <linux/fb.h>
#include <mi_sys.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "heap.h"

int main(int argc, char *argv[])
{
    const bool keep = argc > 1 && strcmp(argv[1], "--keep") == 0;
    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;
    const int fb = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
    if (fb < 0 || ioctl(fb, FBIOGET_FSCREENINFO, &fix) || ioctl(fb, FBIOGET_VSCREENINFO, &var)) {
        perror("freemma: /dev/fb0");
        return 1;
    }

    HeapBlock dark[2];
    const uint32_t from = var.yoffset * fix.line_length;
    const int parts = heap_dark(fix.smem_len, from, from + var.yres * fix.line_length, keep, dark);
    for (int i = 0; i < parts; i++)
        MI_SYS_MemsetPa(fix.smem_start + dark[i].offset, 0, dark[i].length);
    close(fb);

    FILE *list = fopen(HEAP_LIST, "r");
    if (!list) {
        perror("freemma: " HEAP_LIST);
        return 1;
    }
    HeapBlock left[HEAP_MAX];
    uint32_t screen = 0;
    const int count = heap_left(list, left, HEAP_MAX, &screen);
    fclose(list);
    for (int i = 0; i < count; i++) {
        const int failed = MI_SYS_MMA_Free(fix.smem_start - screen + left[i].offset);
        printf("%s %08X, %u KB\n", failed ? "Not released" : "Released", (unsigned)left[i].offset, (unsigned)left[i].length / 1024);
    }
    return count < 0;
}
