/* Exercise the real two-worker engine with a deterministic decoder, including
 * a stalled producer, queue drain, clipping and rapid playback commands. */
#define _DEFAULT_SOURCE
#include "audio.h"
#include "decode.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
struct decoder { int pos,len,rate,reads,stall,seek_stall; float sign; };
static atomic_int entered,release_read,open_count,scrobbles;
static void count_scrobble(const char *p,int duration,time_t started){
    assert(((!strcmp(p,"scrobble")&&duration==40)||(!strcmp(p,"scrobble-long")&&duration==600))&&started>0);
    atomic_fetch_add(&scrobbles,1);
}
int radio_is_url(const char *p){return p&&!strncmp(p,"http://",7);}
void dec_prefetch_request(const char *p,int r,int (*g)(void)){(void)p;(void)r;(void)g;}
void dec_prefetch_shutdown(void){}
int dec_has_cache(const decoder *d){(void)d;return 0;}
void dec_close_transition(decoder *d){dec_close(d);}
decoder *dec_open_transition(const char *p,dec_info *i){return dec_open(p,i);}
void dec_cancel_pending(void){atomic_store(&release_read,1);}
void dec_error_message(char *out,int cap){snprintf(out,cap,"mock error");}
void dec_radio_title(decoder *d,char *out,int cap){(void)d;if(cap)out[0]=0;}
void dec_close(decoder *d){free(d);}
int64_t dec_seek(decoder *d,int64_t f){if(d->seek_stall){atomic_store(&entered,1);while(!atomic_load(&release_read))usleep(1000);}if(f<0||f>d->len)return -1;d->pos=(int)f;return f;}
decoder *dec_open(const char *path,dec_info *info)
{
    decoder *d=calloc(1,sizeof *d);assert(d);
    d->rate=strstr(path,"high")?384000:48000;
    d->len=strstr(path,"scrobble-long")?600*48000:strstr(path,"scrobble")?40*48000:strstr(path,"long")?96000:48000+123;
    d->sign=strstr(path,"negative")?-.25f:strstr(path,"clip")?1.5f:.25f;
    atomic_fetch_add(&open_count,1);
    d->seek_stall=strstr(path,"slowseek")!=NULL;
    d->stall=strstr(path,"stall")!=NULL;
    if(d->stall){atomic_store(&entered,0);atomic_store(&release_read,0);}
    *info=(dec_info){d->rate,2,128,d->len};return d;
}
int dec_read(decoder *d,float *out,int frames)
{
    if(d->stall&&++d->reads==5){
        atomic_store(&entered,1);
        while(!atomic_load(&release_read))usleep(1000);
    }
    if(frames>d->len-d->pos)frames=d->len-d->pos;
    for(int i=0;i<frames;i++){
        float x=d->sign;
        if(d->len==96000&&d->pos+i>=48000)x=-x;
        out[2*i]=out[2*i+1]=x;
    }
    d->pos+=frames;return frames;
}
static void finish(void)
{
    for(int i=0;i<5000;i++){
        assert(!audio_take_error());
        if(audio_take_finished())return;
        usleep(1000);
    }
    assert(!"EOF timed out");
}
static void at_least(int pos)
{
    for(int i=0;i<3000&&audio_pos_ms()<pos;i++)usleep(1000);
    assert(audio_pos_ms()>=pos);
}
static int read_wav(const char *path,int16_t *samples,int cap)
{
    FILE *f=fopen(path,"rb");assert(f);assert(fseek(f,44,SEEK_SET)==0);
    int n=(int)fread(samples,4,(size_t)cap,f);assert(fgetc(f)==EOF);fclose(f);return n;
}
int main(int argc,char **argv)
{
    assert(argc==2);char path[]="/tmp/redamp-pcm-XXXXXX";int fd=mkstemp(path);assert(fd>=0);close(fd);
    setenv("MA_WAV_OUT",path,1);setenv("MA_AUDIO_DIAG","1",1);
    if(!strcmp(argv[1],"drain")||!strcmp(argv[1],"high")||!strcmp(argv[1],"clip"))setenv("MA_FAST","1",1);else unsetenv("MA_FAST");
    if(!strcmp(argv[1],"scrobble")){unsetenv("MA_WAV_OUT");setenv("MA_FAST","1",1);setenv("MA_NO_DSP","1",1);}
    audio_init();audio_set_volume(100);
    static int16_t samples[100000*2];
    if(!strcmp(argv[1],"scrobble")){
        audio_set_scrobble(count_scrobble);
        audio_play_file("finite",0,0);finish();assert(!atomic_load(&scrobbles));
        audio_play_file("scrobble",39000,1);usleep(30000);
        assert(!atomic_load(&scrobbles));audio_set_paused(0);finish();assert(!atomic_load(&scrobbles));
        audio_play_file("scrobble",0,0);finish();assert(atomic_load(&scrobbles)==1);
        audio_play_transition("scrobble",0,0);finish();assert(atomic_load(&scrobbles)==2);
        /* Only 250 seconds delivered from a 600-second track: four-minute cap. */
        audio_play_file("scrobble-long",350000,0);finish();assert(atomic_load(&scrobbles)==3);
        audio_set_scrobble(NULL);audio_play_file("scrobble",0,0);finish();assert(atomic_load(&scrobbles)==3);
        audio_quit();
    }else if(!strcmp(argv[1],"drain")){
        audio_play_file("finite",0,0);finish();assert(audio_pos_ms()==1002);audio_quit();
        int n=read_wav(path,samples,100000);assert(n==48123);
        for(int i=0;i<n*2;i++)assert(samples[i]==8192);
    }else if(!strcmp(argv[1],"stall")){
        audio_play_file("stall",0,0);
        for(int i=0;i<3000&&!atomic_load(&entered);i++)usleep(1000);
        assert(atomic_load(&entered));at_least(42);int before=audio_pos_ms();
        usleep(70000);assert(audio_pos_ms()>before); /* output proceeds during decoder stall */
        atomic_store(&release_read,1);finish();audio_quit();
        assert(read_wav(path,samples,100000)==48123);
    }else if(!strcmp(argv[1],"pressure")){
        unsigned long long before=audio_watch_pressure(1);
        audio_play_file("stall",0,0);
        for(int i=0;i<3000&&!atomic_load(&entered);i++)usleep(1000);
        assert(atomic_load(&entered));
        for(int i=0;i<3000&&audio_pressure_count()-before<2;i++)usleep(1000);
        assert(audio_pressure_count()-before>=2);
        atomic_store(&release_read,1);finish();audio_quit();
        assert(read_wav(path,samples,100000)==48123);
    }else if(!strcmp(argv[1],"wave")){
        float a[128],b[128];audio_set_wave_enabled(0);
        audio_play_file("long",0,0);at_least(200);audio_get_wave(a,128);
        for(int i=0;i<128;i++)assert(a[i]==0);
        audio_set_wave_enabled(1);at_least(500);audio_get_wave(a,128);
        for(int i=0;i<128;i++)assert(a[i]==.25f);
        audio_set_wave_enabled(0);at_least(1300);audio_get_wave(b,128);
        assert(!memcmp(a,b,sizeof a));finish();audio_quit();
    }else if(!strcmp(argv[1],"seek")){
        audio_play_file("long",0,0);at_least(100);audio_set_paused(1);usleep(90000);
        int paused=audio_pos_ms();usleep(80000);assert(audio_pos_ms()==paused);
        audio_seek(1000);usleep(60000);assert(audio_pos_ms()==1000);
        audio_set_paused(0);finish();audio_quit();
        int n=read_wav(path,samples,100000);assert(n>48000&&n<60000);
        for(int i=n-48000;i<n;i++)assert(samples[2*i]==-8192&&samples[2*i+1]==-8192);
    }else if(!strcmp(argv[1],"failed-seek")){
        audio_play_file("finite",0,0);at_least(100);
        audio_seek(9000);finish();audio_quit();
        assert(read_wav(path,samples,100000)==48123);
    }else if(!strcmp(argv[1],"switch")){
        audio_play_file("long",0,0);at_least(100);
        audio_play_file("negative",0,0);finish();assert(!audio_take_error());audio_quit();
        int n=read_wav(path,samples,100000);assert(n>48123&&n<60000);
        for(int i=n-48123;i<n;i++)assert(samples[2*i]==-8192&&samples[2*i+1]==-8192);
    }else if(!strcmp(argv[1],"slowseek")){
        audio_play_file("long-slowseek",0,0);at_least(100);
        atomic_store(&release_read,0);audio_seek(1000);
        for(int i=0;i<3000&&!atomic_load(&entered);i++)usleep(1000);
        assert(atomic_load(&entered));
        /* These calls would deadlock under the previous shared mutex. */
        assert(audio_pos_ms()==1000);audio_set_paused(1);assert(audio_state()==A_PAUSED);
        audio_play_file("negative",0,0);finish();audio_quit();
        int n=read_wav(path,samples,100000);assert(n>=48123&&n<60000);
        for(int i=n-48123;i<n;i++)assert(samples[2*i]==-8192&&samples[2*i+1]==-8192);
    }else if(!strcmp(argv[1],"live-end")){
        audio_play_file("http://finite",0,0);at_least(100);
        int err=0;for(int i=0;i<4000&&!err;i++){assert(!audio_take_finished());err=audio_take_error();usleep(1000);}
        assert(err&&audio_state()==A_STOPPED&&!audio_take_finished()&&!audio_take_error());audio_quit();
    }else if(!strcmp(argv[1],"paused-live")){
        audio_play_file("http://long",0,0);at_least(100);assert(atomic_load(&open_count)==1);
        audio_set_paused(1);audio_play_file("http://long",0,1);usleep(250000);
        assert(audio_state()==A_PAUSED&&atomic_load(&open_count)==1);
        audio_set_paused(0);for(int i=0;i<1000&&atomic_load(&open_count)<2;i++)usleep(1000);
        assert(atomic_load(&open_count)==2);audio_stop();audio_quit();
    }else if(!strcmp(argv[1],"clip")){
        audio_play_file("clip",0,0);finish();audio_quit();
        int n=read_wav(path,samples,100000);assert(n==48123);
        for(int i=0;i<n*2;i++)assert(samples[i]==32767);
    }else if(!strcmp(argv[1],"high")){
        audio_play_file("high",0,0);finish();audio_quit();
        int n=read_wav(path,samples,100000);assert(n==6016); /* ceil(48123/8) */
    }else assert(!"unknown test");
    unlink(path);printf("PCM %s: PASS\n",argv[1]);return 0;
}
