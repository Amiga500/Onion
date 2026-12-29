// Foreground playback: decoder/EQ producer and independent PCM output worker.
// The game-music shared ring retains its single-worker path.
//
// Output on the Miyoo is OSS (/dev/dsp); OnionOS routes it to its audioserver
// when libpadsp.so is preloaded (see launch.sh). Without a device (desktop
// builds) the stream goes to a WAV file (MA_WAV_OUT) or is timed and dropped.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <pthread.h>
#include <sched.h>
#include <errno.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>

#include "audio.h"
#include "decode.h"
#include "ambient.h"
#include "radio.h"
#include "bgm_shm.h"

const int EQ_FREQ[EQ_BANDS] = { 60, 170, 310, 600, 1000, 3000, 6000, 12000, 14000, 16000 };

#define CHUNK 1024
#define DSP_CHUNK 2048
#define WAVE_N 32768

static pthread_t thr;
static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv;
static pthread_once_t cv_once=PTHREAD_ONCE_INIT;
static clockid_t cv_clock=CLOCK_REALTIME;
static void init_cv(void)
{
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)==0){
        if(pthread_condattr_setclock(&attr,CLOCK_MONOTONIC)==0)cv_clock=CLOCK_MONOTONIC;
        pthread_cond_init(&cv,&attr);pthread_condattr_destroy(&attr);
    }else pthread_cond_init(&cv,NULL);
}
static int running;
/* All queue fields and status are protected by mtx. Float PCM preserves EQ
 * headroom until the output worker applies the current volume/balance. */
#define PCM_FRAMES 24576  /* 512 ms at 48 kHz */
static float pcm_queue[PCM_FRAMES*2];
static int q_head, q_frames, q_eof, q_started, q_busy;
static unsigned generation;
static pthread_t output_thr;
static int output_created, decoder_created, diagnostics;
static unsigned long long report_at;
static unsigned long long clipped, starvations, write_errors, pressure;
static int pressure_low, wave_enabled, pressure_watch;
static unsigned long max_decode_us, max_write_us;
static int q_min=PCM_FRAMES, q_max;
static unsigned long long mono_us(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long long)t.tv_sec*1000000ULL+t.tv_nsec/1000;
}
static void queue_clear_locked(void)
{
    generation++;pressure_low=0;
    q_head=q_frames=q_eof=q_started=0;
    pthread_cond_broadcast(&cv);
}
static void priority(const char *name,int requested)
{
    struct sched_param sp={.sched_priority=requested};
    int rc=pthread_setschedparam(pthread_self(),SCHED_RR,&sp), policy=-1;
    sp.sched_priority=0;
    pthread_getschedparam(pthread_self(),&policy,&sp);
    fprintf(stderr,"[audio] %s scheduling: policy=%d priority=%d request=%d result=%d\n",
            name,policy,sp.sched_priority,requested,rc);
}

// commands (under mtx)
static char *cmd_path;
static int cmd_open, cmd_start_ms, cmd_paused, cmd_transition;
static int cmd_seek = -1, cmd_stop;

// status (under mtx)
static int st_state = A_STOPPED;
/* Radio opening includes decoder probe and the first PCM write. */
static int st_loading, st_opening;
static int st_rate, st_ch, st_kbps;
static char st_title[160];
static long long st_len_ms;
static int finished_flag, error_flag;
static int st_seeking, seeking_ms;
static audio_scrobble_cb scrobble_cb;
static char scrobble_path[2048];
static unsigned long long scrobble_frames;
static time_t scrobble_started;
static int scrobble_sent;
void audio_set_scrobble(audio_scrobble_cb cb){
    pthread_mutex_lock(&mtx);
    scrobble_cb=cb;scrobble_path[0]=0;scrobble_frames=0;scrobble_sent=0;
    pthread_mutex_unlock(&mtx);
}
static char st_error[192];

// position: base_ms + frames written since base
static volatile long long base_ms;
static volatile long long out_frames;

// settings (read by the audio thread)
static float ambient_fade=1.f;
static int ambient_active;
static float gain_l = 0.5f, gain_r = 0.5f;
static int vol_v = 50, bal_v;
static pthread_mutex_t eq_mtx = PTHREAD_MUTEX_INITIALIZER;
static int eq_dirty = 1, eq_on;
static float eq_pre_db, eq_db[EQ_BANDS];

// visualization ring buffer (mono)
static float wave[WAVE_N];
static volatile unsigned wave_w;
static int out_latency = 2048;
static int dsp_chunk = CHUNK;
static int latency_override, delay_supported;
static int event_pipe[2]={-1,-1};
void audio_notify_ui(void){
    if(event_pipe[1]>=0){unsigned char b=1;(void)write(event_pipe[1],&b,1);}
}
int audio_event_fd(void){return event_pipe[0];}
void audio_drain_events(void){
    unsigned char b[64];
    if(event_pipe[0]>=0)while(read(event_pipe[0],b,sizeof b)>0){}
}

// output
static int dsp_fd = -1;
static FILE *wav_out;
static long wav_bytes;
static int fast;

// ---------------------------------------------------------------- output
static void wav_header(FILE *f, long data)
{
    unsigned char h[44];
    memcpy(h, "RIFF", 4);
    unsigned v = (unsigned)(data + 36);
    h[4] = v; h[5] = v >> 8; h[6] = v >> 16; h[7] = v >> 24;
    memcpy(h + 8, "WAVEfmt ", 8);
    unsigned rate = OUT_RATE, br = OUT_RATE * 4;
    unsigned char fmt[16] = { 16, 0, 0, 0, 1, 0, 2, 0, rate, rate >> 8, rate >> 16, 0, br, br >> 8, br >> 16, br >> 24 };
    memcpy(h + 16, fmt, 16);
    h[32] = 4; h[33] = 0; h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4);
    v = (unsigned)data;
    h[40] = v; h[41] = v >> 8; h[42] = v >> 16; h[43] = v >> 24;
    fseek(f, 0, SEEK_SET);
    fwrite(h, 1, 44, f);
    fseek(f, 0, SEEK_END);
}

static int out_open(void)
{
    const char *wp = getenv("MA_WAV_OUT");
    fast = getenv("MA_FAST") != NULL;
    if (wp) {
        wav_out = fopen(wp, "wb");
        if (wav_out) wav_header(wav_out, 0);
        return 0;
    }
    if (getenv("MA_NO_DSP")) return 0;
    dsp_fd = open("/dev/dsp", O_WRONLY);
    if (dsp_fd < 0) { fprintf(stderr, "[audio] no /dev/dsp, playing silently\n"); return 0; }
    int frag = (6 << 16) | 13;  // 6 fragments of 8 KB (256 ms at 48 kHz)
    int frag_rc=ioctl(dsp_fd,SNDCTL_DSP_SETFRAGMENT,&frag);
    if(frag_rc==0) dsp_chunk=DSP_CHUNK;
    int fmt = AFMT_S16_LE, ch = 2, rate = OUT_RATE;
    int fmt_rc=ioctl(dsp_fd, SNDCTL_DSP_SETFMT, &fmt);
    int ch_rc=ioctl(dsp_fd, SNDCTL_DSP_CHANNELS, &ch);
    int rate_rc=ioctl(dsp_fd, SNDCTL_DSP_SPEED, &rate);
    int queued=-1;
    delay_supported=ioctl(dsp_fd,SNDCTL_DSP_GETODELAY,&queued)==0&&queued>=0;
    audio_buf_info space={0};
    int space_rc=ioctl(dsp_fd,SNDCTL_DSP_GETOSPACE,&space);
    if(space_rc==0&&space.fragsize>0&&space.fragstotal>0){
        long long capacity=(long long)space.fragsize*space.fragstotal/4;
        out_latency=capacity>WAVE_N/2?WAVE_N/2:(int)capacity;
        if(space.fragsize<8192)dsp_chunk=CHUNK;
    }else if(dsp_chunk==DSP_CHUNK)out_latency=6*DSP_CHUNK;
    fprintf(stderr,"[audio] /dev/dsp: fmt=%d(%d) ch=%d(%d) rate=%d(%d) frag=%d(%d) "
            "space=%d size=%d total=%d delay=%d write_frames=%d\n",
            fmt,fmt_rc,ch,ch_rc,rate,rate_rc,frag,frag_rc,space_rc,space.fragsize,
            space.fragstotal,delay_supported,dsp_chunk);
    if((fmt_rc==0&&fmt!=AFMT_S16_LE)||(ch_rc==0&&ch!=2)||(rate_rc==0&&rate!=OUT_RATE))
        fprintf(stderr,"[audio] WARNING: DSP reports a format different from 48kHz S16 stereo\n");
    return 1;
}

static bgm_shm *ring;

static void ring_write(const int16_t *s, int frames)
{
    const uint32_t target = 6000;   // ~125 ms ahead of the mixer
    int done = 0;
    while (done < frames && __atomic_load_n(&running,__ATOMIC_RELAXED)) {
        uint32_t fill = ring->wpos - ring->rpos;
        if (fill > BGM_RING) { ring->rpos = ring->wpos; fill = 0; }
        if (fill >= target) { usleep(4000); continue; }
        int n = (int)(target - fill);
        if (n > frames - done) n = frames - done;
        uint32_t w = ring->wpos;
        for (int i = 0; i < n; i++) {
            int16_t *o = &ring->ring[((w + i) & (BGM_RING - 1)) * 2];
            o[0] = s[(done + i) * 2];
            o[1] = s[(done + i) * 2 + 1];
        }
        __sync_synchronize();
        ring->wpos = w + n;
        done += n;
    }
}

static int out_write(const int16_t *s, int frames)
{
    if (ring) { ring_write(s, frames); return 1; }
    if (dsp_fd >= 0) {
        const char *p = (const char *)s;
        size_t left = (size_t)frames * 4;
        unsigned long long retry_until=mono_us()+500000;
        while(left>0){
            ssize_t n=write(dsp_fd,p,left);
            if(n>0){p+=n;left-=(size_t)n;retry_until=mono_us()+500000;continue;}
            if(n<0&&errno!=EINTR&&errno!=EAGAIN&&errno!=EWOULDBLOCK)return 0;
            if(!__atomic_load_n(&running,__ATOMIC_RELAXED)||mono_us()>=retry_until)return 0;
            usleep(5000);
        }
        return 1;
    }
    if (wav_out) { if(fwrite(s,4,frames,wav_out)!=(size_t)frames)return 0; wav_bytes += frames * 4; }
    if (!fast) {
        // pace like a real device
        static struct timespec next;
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (next.tv_sec == 0 || now.tv_sec - next.tv_sec > 1) next = now;
        long ns = (long)((long long)frames * 1000000000LL / OUT_RATE);
        next.tv_nsec += ns;
        while (next.tv_nsec >= 1000000000L) { next.tv_nsec -= 1000000000L; next.tv_sec++; }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
    }
    return 1;
}

// ---------------------------------------------------------------- equalizer
typedef struct { float b0, b1, b2, a1, a2; float z1[2], z2[2]; } biquad;
static biquad eq[EQ_BANDS];
static int eq_active;
static float eq_pre = 1;

static void eq_update(void)
{
    pthread_mutex_lock(&eq_mtx);
    if (!eq_dirty) { pthread_mutex_unlock(&eq_mtx); return; }
    eq_dirty = 0;
    int on = eq_on;
    float pre = eq_pre_db, db[EQ_BANDS];
    memcpy(db, eq_db, sizeof db);
    pthread_mutex_unlock(&eq_mtx);

    int any = 0;
    for (int i = 0; i < EQ_BANDS; i++) if (fabsf(db[i]) > 0.05f) any = 1;
    eq_active = on && (any || fabsf(pre) > 0.05f);
    eq_pre = on ? powf(10.f, pre / 20.f) : 1.f;
    for (int i = 0; i < EQ_BANDS; i++) {
        float A = powf(10.f, db[i] / 40.f);
        float w0 = 2.f * (float)M_PI * EQ_FREQ[i] / OUT_RATE;
        float alpha = sinf(w0) / (2.f * 1.2f);
        float c = cosf(w0);
        float a0 = 1 + alpha / A;
        biquad *q = &eq[i];
        q->b0 = (1 + alpha * A) / a0;
        q->b1 = -2 * c / a0;
        q->b2 = (1 - alpha * A) / a0;
        q->a1 = -2 * c / a0;
        q->a2 = (1 - alpha / A) / a0;
        if (fabsf(db[i]) <= 0.05f) { q->b0 = 1; q->b1 = q->b2 = q->a1 = q->a2 = 0; }
    }
}

static void eq_reset_state(void)
{
    for (int i = 0; i < EQ_BANDS; i++) memset(eq[i].z1, 0, sizeof eq[i].z1), memset(eq[i].z2, 0, sizeof eq[i].z2);
}

static void eq_process(float *x, int frames)
{
    if (!eq_active) return;
    for (int i = 0; i < EQ_BANDS; i++) {
        biquad *q = &eq[i];
        if (q->b0 == 1 && q->b1 == 0 && q->a1 == 0) continue;
        for (int c = 0; c < 2; c++) {
            float z1 = q->z1[c], z2 = q->z2[c];
            for (int n = 0; n < frames; n++) {
                float in = x[n * 2 + c];
                float out = q->b0 * in + z1;           // transposed direct form II
                z1 = q->b1 * in - q->a1 * out + z2;
                z2 = q->b2 * in - q->a2 * out;
                x[n * 2 + c] = out;
            }
            q->z1[c] = fabsf(z1)<1e-20f?0.f:z1;
            q->z2[c] = fabsf(z2)<1e-20f?0.f:z2;
        }
    }
    if (eq_pre != 1.f) for (int n = 0; n < frames * 2; n++) x[n] *= eq_pre;
}

/* Retain the existing PCM curve, count saturation, and avoid undefined
 * float-to-int conversion on malformed input. No limiter or compression. */
static int16_t sample16(float x,unsigned long long *clip)
{
    x*=32767.f;
    if(!isfinite(x)){++*clip;return 0;}
    if(x>=32767.5f){++*clip;return 32767;}
    if(x< -32768.5f){++*clip;return -32768;}
    return (int16_t)lrintf(x);
}
static int diag_enabled(void){return __atomic_load_n(&diagnostics,__ATOMIC_RELAXED);}
void audio_set_wave_enabled(int on){
    pthread_mutex_lock(&mtx);
    if(wave_enabled!=!!on){wave_enabled=!!on;if(on){memset(wave,0,sizeof wave);wave_w=0;}}
    pthread_mutex_unlock(&mtx);
}
unsigned long long audio_pressure_count(void){
    pthread_mutex_lock(&mtx);unsigned long long n=pressure;pthread_mutex_unlock(&mtx);return n;
}
unsigned long long audio_watch_pressure(int on){
    pthread_mutex_lock(&mtx);pressure_watch=!!on;
    unsigned long long n=pressure;pthread_mutex_unlock(&mtx);return n;
}
void audio_set_diagnostics(int on)
{
    __atomic_store_n(&diagnostics,!!on||getenv("MA_AUDIO_DIAG")!=NULL,__ATOMIC_RELAXED);
}
/* Snapshot under lock, then log from the UI/cleanup thread, never the writer. */
void audio_log_diagnostics(int force)
{
    if(!diag_enabled())return;
    unsigned long long now=mono_us();
    pthread_mutex_lock(&mtx);
    if(!force&&(!report_at)){report_at=now+10000000ULL;pthread_mutex_unlock(&mtx);return;}
    if(!force&&(now<report_at||st_state!=A_PLAYING)){pthread_mutex_unlock(&mtx);return;}
    report_at=now+10000000ULL;
    int lo=q_min>q_max?0:q_min,hi=q_max;
    unsigned long long stars=starvations,clips=clipped,errors=write_errors;
    unsigned long d=max_decode_us,w=max_write_us;
    q_min=PCM_FRAMES;q_max=q_frames;max_decode_us=max_write_us=0;
    pthread_mutex_unlock(&mtx);
    fprintf(stderr,"[audio-diag] pcm_min=%d pcm_max=%d starvation=%llu clipped=%llu "
            "decode_max_us=%lu write_max_us=%lu write_errors=%llu\n",lo,hi,stars,clips,d,w,errors);
}
/* Never hold mtx during driver writes. Only commit the waveform and position
 * if the request has not been superseded. */
static void deliver(const float *f,int n,unsigned gen)
{
    int16_t pcm[DSP_CHUNK*2];
    unsigned long long clip=0;
    pthread_mutex_lock(&mtx);
    while(output_created&&running&&gen==generation&&!cmd_open&&!cmd_stop&&(st_seeking||cmd_seek>=0))
        pthread_cond_wait(&cv,&mtx);
    if(gen!=generation||!running||cmd_open||cmd_stop){
        q_busy=0;pthread_cond_broadcast(&cv);pthread_mutex_unlock(&mtx);return;
    }
    float gl=gain_l*(ambient_active?ambient_fade:1.f),gr=gain_r*(ambient_active?ambient_fade:1.f);
    pthread_mutex_unlock(&mtx);
    for(int i=0;i<n;i++){
        pcm[2*i]=sample16(f[2*i]*gl,&clip);
        pcm[2*i+1]=sample16(f[2*i+1]*gr,&clip);
    }
    /* Discard a popped block if a command arrived during PCM conversion.
     * Bytes already submitted to the driver cannot be recalled here. */
    pthread_mutex_lock(&mtx);
    while(output_created&&running&&gen==generation&&!cmd_open&&!cmd_stop&&(st_seeking||cmd_seek>=0))
        pthread_cond_wait(&cv,&mtx);
    if(gen!=generation||!running||cmd_open||cmd_stop){
        q_busy=0;pthread_cond_broadcast(&cv);pthread_mutex_unlock(&mtx);return;
    }
    pthread_mutex_unlock(&mtx);
    unsigned long long t=diag_enabled()?mono_us():0;
    int ok=out_write(pcm,n);
    unsigned long elapsed=t?(unsigned long)(mono_us()-t):0;
    int queued=-1;
    if(dsp_fd>=0&&delay_supported&&!latency_override &&
       (ioctl(dsp_fd,SNDCTL_DSP_GETODELAY,&queued)!=0||queued<0))delay_supported=0;
    pthread_mutex_lock(&mtx);
    if(gen==generation&&running&&!cmd_open&&!cmd_stop){
        if(ok){
            if(wave_enabled){
                for(int i=0;i<n;i++)wave[(wave_w+i)&(WAVE_N-1)]=(f[2*i]+f[2*i+1])*.5f;
                wave_w+=n;
            }
            out_frames+=n;
            clipped+=clip;
            if(st_loading){st_loading=0;audio_notify_ui();}
            if(queued>=0)out_latency=queued/4<WAVE_N/2?queued/4:WAVE_N/2;
            /* Count submitted PCM, not playback position: seeks and paused
             * time cannot inflate the total. Deduct estimated device tail. */
            if(scrobble_cb&&scrobble_path[0]&&!scrobble_sent&&st_len_ms>30000){
                if(!scrobble_frames)scrobble_started=time(NULL);
                scrobble_frames+=(unsigned)n;
                unsigned long long need=(unsigned long long)st_len_ms*OUT_RATE/2000;
                if(need>240ULL*OUT_RATE)need=240ULL*OUT_RATE;
                if(scrobble_frames>=need+(unsigned)(out_latency>0?out_latency:0)){
                    scrobble_sent=1;
                    scrobble_cb(scrobble_path,(int)((st_len_ms+999)/1000),scrobble_started);
                }
            }
        }else{
            write_errors++;
            snprintf(st_error,sizeof st_error,"Audio output write failed");
            error_flag=1;cmd_stop=1;st_loading=0;queue_clear_locked();audio_notify_ui();
        }
        if(elapsed>max_write_us)max_write_us=elapsed;
    }
    q_busy=0;
    /* The pop already woke the producer; only EOF/commands need another wake. */
    if(q_eof||!ok||gen!=generation)pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
}
static void *output_thread(void *arg)
{
    (void)arg;
    priority("output",10);
    float block[DSP_CHUNK*2];
    pthread_mutex_lock(&mtx);
    while(running){
        int ready=st_state==A_PLAYING&&!st_opening&&!cmd_open&&!cmd_stop&&cmd_seek<0&&!st_seeking;
        /* Prefill at start/rebuffer; no silence insertion or busy polling. */
        if(ready&&q_started&&!q_frames&&!q_eof){starvations++;pressure+=2;if(pressure_watch)audio_notify_ui();q_started=0;}
        if(ready&&q_frames&&(q_started||q_frames>=8192||q_eof)){
            q_started=1;
            int n=q_frames<dsp_chunk?q_frames:dsp_chunk;
            int first=PCM_FRAMES-q_head;if(first>n)first=n;
            memcpy(block,pcm_queue+q_head*2,(size_t)first*2*sizeof(float));
            if(first<n)memcpy(block+first*2,pcm_queue,(size_t)(n-first)*2*sizeof(float));
            q_head=(q_head+n)%PCM_FRAMES;q_frames-=n;
            if(q_frames<q_min)q_min=q_frames;
            if(!q_eof&&q_frames<4096){if(!pressure_low){pressure++;pressure_low=1;if(pressure_watch)audio_notify_ui();}}
            else if(q_frames>=8192)pressure_low=0;
            unsigned gen=generation;q_busy=1;
            pthread_cond_broadcast(&cv);
            pthread_mutex_unlock(&mtx);
            deliver(block,n,gen);
            pthread_mutex_lock(&mtx);
        }else pthread_cond_wait(&cv,&mtx);
    }
    pthread_mutex_unlock(&mtx);
    return NULL;
}

// ---------------------------------------------------------------- source + resampler
static decoder *dec;
static dec_info info;
#define RBUF 4096
static float rbuf[(RBUF + 8) * 2];   // stereo frames
static int r_avail;                  // valid frames in rbuf
static double r_pos;                 // read position (frames) in rbuf
static int r_eof, r_end;             // decoder exhausted; frame index where real data ends

static void src_reset(void)
{
    memset(rbuf, 0, sizeof rbuf);
    r_avail = 1;      // one frame of silent history for the interpolator
    r_pos = 1;
    r_eof = 0;
    r_end = 1 << 30;
}

// read frames from the decoder as stereo into dst; returns frames
static int src_pull(float *dst, int frames)
{
    if (!dec) return 0;
    if (info.channels == 2) return dec_read(dec, dst, frames);
    static float mono[RBUF];
    if (frames > RBUF) frames = RBUF;
    int n = dec_read(dec, mono, frames);
    for (int i = 0; i < n; i++) dst[i * 2] = dst[i * 2 + 1] = mono[i];
    return n;
}

static void src_fill(void)
{
    // keep 1 frame of history before r_pos
    int keep_from = (int)r_pos - 1;
    /* High-rate downsampling can step past the end of the current block.
     * Preserve one history frame and carry the fractional/skip position. */
    if(keep_from>=r_avail)keep_from=r_avail-1;
    if (keep_from > 0) {
        memmove(rbuf, rbuf + keep_from * 2, sizeof(float) * 2 * (r_avail - keep_from));
        r_avail -= keep_from;
        r_pos -= keep_from;
        if (r_end != (1 << 30)) r_end -= keep_from;
    }
    while (r_avail < RBUF && !r_eof) {
        int n = src_pull(rbuf + r_avail * 2, RBUF - r_avail);
        if (n <= 0) {
            r_eof = 1;
            r_end = r_avail;
            // pad so the interpolator can run off the end
            memset(rbuf + r_avail * 2, 0, sizeof(float) * 2 * 4);
            r_avail += 4;
            break;
        }
        r_avail += n;
    }
}

// produces up to `frames` output frames at OUT_RATE; returns count (0 = end)
static int src_render(float *out, int frames)
{
    double step = (double)info.samplerate / OUT_RATE;
    int made = 0;
    while (made < frames) {
        int ip = (int)r_pos;
        if (ip >= r_end) break;
        if (ip + 2 >= r_avail) {
            if (r_eof && ip + 2 >= r_avail) break;
            src_fill();
            continue;
        }
        if (step == 1.0) {
            // no resampling: copy straight
            int n = r_avail - 2 - ip;
            if (ip + n > r_end) n = r_end - ip;
            if (n > frames - made) n = frames - made;
            if (n <= 0) { src_fill(); if (r_eof && (int)r_pos >= r_end) break; continue; }
            memcpy(out + made * 2, rbuf + ip * 2, sizeof(float) * 2 * n);
            made += n;
            r_pos += n;
            continue;
        }
        float t = (float)(r_pos - ip);
        for (int c = 0; c < 2; c++) {
            float y0 = rbuf[(ip - 1) * 2 + c], y1 = rbuf[ip * 2 + c];
            float y2 = rbuf[(ip + 1) * 2 + c], y3 = rbuf[(ip + 2) * 2 + c];
            // Catmull-Rom (cubic Hermite)
            float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
            float b = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
            float cc = -0.5f * y0 + 0.5f * y2;
            out[made * 2 + c] = ((a * t + b) * t + cc) * t + y1;
        }
        made++;
        r_pos += step;
    }
    return made;
}

// ---------------------------------------------------------------- thread
static void close_track(void)
{
    if (dec) dec_close(dec);
    dec = NULL;
}

static void *audio_thread(void *arg)
{
    (void)arg;
    priority(output_created?"decoder":"audio",output_created?5:10);
    static float fbuf[DSP_CHUNK * 2];
    /* Managed only by this audio worker, never by the render thread. */
    char *paused_live_url = NULL;
    double pause_started = 0;
    int reconnect_live = 0;
    while (1) {
        pthread_mutex_lock(&mtx);
        while (running && !cmd_open && cmd_seek < 0 && !cmd_stop && st_state != A_PLAYING) {
            if (st_state == A_PAUSED && paused_live_url && dec && !ring) {
                struct timespec mono;
                clock_gettime(CLOCK_MONOTONIC, &mono);
                double elapsed = mono.tv_sec + mono.tv_nsec / 1e9;
                if (!pause_started) pause_started = elapsed;
                if (elapsed - pause_started >= 30.0) {
                    /* Don't retain a dead HLS/live AAC connection forever.
                     * The paused state and playlist remain intact. */
                    queue_clear_locked();
                    close_track();
                    reconnect_live = 1;
                    continue;
                }
                struct timespec wait_until;
                clock_gettime(cv_clock, &wait_until);
                wait_until.tv_sec++;
                pthread_cond_timedwait(&cv, &mtx, &wait_until);
            } else pthread_cond_wait(&cv, &mtx);
        }
        if (!running) { pthread_mutex_unlock(&mtx); break; }
        if (st_state == A_PLAYING) pause_started = 0;
        if (cmd_stop) {
            cmd_stop = 0;
            free(paused_live_url); paused_live_url = NULL;
            reconnect_live = 0; pause_started = 0;
            close_track();
            st_state = A_STOPPED;
            st_loading=st_opening=0;
            st_title[0]=0;
            base_ms = 0; out_frames = 0;
        }
        if (cmd_open) {
            char *path = cmd_path;
            cmd_path = NULL;
            cmd_open = 0;
            int start = cmd_start_ms, transition = cmd_transition;
            int defer_live=cmd_paused&&path&&radio_is_url(path);
            st_opening=1;
            st_state=cmd_paused?A_PAUSED:A_PLAYING;
            free(paused_live_url);
            paused_live_url = path && radio_is_url(path) ? strdup(path) : NULL;
            reconnect_live = 0; pause_started = 0;
            pthread_mutex_unlock(&mtx);
            close_track();
            dec_info di;
            decoder *d = defer_live ? NULL : transition ? dec_open_transition(path,&di) : dec_open(path,&di);
            free(path);
            int64_t reached = 0;
            if (d && start > 0) {
                reached = dec_seek(d, (int64_t)start * di.samplerate / 1000);
                if (reached < 0) reached = 0;
            }
            pthread_mutex_lock(&mtx);
            st_opening=0;
            /* An obsolete open may have been cancelled by a newer request.
             * Never publish its result against the new station. */
            if (cmd_open || cmd_stop || !running) {
                pthread_mutex_unlock(&mtx);
                dec_close(d);
                continue;
            }
            dec = d;
            memset(wave,0,sizeof wave);wave_w=0;
            if (d) {
                info = di;
                st_title[0]=0;
                st_rate = di.samplerate;
                st_ch = di.channels;
                st_kbps = di.kbps;
                st_len_ms = di.frames > 0 ? di.frames * 1000 / di.samplerate : 0;
                st_state = cmd_paused ? A_PAUSED : A_PLAYING;
                base_ms = reached * 1000 / di.samplerate;
                out_frames = 0;
                src_reset();
                eq_reset_state();
            } else if(defer_live&&paused_live_url){
                st_state=cmd_paused?A_PAUSED:A_PLAYING;
                st_loading=0;reconnect_live=1;base_ms=0;out_frames=0;
            } else {
                st_state = A_STOPPED;
                st_loading=0;
                dec_error_message(st_error,sizeof st_error);
                error_flag = 1;
                audio_notify_ui();
            }
        }
        if (reconnect_live && st_state == A_PLAYING && !cmd_open && !cmd_stop &&
            paused_live_url) {
            reconnect_live = 0;
            char *url = strdup(paused_live_url);
            st_loading=st_opening=1;cmd_paused=0;
            audio_notify_ui();
            pthread_mutex_unlock(&mtx);
            dec_info di;
            decoder *fresh = url ? dec_open(url, &di) : NULL;
            free(url);
            pthread_mutex_lock(&mtx);
            st_opening=0;
            if (cmd_open || cmd_stop || !running) {
                pthread_mutex_unlock(&mtx);
                dec_close(fresh);
                continue;
            }
            if (fresh) {
                memset(wave,0,sizeof wave);wave_w=0;
                dec = fresh; info = di;
                st_state=cmd_paused?A_PAUSED:A_PLAYING;
                st_rate = di.samplerate; st_ch = di.channels; st_kbps = di.kbps;
                st_len_ms = 0; st_title[0] = 0;
                base_ms = 0; out_frames = 0;
                src_reset(); eq_reset_state();
            } else {
                st_state = A_STOPPED;
                st_loading=0;
                dec_error_message(st_error, sizeof st_error);
                error_flag = 1;
                audio_notify_ui();
            }
        }
        if (cmd_seek >= 0) {
            int ms = cmd_seek;
            cmd_seek = -1;
            if (dec) {
                unsigned seek_gen=generation;
                int rate=info.samplerate;
                st_seeking=1;seeking_ms=ms;
                pthread_mutex_unlock(&mtx);
                int64_t r = dec_seek(dec, (int64_t)ms * rate / 1000);
                pthread_mutex_lock(&mtx);
                st_seeking=0;
                if(!running||cmd_open||cmd_stop||seek_gen!=generation){
                    pthread_cond_broadcast(&cv);pthread_mutex_unlock(&mtx);continue;
                }
                if (r >= 0) {
                    queue_clear_locked();
                    memset(wave,0,sizeof wave);wave_w=0;
                    base_ms = r * 1000 / info.samplerate;
                    out_frames = 0;
                    src_reset();
                    eq_reset_state();
                }
            }
            /* Even a failed seek must release the output worker's command gate. */
            pthread_cond_broadcast(&cv);
            if(cmd_seek>=0){pthread_mutex_unlock(&mtx);continue;}
        }
        /* Wait on queue capacity or end-of-track drain, interruptible by commands.
         * On pause, queued data is retained. EOF is not signalled until all
         * queued blocks have been submitted, including a short final block. */
        if(output_created&&q_eof){
            if(q_frames||q_busy){pthread_cond_wait(&cv,&mtx);pthread_mutex_unlock(&mtx);continue;}
            q_eof=q_started=0;
            dec_close_transition(dec);dec=NULL;st_state=A_STOPPED;st_loading=0;
            if(!cmd_open&&!cmd_stop&&running){
                if(paused_live_url){snprintf(st_error,sizeof st_error,"Radio stream ended / reconnect failed");error_flag=1;}
                else finished_flag=1;
                audio_notify_ui();
            }
        }
        if(output_created&&q_frames+dsp_chunk>PCM_FRAMES){
            pthread_cond_wait(&cv,&mtx);pthread_mutex_unlock(&mtx);continue;
        }
        int playing=st_state==A_PLAYING&&dec;
        unsigned gen=generation;
        int live=paused_live_url!=NULL;
        pthread_mutex_unlock(&mtx);
        if(!playing)continue;

        unsigned long long began=diag_enabled()?mono_us():0;
        eq_update();
        int n=src_render(fbuf,dsp_chunk);
        if(n>0)eq_process(fbuf,n);
        char title[160]={0};
        if(live)dec_radio_title(dec,title,sizeof title);
        unsigned long elapsed=began?(unsigned long)(mono_us()-began):0;
        pthread_mutex_lock(&mtx);
        if(gen!=generation||cmd_open||cmd_stop||!running){pthread_mutex_unlock(&mtx);continue;}
        if(live)snprintf(st_title,sizeof st_title,"%s",title);
        if(elapsed>max_decode_us)max_decode_us=elapsed;
        if(n<=0){
            if(output_created){q_eof=1;pthread_cond_broadcast(&cv);}
            else{
                close_track();st_state=A_STOPPED;st_loading=0;
                if(live){snprintf(st_error,sizeof st_error,"Radio stream ended / reconnect failed");error_flag=1;}
                else finished_flag=1;
                audio_notify_ui();
            }
            pthread_mutex_unlock(&mtx);continue;
        }
        if(output_created){
            int tail=(q_head+q_frames)%PCM_FRAMES;
            int first=PCM_FRAMES-tail;if(first>n)first=n;
            memcpy(pcm_queue+tail*2,fbuf,(size_t)first*2*sizeof(float));
            if(first<n)memcpy(pcm_queue,fbuf+first*2,(size_t)(n-first)*2*sizeof(float));
            q_frames+=n;
            if(q_frames>q_max)q_max=q_frames;
            pthread_cond_broadcast(&cv);
            pthread_mutex_unlock(&mtx);
        }else{
            pthread_mutex_unlock(&mtx);
            deliver(fbuf,n,gen);
        }
    }
    free(paused_live_url);
    return NULL;
}

// ---------------------------------------------------------------- API
int audio_init_ring(void *shm)
{
    pthread_once(&cv_once,init_cv);
    ring = shm;
    out_latency = 0;
    __atomic_store_n(&running,1,__ATOMIC_RELAXED);
    src_reset();
    decoder_created=pthread_create(&thr,NULL,audio_thread,NULL)==0;
    return decoder_created;
}

int audio_init(void)
{
    pthread_once(&cv_once,init_cv);
    if(pipe(event_pipe)==0){
        for(int i=0;i<2;i++){
            if(fcntl(event_pipe[i],F_SETFL,O_NONBLOCK)<0||fcntl(event_pipe[i],F_SETFD,FD_CLOEXEC)<0){
                close(event_pipe[0]);close(event_pipe[1]);event_pipe[0]=event_pipe[1]=-1;break;
            }
        }
    }else event_pipe[0]=event_pipe[1]=-1;
    int real = out_open();
    const char *lat = getenv("MA_VIS_LATENCY");
    if (lat) { out_latency = atoi(lat); latency_override = 1; }
    else if (!real) out_latency = 0;
    if(getenv("MA_AUDIO_DIAG"))audio_set_diagnostics(1);
    __atomic_store_n(&running,1,__ATOMIC_RELAXED);
    src_reset();
    output_created=pthread_create(&output_thr,NULL,output_thread,NULL)==0;
    if(!output_created)fprintf(stderr,"[audio] output thread unavailable; using single worker\n");
    decoder_created=pthread_create(&thr,NULL,audio_thread,NULL)==0;
    if(!decoder_created){
        fprintf(stderr,"[audio] decoder thread creation failed\n");
        pthread_mutex_lock(&mtx);__atomic_store_n(&running,0,__ATOMIC_RELAXED);pthread_cond_broadcast(&cv);pthread_mutex_unlock(&mtx);
    }
    return real&&decoder_created;
}

void audio_quit(void)
{
    dec_cancel_pending();
    dec_prefetch_shutdown();
    pthread_mutex_lock(&mtx);
    __atomic_store_n(&running,0,__ATOMIC_RELAXED);
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
    if(decoder_created)pthread_join(thr,NULL);
    if(output_created)pthread_join(output_thr,NULL);
    audio_log_diagnostics(1);
    for(int i=0;i<2;i++)if(event_pipe[i]>=0){close(event_pipe[i]);event_pipe[i]=-1;}
    close_track();
    if (dsp_fd >= 0) close(dsp_fd);
    if (wav_out) { wav_header(wav_out, wav_bytes); fclose(wav_out); }
}

static void play_file(const char *path, int start_ms, int paused,int transition)
{
    dec_cancel_pending();
    pthread_mutex_lock(&mtx);
    queue_clear_locked();
    free(cmd_path);
    cmd_path = strdup(path);
    ambient_active=ambient_id(path)>=0;
    if(ambient_active)start_ms=0;
    scrobble_path[0]=0;scrobble_frames=0;scrobble_started=0;scrobble_sent=0;
    if(scrobble_cb&&ambient_id(path)<0&&!radio_is_url(path)&&strlen(path)<sizeof scrobble_path)
        strcpy(scrobble_path,path);
    cmd_open = 1;
    cmd_start_ms = start_ms;
    cmd_transition = transition;
    cmd_paused = paused;
    st_loading=radio_is_url(path);
    if(st_loading){st_title[0]=0;st_rate=st_ch=st_kbps=0;st_len_ms=0;}
    audio_notify_ui();
    cmd_seek = -1;
    finished_flag = error_flag = 0;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
}

void audio_play_file(const char *path,int start_ms,int paused){play_file(path,start_ms,paused,0);}
void audio_play_transition(const char *path,int start_ms,int paused){play_file(path,start_ms,paused,1);}
int audio_prefetch_window(int fallback_len_ms){
    pthread_mutex_lock(&mtx);
    int result=0;
    if(cmd_stop||ring||!output_created)result=0;
    else if(cmd_open||st_opening||st_seeking||finished_flag||(q_eof&&st_state!=A_PAUSED))result=-1;
    else if((st_state==A_PLAYING||st_state==A_PAUSED)&&(st_len_ms>0||fallback_len_ms>0)&&dec){
        long long pos=base_ms+out_frames*1000/OUT_RATE;
        if(cmd_seek>=0)pos=cmd_seek;
        long long length=st_len_ms>0?st_len_ms:fallback_len_ms;
        if(length-pos<=15000)result=dec_has_cache(dec)?2:1;
    }
    pthread_mutex_unlock(&mtx);return result;
}
int audio_prefetch_safe(void){
    pthread_mutex_lock(&mtx);
    int ok=running&&!cmd_open&&!cmd_stop&&!st_opening&&!st_seeking&&st_state==A_PLAYING&&!q_eof&&q_frames>=8192;
    pthread_mutex_unlock(&mtx);return ok;
}
int audio_tail_ms(void){
    pthread_mutex_lock(&mtx);
    unsigned frames=out_latency>0?(unsigned)out_latency:0;
    if(ring){frames=ring->wpos-ring->rpos;if(frames>BGM_RING)frames=0;}
    pthread_mutex_unlock(&mtx);return (int)((uint64_t)frames*1000/OUT_RATE);
}
void audio_set_paused(int paused)
{
    pthread_mutex_lock(&mtx);
    cmd_paused = !!paused;
    if (!cmd_open && !st_opening && st_state != A_STOPPED)
        st_state = paused ? A_PAUSED : A_PLAYING;
    if (ring) ring->paused = paused;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
}

void audio_stop(void)
{
    dec_cancel_pending();
    dec_prefetch_request(NULL,0,NULL);
    pthread_mutex_lock(&mtx);
    queue_clear_locked();
    free(cmd_path); cmd_path = NULL;
    cmd_open = 0;
    cmd_stop = 1;
    st_loading=0;
    finished_flag = error_flag = 0;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
}

void audio_seek(int ms)
{
    pthread_mutex_lock(&mtx);
    if (cmd_open) cmd_start_ms = ms < 0 ? 0 : ms;
    else cmd_seek = ms < 0 ? 0 : ms;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
}

int audio_state(void)
{
    pthread_mutex_lock(&mtx);
    int s = cmd_stop?A_STOPPED:(cmd_open||st_opening) ? (cmd_paused ? A_PAUSED : A_PLAYING) : st_state;
    pthread_mutex_unlock(&mtx);
    return s;
}

int audio_pause_requested(void)
{
    pthread_mutex_lock(&mtx);
    int paused=cmd_paused;
    pthread_mutex_unlock(&mtx);return paused;
}

int audio_buffering(void)
{
    pthread_mutex_lock(&mtx);
    int loading=st_loading&&!cmd_stop;
    pthread_mutex_unlock(&mtx);
    return loading;
}

int audio_pos_ms(void)
{
    pthread_mutex_lock(&mtx);
    long long p = st_loading?0:cmd_open ? cmd_start_ms : base_ms + out_frames * 1000 / OUT_RATE - (long long)out_latency * 1000 / OUT_RATE;
    if (cmd_seek >= 0) p = cmd_seek;
    else if(st_seeking&&!cmd_open&&!cmd_stop)p=seeking_ms;
    pthread_mutex_unlock(&mtx);
    if (p < 0) p = 0;
    return (int)p;
}

int audio_len_ms(void)
{
    pthread_mutex_lock(&mtx);
    int l = (int)st_len_ms;
    pthread_mutex_unlock(&mtx);
    return l;
}

int audio_take_finished(void)
{
    pthread_mutex_lock(&mtx);
    int f = finished_flag;
    finished_flag = 0;
    pthread_mutex_unlock(&mtx);
    return f;
}

int audio_take_error(void)
{
    pthread_mutex_lock(&mtx);
    int f = error_flag;
    error_flag = 0;
    pthread_mutex_unlock(&mtx);
    return f;
}

void audio_stream_info(int *rate, int *channels, int *kbps)
{
    pthread_mutex_lock(&mtx);
    *rate = st_rate; *channels = st_ch; *kbps = st_kbps;
    pthread_mutex_unlock(&mtx);
}

static void update_gains(void)
{
    float g = vol_v / 100.f;
    g = g * g;  // perceptual curve
    float l = g, r = g;
    if (bal_v > 0) l *= 1.f - bal_v / 100.f;
    if (bal_v < 0) r *= 1.f + bal_v / 100.f;
    gain_l = l; gain_r = r;
}

void audio_set_ambient_fade(float gain) {
    pthread_mutex_lock(&mtx);ambient_fade=gain<0?0:gain>1?1:gain;pthread_mutex_unlock(&mtx);
}
void audio_set_volume(int v) { pthread_mutex_lock(&mtx);vol_v = v < 0 ? 0 : v > 100 ? 100 : v; update_gains();pthread_mutex_unlock(&mtx); }
void audio_set_balance(int b) { pthread_mutex_lock(&mtx);bal_v = b < -100 ? -100 : b > 100 ? 100 : b; update_gains();pthread_mutex_unlock(&mtx); }

void audio_set_eq(int on, float preamp_db, const float bands_db[EQ_BANDS])
{
    pthread_mutex_lock(&eq_mtx);
    eq_on = on;
    eq_pre_db = preamp_db;
    memcpy(eq_db, bands_db, sizeof eq_db);
    eq_dirty = 1;
    pthread_mutex_unlock(&eq_mtx);
}

int audio_get_wave(float *out, int n)
{
    if (n > WAVE_N / 2) n = WAVE_N / 2;
    pthread_mutex_lock(&mtx);
    int latency=out_latency;
    unsigned end = wave_w - (unsigned)latency;
    for (int i = 0; i < n; i++) out[i] = wave[(end - n + i) & (WAVE_N - 1)];
    pthread_mutex_unlock(&mtx);
    return n;
}

void audio_stream_title(char *out,int cap)
{
    if (!out || cap<=0) return;
    pthread_mutex_lock(&mtx);
    snprintf(out,(size_t)cap,"%s",st_title);
    pthread_mutex_unlock(&mtx);
}

void audio_last_error(char *out,int cap) {
    if(!out || cap<=0) return;
    pthread_mutex_lock(&mtx);
    snprintf(out,(size_t)cap,"%s",st_error);
    pthread_mutex_unlock(&mtx);
}
