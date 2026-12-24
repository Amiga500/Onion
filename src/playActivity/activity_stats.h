#ifndef ACTIVITY_STATS_H__
#define ACTIVITY_STATS_H__

#include <stdbool.h>
#include <string.h>

// The numbers of one game from its rows, in the order they were written.
// A play is a start and the resumed rows after it (issue #340: a pause in
// the GameSwitcher or a sleep closes the row and opens another). One under
// a minute is a game opened by mistake or to look at it: its time counts,
// the play does not.
#define ACTIVITY_PLAY_MIN_S 60
#define ACTIVITY_RECENT_PLAYS 12

typedef struct ActivityStats {
    int plays;
    int plays_time;                    // of the counted plays only
    int longest;                       // s; 0: not known
    int last;                          // s; 0: not known
    int recent[ACTIVITY_RECENT_PLAYS]; // s, the newest last
    int recent_count;
    int _current; // the play being added up
    bool _open;
} ActivityStats;

static void activityStats_end(ActivityStats *s)
{
    if (s->_open && s->_current >= ACTIVITY_PLAY_MIN_S) {
        s->plays++;
        s->plays_time += s->_current;
        if (s->_current > s->longest)
            s->longest = s->_current;
        s->last = s->_current;
        if (s->recent_count == ACTIVITY_RECENT_PLAYS) {
            memmove(s->recent, s->recent + 1, sizeof(int) * (ACTIVITY_RECENT_PLAYS - 1));
            s->recent_count--;
        }
        s->recent[s->recent_count++] = s->_current;
    }
    s->_open = false;
    s->_current = 0;
}

// imported: the total of a game from the old format (created_at 0), many
// plays in one row. One play, as it always counted, but no length of a play.
static void activityStats_add(ActivityStats *s, int play_time, bool resumed, bool imported)
{
    if (!resumed || imported)
        activityStats_end(s);
    if (play_time < 0)
        return;
    if (imported) {
        s->plays++;
        s->plays_time += play_time;
        return;
    }
    s->_open = true;
    s->_current += play_time;
}

#endif // ACTIVITY_STATS_H__
