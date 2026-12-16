#ifndef KEYMON_BATMON_WATCH_H__
#define KEYMON_BATMON_WATCH_H__

#include <stdbool.h>

// batmon writes /tmp/percBat, which the low battery save and quit above
// reads, and shows the low battery warning. Only runtime.sh started it
// again, between one game or app and the next: gone during a long game,
// the level was stale (or missing) and the game was never saved before the
// battery ran out. keymon checks it every 15 s. Not once a shutdown has
// been ordered: the shutdown ends batmon itself. batmon leaves at once
// when another one runs (batmon/single.h), so a start that crosses
// runtime.sh's does no harm.
static inline bool batmonWatch_shouldStart(bool batmon_running, bool shutting_down)
{
    return !batmon_running && !shutting_down;
}

#endif // KEYMON_BATMON_WATCH_H__
