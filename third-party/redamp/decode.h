#ifndef DECODE_H
#define DECODE_H
#include <stdint.h>
#include <stddef.h>

typedef struct decoder decoder;

typedef struct {
    int samplerate;
    int channels;      // 1 or 2 after decoding (more are downmixed)
    int kbps;          // average bitrate, 0 if unknown
    int64_t frames;    // total PCM frames, 0 if unknown
} dec_info;

int dec_supported(const char *path);
int dec_ffmpeg_source(const char *path);
void dec_error_message(char *out,int cap);              // by file extension
decoder *dec_open(const char *path, dec_info *info);
/* Consume a completed prefetch or stream immediately, never fill synchronously. */
decoder *dec_open_transition(const char *path,dec_info *info);
void dec_prefetch_request(const char *path,int reuse,int (*guard)(void));
/* Keep only a completed cache (or current-track reuse) matching the paused target. */
void dec_prefetch_pause(const char *path,int reuse);
void dec_prefetch_shutdown(void);
void dec_close_transition(decoder *d);
int dec_has_cache(const decoder *d);
#ifdef M2D_HOST
int dec_prefetch_ready(void);
#endif
// reads up to `frames` frames of interleaved float (info.channels) into out
int dec_read(decoder *d, float *out, int frames);
// seeks to a PCM frame; returns the frame actually reached (may be approximate for MP3)
int64_t dec_seek(decoder *d, int64_t frame);
void dec_close(decoder *d);
void dec_set_ram_cache(int enabled);
void dec_cache_log(void);
#ifdef M2D_HOST
size_t dec_cached_size(const decoder *d);
#endif
void dec_cancel_pending(void); /* unblock radio read when stopping / switching tracks */
void dec_radio_title(decoder *d,char *out,int cap);

#endif
