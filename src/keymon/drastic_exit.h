#ifndef KEYMON_DRASTIC_EXIT_H__
#define KEYMON_DRASTIC_EXIT_H__

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// DraStic is closed with its own exit keys (MENU+L1), so that it saves its
// state. They were pressed once: when DraStic did not see them, MENU did
// nothing for 30 s and a power off then closed the game without its state.
// Seen on a Mini Plus in 2 of 62 closes with high-resolution 3D.

#define DRASTIC_EXIT_POLLS 150    // 30 s, looking every 0.2 s
#define DRASTIC_EXIT_ASK_EVERY 15 // 3 s: a state is written in less than 1

// DraStic reads the position it kept only after its first pictures. Closed
// before that, it wrote the first moments of the game in its place (found by
// Guigacmt: always at 300 ms from its start, never from 700 ms with a small
// program; a large game needs longer).
#define DRASTIC_READY_MS 3000

// How long a process has been running, from its line in /proc/PID/stat and
// the one in /proc/uptime. -1 when they cannot be read.
static inline long drasticExit_ageMs(const char *stat, const char *uptime, long ticks_per_s)
{
    // The name, in parentheses, can hold spaces: the fields are counted after it
    const char *fields = strrchr(stat, ')');
    unsigned long long start;
    double up;
    if (!fields || ticks_per_s <= 0 || sscanf(uptime, "%lf", &up) != 1 ||
        sscanf(fields + 1, " %*c %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %*s %llu", &start) != 1)
        return -1;
    const double age = up * 1000 - (double)start * 1000 / ticks_per_s;
    return age < 0 ? 0 : (long)age;
}

// Waits until DraStic has read its position. `age` gives how long it has been
// running, in ms, or -1 when it ended or is not known: then there is no wait.
static inline void drasticExit_waitReady(long (*age)(void *), void (*pause)(void *), void *arg)
{
    for (int poll = 0; poll <= DRASTIC_READY_MS / 200; poll++) {
        const long ms = age(arg);
        if (ms < 0 || ms >= DRASTIC_READY_MS)
            return;
        pause(arg);
    }
}

// Presses the exit keys, and again as long as DraStic is still there.
// `running`, `ask` and `pause` (0.2 s) get `arg`. Returns true once it has
// ended, false when it is still running after 30 s.
static inline bool drasticExit_wait(bool (*running)(void *), void (*ask)(void *),
                                    void (*pause)(void *), void *arg)
{
    for (int poll = 0; poll < DRASTIC_EXIT_POLLS; poll++) {
        if (!running(arg))
            return true;
        if (poll % DRASTIC_EXIT_ASK_EVERY == 0)
            ask(arg);
        pause(arg);
    }
    return !running(arg);
}

#endif // KEYMON_DRASTIC_EXIT_H__
