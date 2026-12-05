#ifndef KIDS_DURATION_PROBE_H__
#define KIDS_DURATION_PROBE_H__

// kidui's video durations on the carousel cards, read by a KidsPlay run
// (kidsplay -kidsplay-duration) into a small cache file. Dependency-free:
// the decisions below are tested on the PC (test/test_kids_duration.c).
//
// A probe was started for every video selected without a cached duration,
// with no limit: scrolling twenty new videos started twenty KidsPlay (5 MB
// each) at once, and the carousel was redrawn four times a second while
// any was pending. A video KidsPlay could not read left an empty file, read
// as "not known yet": a new probe at every visit and redraws that never
// stopped (Veuks asked for a faster Kids Mode). Now one probe at a time,
// only for a video that stays selected DURATION_PROBE_DELAY_MS, no redraws
// while it runs, and a failure is written down ("x") so it is not probed
// again.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define DURATION_PROBE_DELAY_MS 400
#define DURATION_NONE (-1)   // no cache file: not probed yet
#define DURATION_FAILED (-2) // probed, KidsPlay could not tell

// A cache file's text: the seconds; DURATION_NONE for an empty file (older
// kidui made it when the probe started: one cut short, by a power-off,
// left it empty, so it is probed again); DURATION_FAILED for anything else
// (the "x" written after a failure).
static inline int duration_parse(const char *text)
{
    long seconds = 0;
    int digits = 0;
    if (text == NULL || *text == '\0' || *text == '\n' || *text == '\r')
        return DURATION_NONE;
    while (*text >= '0' && *text <= '9' && digits < 9) {
        seconds = seconds * 10 + (*text - '0');
        text++;
        digits++;
    }
    if (digits == 0 || (*text != '\0' && *text != '\n' && *text != '\r'))
        return DURATION_FAILED;
    return (int)seconds;
}

// Start the probe for the video waiting since `since`: none running, and
// it has stayed selected long enough (scrolling past starts nothing).
static inline bool duration_should_start(bool running, bool waiting, uint32_t since,
                                         uint32_t now)
{
    return !running && waiting && (uint32_t)(now - since) >= DURATION_PROBE_DELAY_MS;
}

// What the cache file gets once the probe has ended, from what it printed:
// the seconds, or "x" (failed). Returns the length written to out.
static inline int duration_finish(const char *printed, char *out, size_t size)
{
    int seconds = duration_parse(printed);
    if (seconds >= 0)
        return snprintf(out, size, "%d\n", seconds);
    return snprintf(out, size, "x\n");
}

#endif // KIDS_DURATION_PROBE_H__
