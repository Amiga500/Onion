#ifndef BOOT_SCREEN_VERSION_TEXT_H__
#define BOOT_SCREEN_VERSION_TEXT_H__

#include <stdio.h>
#include <stdlib.h>

#include "utils/file.h"

// The version shown on the boot and shutdown screens; empty when the file
// cannot be read. file_read() gives NULL then, and strlen(NULL) ended
// bootScreen before it drew anything (robcodedev).
static inline void bootScreen_readVersion(const char *path, char *out, size_t size)
{
    char *version = file_read(path);
    snprintf(out, size, "%s", version != NULL ? version : "");
    free(version);
}

#endif // BOOT_SCREEN_VERSION_TEXT_H__
