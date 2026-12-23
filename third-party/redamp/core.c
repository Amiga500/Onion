// Shared by the player screen and the background service: settings and
// playlist navigation (shuffle, repeat, next/previous).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "core.h"
#include "audio.h"
#include "playlist.h"

settings S = { .volume = 80, .play_standby = 1, .vis_mode = 1, .skin_smooth = 0, .list_size = 1, .cover_player = 1, .cover_library = 1, .game_mix_volume = 70, .cur_index = -1, .auto_update_library = 1 };
char app_dir[512], data_dir[512], root_dir[512];
int current = -1;
static int (*track_allowed)(const char *);
void core_set_track_filter(int (*fn)(const char *)){track_allowed=fn;}
static int allowed(int i){const char *p=pl_path(i);return p&&(!track_allowed||track_allowed(p));}
const int track_pause_steps[TRACK_PAUSE_COUNT]={0,250,500,750,1000,1500,2000,2500,3000,4000,5000,7500,10000};
int core_track_pause_index(int ms){
    for(int i=1;i<TRACK_PAUSE_COUNT;i++)if(track_pause_steps[i]==ms)return i;
    return 0;
}
static int parse_track_pause(const char *v,int legacy){
    char *end;errno=0;long n=strtol(v,&end,10);
    if(errno||end==v||*end||n<0||n>10000)return 0;
    if(legacy){
        if(n!=1&&n!=2&&n!=3&&n!=5&&n!=10)return 0;
        n*=1000;
    }
    return track_pause_steps[core_track_pause_index((int)n)];
}
/* Three shuffle passes, with a cursor independent of the queue index. */
#define SHUFFLE_PASSES 3
static settings saved_settings;
static int saved_valid;
static unsigned long saved_writes;
unsigned long settings_write_count(void){return saved_writes;}
static int *shuffle_order, shuffle_n, shuffle_len, shuffle_pos;
static int *next_pass, next_pass_n, next_pass_from;
static double gap_due;
static int gap_track;
static unsigned gap_revision;
double core_gap_due(void){return gap_due;}
void core_gap_cancel(void){gap_due=0;}
static void discard_next_pass(void){free(next_pass);next_pass=NULL;next_pass_n=0;}

void path_join(char *out, int n, const char *a, const char *b) { snprintf(out, n, "%s/%s", a, b); }

/* Only match files created by RedAmp's atomic writers. Preserve the existing
 * one-hour grace period, particularly when the background service may be live.
 * Do not follow symlinks or recursively clean user media. */
static int owned_temp_name(const char *name,int playlists)
{
    size_t n=strlen(name);
    if(n<=11||memcmp(name+n-11,".tmp.",5))return 0;
    for(const char *p=name+n-6;*p;p++)
        if(!((*p>='0'&&*p<='9')||(*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')))return 0;
    size_t base=n-11;
    if(playlists)return base>4&&name[0]!='.'&&!memcmp(name+base-4,".m3u",4);
    static const char *const files[]={"settings.ini","playlist.m3u","favorites.m3u","libpadsp_onion.so","library-cache-v6.bin","library-cache-v7.bin","library-cache-v7.bin.partial","art-validation-v1.bin"};
    for(unsigned i=0;i<sizeof files/sizeof files[0];i++)
        if(base==strlen(files[i])&&!memcmp(name,files[i],base))return 1;
    return 0;
}
static void clean_stale_temps(const char *dir,int playlists)
{
    int fd=open(dir,O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0)return;
    DIR *d=fdopendir(fd);
    if(!d){close(fd);return;}
    time_t t=time(NULL);
    struct dirent *ent;
    while((ent=readdir(d))){
        if(!owned_temp_name(ent->d_name,playlists))continue;
        struct stat st;
        if(fstatat(dirfd(d),ent->d_name,&st,AT_SYMLINK_NOFOLLOW)==0&&
           S_ISREG(st.st_mode)&&t>st.st_mtime&&difftime(t,st.st_mtime)>3600)
            (void)unlinkat(dirfd(d),ent->d_name,0);
    }
    closedir(d);
}
static void clean_stale_data(void)
{
    char path[1024];
    clean_stale_temps(data_dir,0);
    path_join(path,sizeof path,data_dir,"playlists");
    clean_stale_temps(path,1);
}

void settings_load(void)
{
    S.insecure_https = 0;
    S.play_standby = 1;
    S.performance_cpu = S.audio_diagnostics = S.battery_cpu = S.auto_screen_off = 0;
    S.scrobble_logging=0;
    S.ram_cache=1;S.auto_update_library=1;S.track_pause_ms=0;core_gap_cancel();
    saved_valid=0;
    clean_stale_data();
    char p[1024];
    path_join(p, sizeof p, data_dir, "settings.ini");
    FILE *f = fopen(p, "r");
    if (!f) return;
    char line[1200];int have_pause_ms=0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "volume")) S.volume = atoi(v);
        else if (!strcmp(k, "balance")) S.balance = atoi(v);
        else if (!strcmp(k, "eq_on")) S.eq_on = atoi(v);
        else if (!strcmp(k, "eq_pre")) S.eq_pre = (float)atof(v);
        else if (!strcmp(k, "eq")) {
            const char *p2 = v;
            for (int i = 0; i < EQ_BANDS && *p2; i++) {
                S.eq[i] = strtof(p2, (char **)&p2);
                while (*p2 == ',' || *p2 == ' ') p2++;
            }
        }
        else if (!strcmp(k, "eq_preset")) snprintf(S.eq_preset, sizeof S.eq_preset, "%s", v);
        else if (!strcmp(k, "shuffle")) S.shuffle = atoi(v);
        else if (!strcmp(k, "repeat")) S.repeat = atoi(v);
        else if (!strcmp(k, "scrobble_logging")) S.scrobble_logging = !strcmp(v,"1");
        else if (!strcmp(k, "track_pause_ms")) {S.track_pause_ms=parse_track_pause(v,0);have_pause_ms=1;}
        else if (!strcmp(k, "track_pause")&&!have_pause_ms) S.track_pause_ms=parse_track_pause(v,1);
        else if (!strcmp(k, "vis_mode")) S.vis_mode = atoi(v);
        else if (!strcmp(k, "vis_preset")) S.vis_preset = atoi(v);
        else if (!strcmp(k, "remaining")) S.remaining = atoi(v);
        else if (!strcmp(k, "skin_smooth")) S.skin_smooth = atoi(v);
        else if (!strcmp(k, "list_text_size")) S.list_size = atoi(v);
        else if (!strcmp(k, "performance_cpu")) S.performance_cpu = !strcmp(v,"1");
        else if (!strcmp(k, "battery_cpu")) S.battery_cpu = !strcmp(v,"1");
        else if (!strcmp(k, "auto_update_library")) S.auto_update_library = strcmp(v,"0")!=0;
        else if (!strcmp(k, "ram_cache")) S.ram_cache = strcmp(v,"0")!=0;
        else if (!strcmp(k, "auto_screen_off")) S.auto_screen_off = atoi(v);
        else if (!strcmp(k, "audio_diagnostics")) S.audio_diagnostics = !strcmp(v,"1");
        else if (!strcmp(k, "play_standby")) S.play_standby = strcmp(v,"0") != 0;
        else if (!strcmp(k, "insecure_https")) S.insecure_https = !strcmp(v,"1");
        else if (!strcmp(k, "cover_fetch")) S.cover_fetch = atoi(v);
        else if (!strcmp(k, "cover_save_to_folder")) S.cover_save_to_folder = atoi(v);
        else if (!strcmp(k, "cover_player")) S.cover_player = atoi(v);
        else if (!strcmp(k, "cover_library")) S.cover_library = atoi(v);
        else if (!strcmp(k, "playlist_expanded")) S.playlist_expanded = atoi(v);
        else if (!strcmp(k, "destination")) S.destination = atoi(v);
        else if (!strcmp(k, "classic_player")) S.classic_player = atoi(v);
        else if (!strcmp(k, "last_view")) S.last_view = atoi(v);
        else if (!strcmp(k, "skin")) snprintf(S.skin, sizeof S.skin, "%s", v);
        else if (!strcmp(k, "last_dir")) snprintf(S.last_dir, sizeof S.last_dir, "%s", v);
        else if (!strcmp(k, "cur_index")) S.cur_index = atoi(v);
        else if (!strcmp(k, "cur_pos_ms")) S.cur_pos_ms = atoi(v);
        else if (!strcmp(k, "game_music")) S.game_music = atoi(v);
        else if (!strcmp(k, "game_mix_volume")) S.game_mix_volume = atoi(v);
        else if (!strcmp(k, "game_hotkeys")) S.game_hotkeys = atoi(v);
        else if (!strcmp(k, "resume_playing")) S.resume_playing = atoi(v);
    }
    fclose(f);
    // A damaged settings file must never drive the audio engine with wild
    // volumes, NaNs, or out-of-range visualizer indices.
    if (S.volume < 0) S.volume = 0;
    if (S.volume > 100) S.volume = 100;
    if (S.balance < -100) S.balance = -100;
    if (S.balance > 100) S.balance = 100;
    S.eq_on = !!S.eq_on;
    if (!isfinite(S.eq_pre)) S.eq_pre = 0;
    if (S.eq_pre < -12) S.eq_pre = -12;
    if (S.eq_pre > 12) S.eq_pre = 12;
    for (int i = 0; i < EQ_BANDS; i++) {
        if (!isfinite(S.eq[i])) S.eq[i] = 0;
        if (S.eq[i] < -12) S.eq[i] = -12;
        if (S.eq[i] > 12) S.eq[i] = 12;
    }
    S.shuffle = !!S.shuffle;
    if (S.repeat < 0 || S.repeat > 2) S.repeat = 0;
    S.track_pause_ms=track_pause_steps[core_track_pause_index(S.track_pause_ms)];
    if (S.vis_mode < 0 || S.vis_mode > 2) S.vis_mode = 1;
    if (S.vis_preset < 0 || S.vis_preset >= 5) S.vis_preset = 0;
    S.remaining = !!S.remaining;
    S.skin_smooth = !!S.skin_smooth;
    if (S.list_size < 0 || S.list_size > 2) S.list_size = 1;
    S.cover_fetch = !!S.cover_fetch;
    S.cover_save_to_folder = !!S.cover_save_to_folder;
    S.cover_player = !!S.cover_player;
    S.cover_library = !!S.cover_library;
    S.playlist_expanded = !!S.playlist_expanded;
    S.last_view = !!S.last_view;
    if(S.destination<0||S.destination>3)S.destination=0;
    S.classic_player=!!S.classic_player;
    S.game_music = !!S.game_music;
    if (S.game_mix_volume < 0) S.game_mix_volume = 0;
    if (S.game_mix_volume > 100) S.game_mix_volume = 100;
    S.game_hotkeys = !!S.game_hotkeys;
    // RedAmp requires a separate consent marker: a copied/stale INI cannot
    // enable shared-system-library replacement by itself.
    char consent[1024];
    path_join(consent, sizeof consent, data_dir, "game_music.consent");
    if (access(consent, F_OK) != 0) S.game_music = 0;
    S.resume_playing = !!S.resume_playing;
    if(S.performance_cpu)S.battery_cpu=0;
    if(S.auto_screen_off!=30&&S.auto_screen_off!=60&&S.auto_screen_off!=180&&S.auto_screen_off!=300&&S.auto_screen_off!=600)S.auto_screen_off=0;
    if (S.cur_index < -1) S.cur_index = -1;
    if (S.cur_pos_ms < 0) S.cur_pos_ms = 0;
}

/* Save atomically, and do not replace a known-good INI after an SD write
 * error. mkstemp avoids competing writers reusing the same .tmp name. */
void settings_save(void)
{
    if(saved_valid&&!memcmp(&saved_settings,&S,sizeof S))return;
    char p[1024], tmp[1100];
    path_join(p, sizeof p, data_dir, "settings.ini");
    if (snprintf(tmp, sizeof tmp, "%s.tmp.XXXXXX", p) >= (int)sizeof tmp) return;
    int fd = mkstemp(tmp);
    if (fd < 0) { perror("[settings] mkstemp"); return; }
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); unlink(tmp); return; }
    int ok = fprintf(f, "volume=%d\nbalance=%d\neq_on=%d\neq_pre=%.1f\neq=", S.volume, S.balance, S.eq_on, S.eq_pre) >= 0;
    for (int i = 0; i < EQ_BANDS; i++)
        if (fprintf(f, "%s%.1f", i ? "," : "", S.eq[i]) < 0) ok = 0;
    if (fprintf(f, "\neq_preset=%s\nshuffle=%d\nrepeat=%d\ntrack_pause_ms=%d\nvis_mode=%d\nvis_preset=%d\nremaining=%d\nskin_smooth=%d\nlist_text_size=%d\ninsecure_https=%d\nplay_standby=%d\nperformance_cpu=%d\nbattery_cpu=%d\nram_cache=%d\nauto_update_library=%d\nauto_screen_off=%d\naudio_diagnostics=%d\ncover_fetch=%d\ncover_save_to_folder=%d\ncover_player=%d\ncover_library=%d\nplaylist_expanded=%d\ndestination=%d\nclassic_player=%d\nlast_view=%d\nskin=%s\nlast_dir=%s\ncur_index=%d\ncur_pos_ms=%d\ngame_music=%d\ngame_mix_volume=%d\ngame_hotkeys=%d\nresume_playing=%d\n",
                S.eq_preset, S.shuffle, S.repeat, S.track_pause_ms, S.vis_mode, S.vis_preset, S.remaining, S.skin_smooth, S.list_size, S.insecure_https, S.play_standby, S.performance_cpu, S.battery_cpu, S.ram_cache, S.auto_update_library, S.auto_screen_off, S.audio_diagnostics, S.cover_fetch, S.cover_save_to_folder,
                S.cover_player, S.cover_library, S.playlist_expanded, S.destination, S.classic_player, S.last_view, S.skin, S.last_dir, S.cur_index, S.cur_pos_ms, S.game_music, S.game_mix_volume, S.game_hotkeys, S.resume_playing) < 0) ok = 0;
    if(fprintf(f,"scrobble_logging=%d\n",S.scrobble_logging)<0)ok=0;
    if (ferror(f) || fflush(f) != 0 || fsync(fd) != 0) ok = 0;
    if (fclose(f) != 0) ok = 0;
    if (ok && rename(tmp, p) == 0) {saved_settings=S;saved_valid=1;saved_writes++;return;}
    fprintf(stderr, "[settings] save failed, preserving old settings: %s\n", strerror(errno));
    unlink(tmp);
}


static void shuffle_fill(int *order, int n)
{
    for (int i = 0; i < n; i++) order[i] = i;
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1), t = order[i];
        order[i] = order[j]; order[j] = t;
    }
}

void core_build_shuffle(void)
{
    int n = pl_count();
    discard_next_pass();
    free(shuffle_order);
    shuffle_order = NULL;
    shuffle_n = shuffle_len = 0;
    shuffle_pos = -1;
    if (!n) return;
    shuffle_order = malloc(sizeof(int) * (size_t)n * SHUFFLE_PASSES);
    if (!shuffle_order) { S.shuffle = 0; return; }
    shuffle_n = shuffle_len = n;
    shuffle_fill(shuffle_order, n);
    for (int i = 0; i < n; i++) if (shuffle_order[i] == current) {
        shuffle_order[i] = shuffle_order[0]; shuffle_order[0] = current;
        shuffle_pos = 0; break;
    }
}

void core_shuffle_next(int index)
{
    discard_next_pass();
    if (!shuffle_order || shuffle_n < 2) return;
    int target = current < 0 ? 0 : 1;
    for (int i = target; i < shuffle_n; i++) if (shuffle_order[i] == index) {
        int v = shuffle_order[i];
        memmove(shuffle_order + target + 1, shuffle_order + target,
                (size_t)(i - target) * sizeof(int));
        shuffle_order[target] = v; break;
    }
}

static int play_index_mode(int i,int start_ms,int paused,int transition)
{
    const char *p = pl_path(i);
    if (!p||!allowed(i)) return 0;
    core_gap_cancel();
    current = i;
    if(transition)audio_play_transition(p,start_ms,paused);
    else audio_play_file(p,start_ms,paused);
    S.cur_index = i;
    S.cur_pos_ms = start_ms > 0 ? start_ms : 0;
    if (S.shuffle && (shuffle_n != pl_count() || shuffle_pos < 0 ||
                      shuffle_order[shuffle_pos] != i)) core_build_shuffle();
    return 1;
}

int core_play_index(int i,int start_ms,int paused){return play_index_mode(i,start_ms,paused,0);}
int core_play_transition(int i){return play_index_mode(i,0,0,1);}
static void make_next_pass(int *pass,int n){
    shuffle_fill(pass,n);
    if(n>1&&pass[0]==current){int j=1+rand()%(n-1);pass[0]=pass[j];pass[j]=current;}
}
/* Extend at either end; reversing direction reuses retained passes.
 * At the oldest boundary Repeat All synthesizes an earlier pass. */
static void shuffle_extend(int dir)
{
    int n = shuffle_n;
    if (dir > 0) {
        if (shuffle_len == n * SHUFFLE_PASSES) {
            memmove(shuffle_order, shuffle_order + n, (size_t)(shuffle_len - n) * sizeof(int));
            shuffle_len -= n;
            shuffle_pos -= n;
        }
        int *pass = shuffle_order + shuffle_len;
        if(next_pass&&next_pass_n==n&&next_pass_from==current)
            memcpy(pass,next_pass,(size_t)n*sizeof(int));
        else make_next_pass(pass,n);
        discard_next_pass();shuffle_len += n;
    } else {
        discard_next_pass();
        if (shuffle_len == n * SHUFFLE_PASSES) shuffle_len -= n;
        memmove(shuffle_order + n, shuffle_order, (size_t)shuffle_len * sizeof(int));
        shuffle_fill(shuffle_order, n);
        if (n > 1 && shuffle_order[n - 1] == current) {
            int j = rand() % (n - 1);
            shuffle_order[n - 1] = shuffle_order[j]; shuffle_order[j] = current;
        }
        shuffle_len += n;
        shuffle_pos += n;
    }
}

static int next_raw(int dir)
{
    int n = pl_count();
    if (!n) return -1;
    dir = dir < 0 ? -1 : 1;
    if (S.shuffle) {
        if (shuffle_n != n || (current >= 0 && (shuffle_pos < 0 ||
            shuffle_order[shuffle_pos] != current))) core_build_shuffle();
        if (shuffle_order) {
            if (current < 0 || current >= n) { shuffle_pos = 0; return shuffle_order[0]; }
            int k = shuffle_pos + dir;
            if (!S.repeat && (k < 0 || k >= shuffle_len || k / n != shuffle_pos / n))
                return -1;
            if (k < 0 || k >= shuffle_len) {
                shuffle_extend(dir);
                k = shuffle_pos + dir;
            }
            shuffle_pos = k;
            return shuffle_order[k];
        }
    }
    if (current < 0 || current >= n) return 0;
    int k = current + dir;
    if (k >= n) return S.repeat ? 0 : -1;
    if (k < 0) return S.repeat ? n - 1 : -1;
    return k;
}

int core_next_index(int dir){
    if(!track_allowed)return next_raw(dir);
    int old=current,found=-1,n=pl_count();
    for(int tries=0;tries<n;tries++){
        int k=next_raw(dir);if(k<0)break;
        if(allowed(k)){found=k;break;}current=k;
    }
    current=old;return found;
}

/* Predict automatic advancement without consuming shuffle history. A new
 * Repeat All pass is staged separately until the actual forward transition. */
int core_peek_next(void){
    int n=pl_count();if(current<0||current>=n)return -1;
    if(S.repeat==2)return current;
    if(S.shuffle){
        if(!shuffle_order||shuffle_n!=n||shuffle_pos<0||shuffle_pos>=shuffle_len||shuffle_order[shuffle_pos]!=current)return -1;
        int k=shuffle_pos+1;
        if(!S.repeat&&(k>=shuffle_len||k/n!=shuffle_pos/n))return -1;
        if(k<shuffle_len)return shuffle_order[k];
        if(!S.repeat)return -1;
        if(!next_pass||next_pass_n!=n||next_pass_from!=current){
            discard_next_pass();next_pass=malloc((size_t)n*sizeof(int));if(!next_pass)return -1;
            next_pass_n=n;next_pass_from=current;make_next_pass(next_pass,n);
        }
        return next_pass[0];
    }
    return current+1<n?current+1:S.repeat?0:-1;
}
void core_skip(int dir)
{
    int k = core_next_index(dir);
    if (k >= 0) core_play_transition(k);
}

void core_toggle_pause(void)
{
    if(core_gap_pause())return;
    int st = audio_state();
    if (st == A_PLAYING) audio_set_paused(1);
    else if (st == A_PAUSED) audio_set_paused(0);
    else if (pl_count()) core_play_index(current >= 0 ? current : 0, 0, 0);
}

void core_apply_audio(void)
{
    audio_set_volume(S.volume);
    audio_set_balance(S.balance);
    audio_set_eq(S.eq_on, S.eq_pre, S.eq);
}

// handles a finished track; returns 1 if something new started
int core_track_finished(void)
{
    if (S.repeat == 2 && current >= 0 && allowed(current)) return core_play_transition(current);
    int k = core_next_index(1);
    if (k >= 0) return core_play_transition(k);
    S.cur_pos_ms = 0;
    return 0;
}

/* Delay only natural transitions. Never block input or the audio worker.
 * Keep the shuffle cursor on the finished track until the actual advance. */
static int gap_valid(void){
    return current==gap_track&&current>=0&&pl_structure_revision()==gap_revision&&audio_state()==A_STOPPED;
}
static int advance_gap(int paused){
    int k=S.repeat==2&&current>=0&&allowed(current)?current:core_next_index(1);
    if(k>=0)return play_index_mode(k,0,paused,1);
    S.cur_pos_ms=0;return 0;
}
int core_finish_at(double now){
    core_gap_cancel();
    if(!S.track_pause_ms)return core_track_finished();
    if(S.shuffle&&current>=0&&(!shuffle_order||shuffle_n!=pl_count()||shuffle_pos<0||
       shuffle_pos>=shuffle_len||shuffle_order[shuffle_pos]!=current))core_build_shuffle();
    /* If staging a future shuffle pass failed, advance normally rather than
     * incorrectly reporting the end of the queue. */
    if(core_peek_next()<0)return core_track_finished();
    gap_track=current;gap_revision=pl_structure_revision();gap_due=now+S.track_pause_ms/1000.0;
    return 2;
}
int core_gap_poll(double now){
    if(!gap_due)return 0;
    if(!gap_valid()){core_gap_cancel();return -1;}
    if(S.track_pause_ms&&now<gap_due)return 0;
    core_gap_cancel();return advance_gap(0)?1:-1;
}
int core_gap_pause(void){
    if(!gap_due)return 0;
    int valid=gap_valid();core_gap_cancel();
    if(valid)advance_gap(1);
    return 1;
}
