#ifndef KEYMON_VOLUME_RECHECK_H__
#define KEYMON_VOLUME_RECHECK_H__

// The volume keymon sets when it starts can be lost: audioserver, started in
// the background at boot, may turn the audio output on, at its own volume,
// just after. A Mini Flip was at full volume after one start (robcodedev).
// So it is set again 1, 2 and 4 s later: setVolumeRaw() reads the volume
// first and does nothing when it is right.

#include <stdint.h>

#define VOLUME_RECHECKS 3

typedef struct {
    uint32_t start_ms;
    int done; // checks made
} VolumeRecheck;

static const uint32_t volumeRecheck_after_ms[VOLUME_RECHECKS] = {1000, 2000, 4000};

// Milliseconds to the next check, 0 when it is due, -1 when all are made
static int volumeRecheck_waitMs(const VolumeRecheck *check, uint32_t now_ms)
{
    if (check->done >= VOLUME_RECHECKS)
        return -1;
    uint32_t elapsed = now_ms - check->start_ms;
    uint32_t due = volumeRecheck_after_ms[check->done];
    return elapsed >= due ? 0 : (int)(due - elapsed);
}

#endif // KEYMON_VOLUME_RECHECK_H__
