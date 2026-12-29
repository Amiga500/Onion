#ifndef AUDIO_H
#define AUDIO_H
#include <time.h>
/* Callback must only enqueue work; invoked under audio lock. NULL disables. */
typedef void (*audio_scrobble_cb)(const char *, int, time_t);
void audio_set_scrobble(audio_scrobble_cb cb);

enum { A_STOPPED, A_PLAYING, A_PAUSED };

#define OUT_RATE 48000   // OnionOS's audioserver plays at 48 kHz whatever rate is requested
#define EQ_BANDS 10
extern const int EQ_FREQ[EQ_BANDS];

int audio_init(void);                 // returns 1 if a real output device is in use
// background service: output goes to the shared music ring instead (bgm_shm.h)
int audio_init_ring(void *shm);
void audio_quit(void);

// Commands are handled by the audio thread; they return immediately.
void audio_play_file(const char *path, int start_ms, int paused);
void audio_play_transition(const char *path, int start_ms, int paused);
/* -1 leave request alone (opening/draining), 0 cancel, 1/2 near end (2 cached). */
int audio_prefetch_window(int fallback_len_ms);
int audio_tail_ms(void); /* estimated remaining output buffering at EOF */
int audio_prefetch_safe(void);
void audio_set_paused(int paused);
void audio_stop(void);
void audio_seek(int ms);

int audio_state(void);
int audio_pause_requested(void); /* includes paused opens and failed streams */
int audio_buffering(void); /* radio waiting for first decoded audio output */
int audio_pos_ms(void);
int audio_len_ms(void);               // 0 if unknown
int audio_event_fd(void);            // foreground completion/error wake pipe
void audio_notify_ui(void);          // wake the UI from another thread
void audio_drain_events(void);
int audio_take_finished(void);        // 1 once after a track plays to its end
int audio_take_error(void);
void audio_last_error(char *out,int cap);           // 1 once after a file failed to open
void audio_stream_info(int *rate, int *channels, int *kbps);
void audio_stream_title(char *out,int cap); /* live ICY song title or empty */

void audio_set_wave_enabled(int on);
unsigned long long audio_pressure_count(void);
unsigned long long audio_watch_pressure(int on);
void audio_set_diagnostics(int on);
void audio_log_diagnostics(int force);
void audio_set_ambient_fade(float gain); /* temporary sleep fade, live synthesis only */
void audio_set_volume(int v);         // 0..100
void audio_set_balance(int b);        // -100..100
void audio_set_eq(int on, float preamp_db, const float bands_db[EQ_BANDS]);

// copies the most recent n mono samples (as heard), returns n or 0
int audio_get_wave(float *out, int n);

#endif
