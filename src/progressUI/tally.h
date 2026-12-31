#ifndef PROGRESSUI_TALLY_H__
#define PROGRESSUI_TALLY_H__

/* progressUI's FOUND / NOT FOUND / ALREADY THERE: one outcome per item.
 *
 * The scrapers say how a game went in their own words. ScreenScraper's
 * other failures were counted nowhere: a CD image too big for a checksum,
 * "Failed to get game ID", a failed request. The game was not found, yet
 * NOT FOUND stayed at 0, "none so far" (Saturn, Daytona USA, 285 MB). And
 * one game can say more than one thing: "No match found" for its name,
 * then again for its checksum (counted twice), or "No match found" and
 * then "Scraped!" (counted as found and not found). Now each item has one
 * outcome, the last one it gave, and "@@item" starts the next.
 * SDL-free so it can be unit tested. */

#include <string.h>

typedef enum {
    PROGRESS_NONE = 0,
    PROGRESS_FOUND,
    PROGRESS_NOTFOUND,
    PROGRESS_SKIPPED
} ProgressOutcome;

typedef struct {
    int found, notfound, skipped;
    ProgressOutcome item; /* the current item's outcome, counted already */
} ProgressTally;

/* What a line of the scrapers' output says about the game, if anything */
static inline ProgressOutcome progress_lineOutcome(const char *line)
{
    static const char *const failed[] = {
        "No match found",
        "Rom is too big to make a checksum",
        "Failed to get game ID",
        "Request failed",
        "refused the request",
        "Game not looked up",
        "Download failed",
        "Picture could not be converted",
        "no media found",
        "API is currently down",
    };
    if (strstr(line, "already Scraped"))
        return PROGRESS_SKIPPED;
    if (strstr(line, "Scraped!"))
        return PROGRESS_FOUND;
    for (unsigned i = 0; i < sizeof(failed) / sizeof(failed[0]); i++)
        if (strstr(line, failed[i]))
            return PROGRESS_NOTFOUND;
    return PROGRESS_NONE;
}

static inline int *_progress_counter(ProgressTally *t, ProgressOutcome o)
{
    switch (o) {
    case PROGRESS_FOUND:
        return &t->found;
    case PROGRESS_NOTFOUND:
        return &t->notfound;
    case PROGRESS_SKIPPED:
        return &t->skipped;
    default:
        return NULL;
    }
}

/* The current item gave this outcome: it replaces the one it gave before */
static inline void progress_tallyAdd(ProgressTally *t, ProgressOutcome o)
{
    int *now = _progress_counter(t, o);
    if (now == NULL || o == t->item)
        return;
    int *before = _progress_counter(t, t->item);
    if (before != NULL)
        (*before)--;
    (*now)++;
    t->item = o;
}

/* "@@item": the next item starts with no outcome */
static inline void progress_tallyNextItem(ProgressTally *t)
{
    t->item = PROGRESS_NONE;
}

#endif // PROGRESSUI_TALLY_H__
