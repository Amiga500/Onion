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
struct decoder { int pos,len,rate,reads,stall; float sign; };
static atomic_int entered,release_read;
int radio_is_url(const char *p){(void)p;return 0;}
void dec_cancel_pending(void){atomic_store(&release_read,1);}
void dec_error_message(char *out,int cap){snprintf(out,cap,"mock error");}
void dec_radio_title(decoder *d,char *out,int cap){(void)d;if(cap)out[0]=0;}
void dec_close(decoder *d){free(d);}
int64_t dec_seek(decoder *d,int64_t f){if(f<0||f>d->len)return -1;d->pos=(int)f;return f;}
decoder *dec_open(const char *path,dec_info *info)
{
    decoder *d=calloc(1,sizeof *d);assert(d);
    d->rate=strstr(path,"high")?384000:48000;
    d->len=strstr(path,"long")?96000:48000+123;
    d->sign=strstr(path,"negative")?-.25f:strstr(path,"clip")?1.5f:.25f;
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
    audio_init();audio_set_volume(100);
    static int16_t samples[100000*2];
    if(!strcmp(argv[1],"drain")){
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
