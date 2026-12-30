#ifndef PACMAN_PM_COPY_FAILED_H__
#define PACMAN_PM_COPY_FAILED_H__

// The packages whose files could not all be copied, for the message at the
// end: with the card full nothing was said, and a package cut short counted as
// installed (Guigacmt). Five lines: with more infoPanel leaves its box for a
// whole page (dialog_mode.h).

#include <stdbool.h>
#include <stdio.h>

#define PM_COPY_NAMES 2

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
    char second[64] = "";
    if (failed->count == 2)
        snprintf(second, sizeof(second), "%s\n", failed->names[1]);
    else if (failed->count > 2)
        snprintf(second, sizeof(second), "and %d more\n", failed->count - 1);
    snprintf(out, size, "Not copied completely:\n%s\n%sFree some space on the SD card, then\nremove and install %s again.",
             failed->names[0], second, failed->count == 1 ? "it" : "them");
    return true;
}

#endif // PACMAN_PM_COPY_FAILED_H__
