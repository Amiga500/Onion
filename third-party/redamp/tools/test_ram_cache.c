/* Native encoded-file cache must not change decoded audio or seek results. */
#define _DEFAULT_SOURCE
#include "decode.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <stdatomic.h>

static void same(decoder *a,decoder *b,int channels,int limit){
    float x[2048*2],y[2048*2];int total=0;
    for(;;){
        int n=dec_read(a,x,2048),m=dec_read(b,y,2048);
        assert(n==m&&n>=0);assert(!memcmp(x,y,(size_t)n*channels*sizeof(float)));
        total+=n;if(!n||total>=limit)break;
    }
    assert(total>0);
}
static int permit(void){return 1;}
static int deny(void){return 0;}
static atomic_int guarded_reads,guard_release;
static int stall(void){
    if(atomic_fetch_add(&guarded_reads,1)>=1){
        while(!atomic_load(&guard_release))usleep(1000);
        return 0;
    }
    return 1;
}
static void wait_prefetch(void){
    for(int i=0;i<300&&!dec_prefetch_ready();i++)usleep(10000);
    assert(dec_prefetch_ready());
}
int main(int argc,char **argv){
    assert(argc>=3);
    char mem[]="/tmp/redamp-mem-XXXXXX";int fd=mkstemp(mem);assert(fd>=0);
    FILE *f=fdopen(fd,"w");assert(f);fputs("MemAvailable: 100000 kB\n",f);assert(!fclose(f));
    assert(!setenv("MA_CACHE_TEST_MEMINFO",mem,1));
    for(int i=1;i<argc-1;i++){
        dec_info ainfo,binfo;dec_set_ram_cache(0);decoder *a=dec_open(argv[i],&ainfo);assert(a);
        dec_set_ram_cache(1);decoder *b=dec_open(argv[i],&binfo);assert(b);
        assert(dec_cached_size(a)==0&&dec_cached_size(b)>0);
        assert(ainfo.samplerate==binfo.samplerate&&ainfo.channels==binfo.channels&&ainfo.frames==binfo.frames);
        same(a,b,ainfo.channels,10000000);
        assert(dec_seek(a,1234)==dec_seek(b,1234));same(a,b,ainfo.channels,8192);
        assert(dec_seek(a,0)==dec_seek(b,0));same(a,b,ainfo.channels,8192);
        dec_close(a);dec_close(b);printf("Cached PCM/seek: %s PASS\n",argv[i]);
    }
    dec_info info;decoder *d=dec_open(argv[argc-1],&info);assert(d&&dec_cached_size(d)==0);dec_close(d);
    f=fopen(mem,"w");assert(f);fputs("MemAvailable: 16000 kB\n",f);assert(!fclose(f));
    d=dec_open(argv[1],&info);assert(d&&dec_cached_size(d)==0);dec_close(d);
    f=fopen(mem,"w");assert(f);fputs("MemFree: 100000 kB\n",f);assert(!fclose(f));
    d=dec_open(argv[1],&info);assert(d&&dec_cached_size(d)>0);dec_close(d);
    /* The completed encoded cache is consumed exactly once, and misses never
       synchronously fill the next track. Verify byte-identical samples. */
    dec_info ainfo,binfo;
    dec_prefetch_request(argv[1],0,deny);assert(!dec_prefetch_ready());
    dec_prefetch_request(argv[1],0,permit);wait_prefetch();
    dec_prefetch_pause(argv[1],0);assert(dec_prefetch_ready());
    dec_prefetch_pause(argv[1],0);assert(dec_prefetch_ready());
    dec_prefetch_request(argv[1],0,permit);assert(dec_prefetch_ready());
    decoder *a=dec_open_transition(argv[1],&ainfo);assert(a&&dec_cached_size(a)>0&&!dec_prefetch_ready());
    decoder *b=dec_open_transition(argv[1],&binfo);assert(b&&!dec_cached_size(b));
    same(a,b,ainfo.channels,8192);dec_close(b);
    dec_prefetch_request(argv[1],1,permit);dec_prefetch_pause(argv[1],1);dec_close_transition(a);assert(dec_prefetch_ready());
    a=dec_open_transition(argv[1],&ainfo);assert(a&&dec_cached_size(a)>0);dec_close(a);
    dec_prefetch_request(argv[1],0,permit);wait_prefetch();
    a=dec_open_transition(argv[2],&ainfo);assert(a&&!dec_cached_size(a)&&!dec_prefetch_ready());dec_close(a);
    dec_prefetch_request(argv[1],0,permit);wait_prefetch();dec_prefetch_pause(argv[2],0);assert(!dec_prefetch_ready());
    dec_prefetch_request(argv[1],0,stall);
    for(int i=0;i<300&&atomic_load(&guarded_reads)<2;i++)usleep(10000);
    assert(atomic_load(&guarded_reads)>=2&&!dec_prefetch_ready());
    dec_prefetch_pause(argv[1],0);atomic_store(&guard_release,1);
    dec_prefetch_request(argv[1],0,permit);wait_prefetch();
    dec_set_ram_cache(0);assert(!dec_prefetch_ready());
    a=dec_open_transition(argv[1],&ainfo);assert(a&&!dec_cached_size(a));dec_close(a);
    dec_prefetch_shutdown();dec_set_ram_cache(1);
    dec_prefetch_request(argv[1],0,permit);wait_prefetch();dec_prefetch_shutdown();assert(!dec_prefetch_ready());
    puts("Prefetch handoff, immediate streaming fallback, Repeat One reuse, pause retention, cancellation/retry and shutdown: PASS");
    unlink(mem);puts("RAM cache size limit, low-memory fallback and legacy MemFree: PASS");return 0;
}
