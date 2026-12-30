#ifndef THEME_RUN_H__
#define THEME_RUN_H__

#include "utils/file.h"
#include "utils/str.h"

#include "utils/process.h"

// Run a script or a program of ours with the theme's folder as its argument,
// and wait for it. No shell command line: FAT allows $ and ` in a folder's
// name, and a theme called "Ca$h Money" could not be applied (Guigacmt).
// Returns the exit code, -1 when it could not be started.
static int theme_runScript(const char *script, const char *theme_path)
{
    char *argv[] = {"sh", (char *)script, (char *)theme_path, NULL};
    return process_run_wait(argv);
}

static int theme_runProgram(const char *program, const char *theme_path)
{
    char *argv[] = {(char *)program, (char *)theme_path, NULL};
    return process_run_wait(argv);
}

#endif // THEME_RUN_H__
