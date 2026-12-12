/* Exercise shared navigation without decoding, hardware or timing dependencies. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "core.h"
#include "playlist.h"

static int n = 5, starts;
int pl_count(void) { return n; }
const char *pl_path(int i) { return i >= 0 && i < n ? "track.wav" : NULL; }
void audio_play_file(const char *p, int ms, int paused)
{ assert(p && ms == 0 && !paused); starts++; }
void audio_play_transition(const char *p,int ms,int paused){audio_play_file(p,ms,paused);}
int audio_pos_ms(void) { return 6000; } /* Former restart threshold. */

static void select_track(int i, int shuffle, int repeat)
{
    S.shuffle = shuffle; S.repeat = repeat;
    current = i; core_build_shuffle();
}
int main(void)
{
    srand(7);
    select_track(3, 0, 0);
    core_skip(-1); assert(current == 2);
    core_skip(-1); core_skip(-1); assert(current == 0);
    int before = starts; core_skip(-1); assert(starts == before);
    S.repeat = 1; core_skip(-1); assert(current == 4);
    core_skip(1); assert(current == 0);

    select_track(2, 1, 0);
    unsigned seen = 1u << current;
    for (int i = 1; i < n; i++) {
        core_skip(1); assert(!(seen & (1u << current))); seen |= 1u << current;
    }
    assert(seen == 31); before = starts;
    assert(!core_track_finished()); assert(starts == before);
    core_skip(1); assert(starts == before);
    for (int i = 1; i < n; i++) core_skip(-1);
    assert(current == 2); before = starts;
    core_skip(-1); assert(starts == before);

    select_track(2, 1, 1);
    int history[15]; history[0] = current;
    for (int i = 1; i < 15; i++) {
        core_skip(1); history[i] = current; assert(history[i] != history[i-1]);
    }
    for (int i = 13; i >= 0; i--) { core_skip(-1); assert(current == history[i]); }
    for (int i = 1; i < 15; i++) { core_skip(1); assert(current == history[i]); }
    core_skip(1); int next = current; assert(next != history[14]);
    core_skip(-1); assert(current == history[14]);
    core_skip(1); assert(current == next);
    for (int i = 0; i < 50; i++) {
        int old = current; core_skip(-1); assert(current != old);
    }
    select_track(3, 1, 1); core_skip(-1); assert(current != 3);
    core_skip(1); assert(current == 3);
    core_build_shuffle(); core_shuffle_next(1); core_skip(1); assert(current == 1);
    assert(core_play_index(4, 0, 0)); core_skip(-1); assert(current != 4);
    S.repeat = 2; int old = current; assert(core_track_finished() && current == old);
    n = 1; current = 0; core_skip(-1); assert(current == 0);
    n = 0; assert(core_next_index(1) == -1);
    n = 5; current = -1; core_build_shuffle(); core_skip(1); assert(current >= 0 && current < n);
    puts("PASS previous track, finite shuffle, retained bidirectional passes, Play next, queue resize and Repeat One");
    return 0;
}
