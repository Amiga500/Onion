#ifndef PACMAN_PM_COPY_FAILED_H__
#define PACMAN_PM_COPY_FAILED_H__

// The packages whose files could not all be copied, for the message at the
// end: with the card full nothing was said, and a package cut short counted as
// installed (Guigacmt).

#include <stdbool.h>
#include <stdio.h>

#define PM_COPY_NAMES 3

typedef struct {
    int count;
    char names[PM_COPY_NAMES][48];
} PmCopyFailed;

static void pm_copyFailed_add(PmCopyFailed *failed, const char *name)
{
    if (failed->count < PM_COPY_NAMES)
        snprintf(failed->names[failed->count], sizeof(failed->names[0]), "%s", name);
    failed->count++;
}

// False when every package was copied
static bool pm_copyFailed_message(const PmCopyFailed *failed, char *out, size_t size)
{
    if (failed->count == 0)
        return false;
    size_t used = 0;
#define PM_COPY_PUT(...)                                              \
    do {                                                              \
        int n = snprintf(out + used, size - used, __VA_ARGS__);       \
        used = n < 0 || (size_t)n >= size - used ? size - 1 : used + n; \
    } while (0)
    PM_COPY_PUT("Not copied completely:\n");
    for (int i = 0; i < failed->count && i < PM_COPY_NAMES; i++)
        PM_COPY_PUT("%s\n", failed->names[i]);
    if (failed->count > PM_COPY_NAMES)
        PM_COPY_PUT("and %d more\n", failed->count - PM_COPY_NAMES);
    PM_COPY_PUT(" \nThe SD card may be full. Free some\nspace, then remove and install %s again.",
                failed->count == 1 ? "it" : "them");
#undef PM_COPY_PUT
    return true;
}

#endif // PACMAN_PM_COPY_FAILED_H__
