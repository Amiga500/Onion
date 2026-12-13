#ifndef PACMAN_PM_LOG_H__
#define PACMAN_PM_LOG_H__

// Package Manager's steps in install.log while the installer updates the
// packages (--auto_update: its output is the log). Each line is written to
// the card at once: an update that hangs here and is ended by pulling the
// battery still shows the step and the package it was on (POGMAN, 4.6.0:
// stopped on "Finishing up" twice, and the log could not say where).

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

// system()'s result as a shell shows it: the exit code, 128 + the signal
// that ended the command, -1 when it could not run.
static inline int pm_exitCode(int status)
{
    if (status == -1)
        return -1;
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return -1;
}

// "[seconds since power-on] packageManager: <text>" on fd, then fsync.
// uptime_path: /proc/uptime (a file in the tests); the seconds are left
// empty when it can't be read.
static void pm_logTo(int fd, const char *uptime_path, const char *format, ...)
{
    char uptime[32] = "";
    FILE *fp = fopen(uptime_path, "r");
    if (fp != NULL) {
        if (fscanf(fp, "%31s", uptime) != 1)
            uptime[0] = '\0';
        fclose(fp);
    }

    char line[512];
    int n = snprintf(line, sizeof(line), "[%s] packageManager: ", uptime);
    if (n < 0 || n >= (int)sizeof(line))
        return;
    va_list args;
    va_start(args, format);
    int m = vsnprintf(line + n, sizeof(line) - n - 1, format, args);
    va_end(args);
    if (m < 0)
        return;
    n += m < (int)(sizeof(line) - n - 1) ? m : (int)(sizeof(line) - n - 2);
    line[n++] = '\n';

    fflush(stdout); // what printf() left in the buffer goes first
    if (write(fd, line, n) == n)
        fsync(fd);
}

#define pm_log(...) pm_logTo(STDOUT_FILENO, "/proc/uptime", __VA_ARGS__)

#endif // PACMAN_PM_LOG_H__
