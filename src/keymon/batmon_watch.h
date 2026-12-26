#ifndef KEYMON_BATMON_WATCH_H__
#define KEYMON_BATMON_WATCH_H__

#include <stdbool.h>
#include <string.h>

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

// Standby stops the processes the user's programs started: those whose
// parent is above 2 (suspend). The batmon started again above is detached,
// its parent is init: it stayed awake in standby, reading the battery
// every 15 s, writing its log and counting standby as use. Stopped too, and
// so is audioserver, started by runtime.sh in the background (or by an app):
// it takes 5% of a processor also with nothing to play.
// comm as /proc/<pid>/stat gives it, "(name)".
static inline bool batmonWatch_stopInStandby(int ppid, const char *comm)
{
    return ppid > 2 || strcmp(comm, "(batmon)") == 0 || strcmp(comm, "(audioserver)") == 0;
}

#endif // KEYMON_BATMON_WATCH_H__
