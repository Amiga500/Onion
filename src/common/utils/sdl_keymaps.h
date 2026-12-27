#ifndef UTILS_SDL_KEYMAPS_H__
#define UTILS_SDL_KEYMAPS_H__

// SDL_Init reads the console's 256 keyboard tables, 65,536 calls one key at
// a time: 66 to 97 ms at every start on a Mini+ (found by robcodedev). The
// buttons come from the first table only; the others say which character is
// typed with Shift, Ctrl and Alt held on a real keyboard. This ioctl is found
// before the C library's: it refuses those 255 without asking the kernel
// (SDL then leaves the table empty) and passes on all the rest, also to
// libpadsp.so when it is preloaded.
//
// For a program that calls SDL_Init(SDL_INIT_VIDEO), in one source file only.

// (__arm__: AudioTune has its own Makefile)
#if defined(PLATFORM_MIYOOMINI) || defined(__arm__)

#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>

// KDGKBENT and struct kbentry's first byte, kb_table: <linux/keyboard.h> has
// names that our programs and <sys/wait.h> use too (K_..., P_ALL).
#define SDL_KEYMAPS_KDGKBENT 0x4B46

#ifndef RTLD_NEXT
#define RTLD_NEXT ((void *)-1l)
#endif

int ioctl(int fd, unsigned long request, ...)
{
    static int (*next)(int, unsigned long, ...);
    va_list list;
    va_start(list, request);
    void *argument = va_arg(list, void *);
    va_end(list);

    if (request == SDL_KEYMAPS_KDGKBENT && *(const unsigned char *)argument != 0) {
        errno = EINVAL;
        return -1;
    }
    if (!next && !(next = (int (*)(int, unsigned long, ...))dlsym(RTLD_NEXT, "ioctl"))) {
        errno = ENOSYS;
        return -1;
    }
    return next(fd, request, argument);
}

#endif // PLATFORM_MIYOOMINI

#endif // UTILS_SDL_KEYMAPS_H__
