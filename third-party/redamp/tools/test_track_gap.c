/* Natural advancement, nonblocking delay, cancellation and shuffle prediction. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"
#include "playlist.h"
static int n=4, starts, state=A_STOPPED, was_paused, mixed;
static unsigned rev;
int pl_count(void){return n;}
unsigned pl_structure_revision(void){return rev;}
const char *pl_path(int i){static const char *names[]={"a.mp3","b.mp3","c.mp3","d.mp3"};return i>=0&&i<n?(mixed&&i==1?"http://station":mixed&&i==2?"unsupported.m4a":names[i]):NULL;}
int audio_state(void){return state;}
void audio_set_paused(int p){state=p?A_PAUSED:A_PLAYING;}
static int local_only(const char *p){return !strstr(p,"://")&&!strstr(p,".m4a");}
void audio_play_file(const char *p,int ms,int paused){assert(p&&!ms&&(!mixed||local_only(p)));starts++;was_paused=paused;state=paused?A_PAUSED:A_PLAYING;}
void audio_play_transition(const char *p,int ms,int paused){audio_play_file(p,ms,paused);}
static void setup(int i,int repeat,int shuffle,int gap){core_gap_cancel();current=i;S.repeat=repeat;S.shuffle=shuffle;S.track_pause_ms=gap*1000;state=A_STOPPED;core_build_shuffle();}
int main(void){
    srand(9);
    setup(0,0,0,0);assert(core_finish_at(100)==1&&current==1&&!core_gap_due());
    setup(0,0,0,3);int before=starts;
    assert(core_finish_at(100)==2&&current==0&&core_gap_due()==103);
    assert(!core_gap_poll(102.99)&&starts==before);
    assert(core_gap_poll(103)==1&&current==1&&!core_gap_due()&&starts==before+1);
    assert(!core_gap_poll(104));
    setup(3,0,0,3);before=starts;assert(!core_finish_at(100)&&!core_gap_due()&&starts==before);
    setup(3,1,0,3);assert(core_finish_at(100)==2);assert(core_gap_poll(103)==1&&current==0);
    setup(1,2,0,1);assert(core_finish_at(100)==2);assert(core_gap_poll(101)==1&&current==1);
    setup(1,0,0,10);assert(core_finish_at(100)==2);core_skip(1);assert(current==2&&!core_gap_due());
    setup(1,0,0,10);assert(core_finish_at(100)==2);core_toggle_pause();assert(current==2&&was_paused&&!core_gap_due());
    core_toggle_pause();assert(state==A_PLAYING);
    setup(1,0,0,3);assert(core_finish_at(100)==2);rev++;before=starts;assert(core_gap_poll(100.1)==-1&&starts==before);
    setup(1,0,0,3);assert(core_finish_at(100)==2);S.track_pause_ms=0;assert(core_gap_poll(101)==1&&current==2);
    setup(0,1,1,3);
    /* Peek predicts the very same next track, including a new Repeat All pass,
       without altering current or consuming shuffle history. */
    for(int i=0;i<30;i++){
        int old=current,k=core_peek_next();assert(k>=0&&k!=old);
        assert(core_peek_next()==k&&current==old);
        state=A_STOPPED;assert(core_finish_at(100)==2&&current==old);
        assert(core_gap_poll(103)==1&&current==k);
        core_skip(-1);assert(current==old);core_skip(1);assert(current==k);
    }
    for(int i=0;i<TRACK_PAUSE_COUNT;i++){
        int ms=track_pause_steps[i];assert(core_track_pause_index(ms)==i);
        setup(0,0,0,0);S.track_pause_ms=ms;
        if(!ms){assert(core_finish_at(100)==1&&current==1);continue;}
        assert(core_finish_at(100)==2&&current==0);
        double due=100+ms/1000.0;assert(core_gap_due()==due);
        assert(!core_gap_poll(due-0.001)&&current==0);
        assert(core_gap_poll(due)==1&&current==1);
    }
    mixed=1;core_set_track_filter(local_only);
    setup(0,0,0,0);assert(!core_play_index(1,0,0));assert(core_finish_at(100)==1&&current==3);
    setup(0,0,0,3);assert(core_finish_at(100)==2);assert(core_gap_poll(103)==1&&current==3);
    setup(3,0,0,0);core_skip(-1);assert(current==0);
    setup(3,0,0,0);assert(!core_finish_at(100));
    setup(0,1,1,0);for(int i=0;i<30;i++){core_skip(1);assert(current==0||current==3);}
    core_set_track_filter(NULL);mixed=0;
    puts("PASS service eligibility for mixed queues");
    puts("PASS all 13 delay steps including fractional deadlines");
    puts("PASS automatic delay, no delay on skips, pause/resume, queue change, shuffle peek and repeat");
    return 0;
}
