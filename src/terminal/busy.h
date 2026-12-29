#ifndef TERMINAL_BUSY_H__
#define TERMINAL_BUSY_H__

// A command that works on the card, a long copy, is not inactivity: keymon's
// sleep timer looks at VIDEO_PLAYING (the POWER key still suspends). One that
// only waits, top or vi left open, does not keep the console on.

#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <unistd.h>

#define BUSY_EVERY 15000      // ms between two looks
#define BUSY_SECTORS (2 * 1024) // 1 MB in that time

typedef struct {
    const char *stat, *flag;
    unsigned long long before;
    unsigned at;
    bool started, ours; // ours: the flag was made here
} Busy;

// Read and written since the start, in sectors; 0 when not known
static unsigned long long busy_sectors(const char *stat)
{
    unsigned long long in = 0, out = 0;
    FILE *f = fopen(stat, "r");
    if (!f)
        return 0;
    if (fscanf(f, "%*u %*u %llu %*u %*u %*u %llu", &in, &out) != 2)
        in = out = 0;
    fclose(f);
    return in + out;
}

static void busy_end(Busy *b)
{
    if (b->ours)
        unlink(b->flag);
    b->ours = false;
}

// now: ms; running: a command is
static void busy_look(Busy *b, unsigned now, bool running)
{
    if (b->started && now - b->at < BUSY_EVERY)
        return;
    const unsigned long long sectors = busy_sectors(b->stat), before = b->before;
    const bool first = !b->started;
    b->started = true;
    b->at = now;
    b->before = sectors;
    if (first)
        return;
    if (!running || sectors < before + BUSY_SECTORS) {
        busy_end(b);
        return;
    }
    if (b->ours || access(b->flag, F_OK) == 0)
        return;
    int fd = open(b->flag, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
    if (fd >= 0) {
        close(fd);
        b->ours = true;
    }
}

#endif // TERMINAL_BUSY_H__
