#ifndef KEYMON_SPEAKER_OFF_H__
#define KEYMON_SPEAKER_OFF_H__

// Mini Flip: Wi-Fi transfers are heard as noise from the speaker (not with
// headphones in: keymon turns the speaker off then, robcodedev). A program
// with nothing to play asks for the speaker off while it downloads:
//
//     echo $$ > /tmp/speaker_off    and, when done, rm -f /tmp/speaker_off
//
// The file holds its PID: ended without removing it (closed, crashed), the
// speaker comes back by itself. Not for what runs behind a game (background
// scraping): the game has no sound then.

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <unistd.h>

#define SPEAKER_OFF_PATH "/tmp/speaker_off"

static bool speakerOff_wanted(const char *path)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL)
        return false;
    int pid = 0;
    int read = fscanf(fp, "%d", &pid);
    fclose(fp);
    if (read == EOF) // being written: at the next look
        return false;
    if (read == 1 && pid > 1 && (kill(pid, 0) == 0 || errno == EPERM))
        return true;
    remove(path);
    return false;
}

// What GPIO 44 is set to: 0 speaker off (headphones), 1 on. jack: GPIO 45,
// 0 with the headphones in.
static int speakerOff_route(int jack, bool off_wanted)
{
    return off_wanted ? 0 : jack;
}

#endif // KEYMON_SPEAKER_OFF_H__
