#ifndef BATTERY_CHART_H__
#define BATTERY_CHART_H__

// The chart's own figures: the log's steps as a line, what is said of a
// session chosen with L1 and R1. No drawing, for the tests.

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { BC_NONE = 0,
       BC_USE,
       BC_CHARGE,
       BC_LEFT }; // the estimate

// The log holds whole percents, a staircase: each point becomes the average
// of those around it in its own stretch, as many on each side, so that both
// ends stay where they are.
static inline void bc_smooth(const float *in, const unsigned char *kind, float *out, int n, int reach)
{
    for (int from = 0; from < n;) {
        int to = from;
        while (to < n && kind[to] == kind[from])
            to++;
        for (int i = from; i < to; i++) {
            int r = i - from < to - 1 - i ? i - from : to - 1 - i;
            float sum = 0;
            r = r < reach ? r : reach;
            for (int k = i - r; k <= i + r; k++)
                sum += in[k];
            out[i] = sum / (2 * r + 1);
        }
        from = to;
    }
}

// 5025 -> "1 h 23"
static inline char *bc_time(int seconds, char *s, size_t room)
{
    if (seconds < 0)
        seconds = 0;
    snprintf(s, room, "%d h %02d", seconds / 3600, seconds % 3600 / 60);
    return s;
}

typedef struct {
    bool charge, now;
    int from, to;         // percent; over 100: not known (the Mini while it charges)
    int length;           // seconds
    int tail, tail_level; // a charge: seconds on the charger after it was at tail_level
    int sleep, drop;      // in use: seconds asleep, percent lost meanwhile
    int off_from, off_to; // a charge with the console off in between: length is what is known
} BcSession;

static inline char *bc_say(const BcSession *b, char *s, size_t room)
{
    char t[24];
    int n = snprintf(s, room, "%s%s", b->charge ? "Charge" : "In use", b->now ? " now" : "");
#define BC_ADD(...) n += (size_t)n < room ? snprintf(s + n, room - n, __VA_ARGS__) : 0
    if (b->from <= 100 && b->to <= 100)
        BC_ADD(", %d%% to %d%%", b->from, b->to);
    BC_ADD(", %s%s", bc_time(b->length, t, sizeof(t)), b->off_to > b->off_from ? " or more" : "");
    if (b->off_to > b->off_from)
        BC_ADD(", off from %d%% to %d%%", b->off_from, b->off_to);
    if (b->tail > 0)
        BC_ADD(", then %s at %d%%", bc_time(b->tail, t, sizeof(t)), b->tail_level);
    if (b->sleep > 0) {
        BC_ADD(", asleep %s", bc_time(b->sleep, t, sizeof(t)));
        if (b->drop > 0)
            BC_ADD(" (-%d%%)", b->drop);
    }
#undef BC_ADD
    return s;
}

#endif // BATTERY_CHART_H__
