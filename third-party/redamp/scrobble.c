/* Offline Audioscrobbler 1.1 export. Only the logger worker touches storage. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include "scrobble.h"
#include "meta.h"
#include "version.h"
#define LOG_QUEUE 32
static struct event {char path[2048];int duration;time_t started;} queue[LOG_QUEUE];
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static pthread_t worker;
static int running,stop,head,count;
static char log_path[1024];
static void clean(char *s){for(;*s;s++)if((unsigned char)*s<32||*s==127)*s=' ';}
static void append(const struct event *e){
    track_meta m={0};
    struct stat media;
    if(!stat(e->path,&media)&&S_ISREG(media.st_mode))meta_read(e->path,&m);
    if(!m.artist[0])strcpy(m.artist,"<Untagged>");
    if(!m.title[0]){
        const char *base=strrchr(e->path,'/');base=base?base+1:e->path;
        snprintf(m.title,sizeof m.title,"%.*s",(int)sizeof m.title-1,base);
        char *dot=strrchr(m.title,'.');if(dot&&dot!=m.title)*dot=0;
    }
    clean(m.artist);clean(m.album);clean(m.title);
    /* Rockbox uses zero for players without a valid clock. Never invent dates. */
    long long ts=(long long)e->started;
    if(ts<1788220800LL||ts>=2145916800LL)ts=0;
    int fd=open(log_path,O_WRONLY|O_CREAT|O_APPEND|O_NOFOLLOW,0600);
    if(fd<0){perror("[scrobble] open");return;}
    struct stat st;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)){close(fd);return;}
    FILE *f=fdopen(fd,"a");if(!f){close(fd);return;}
    int ok=1;
    if(!st.st_size)ok=fprintf(f,"#AUDIOSCROBBLER/1.1\n#TZ/UTC\n#CLIENT/RedAmp " REDAMP_VERSION "\n")>=0;
    if(ok)ok=fprintf(f,"%s\t%s\t%s\t%d\t%d\tL\t%lld\n",m.artist,m.album,m.title,m.track_no>0?m.track_no:0,e->duration,ts)>=0;
    if(fflush(f)||fsync(fd))ok=0;
    if(fclose(f))ok=0;
    if(!ok)fprintf(stderr,"[scrobble] log write failed\n");
}
static void *run(void *arg){
    (void)arg;
#ifndef M2D_HOST
    errno=0;
    if(nice(5)==-1&&errno)fprintf(stderr,"[scrobble] could not lower priority: %s\n",strerror(errno));
#endif
    pthread_mutex_lock(&lock);
    for(;;){
        while(!count&&!stop)pthread_cond_wait(&cv,&lock);
        if(!count&&stop)break;
        struct event e=queue[head];head=(head+1)%LOG_QUEUE;count--;
        pthread_mutex_unlock(&lock);append(&e);pthread_mutex_lock(&lock);
    }
    pthread_mutex_unlock(&lock);return NULL;
}
int scrobble_start(const char *dir){
    if(running)return 1;
    if(snprintf(log_path,sizeof log_path,"%s/.scrobbler.log",dir)>=(int)sizeof log_path)return 0;
    stop=head=count=0;
    running=pthread_create(&worker,NULL,run,NULL)==0;return running;
}
void scrobble_submit(const char *path,int duration,time_t started){
    pthread_mutex_lock(&lock);
    if(running&&!stop&&count<LOG_QUEUE){
        struct event *e=&queue[(head+count)%LOG_QUEUE];
        snprintf(e->path,sizeof e->path,"%s",path);e->duration=duration;e->started=started;
        count++;pthread_cond_signal(&cv);
    }else if(running&&!stop)fprintf(stderr,"[scrobble] log queue full\n");
    pthread_mutex_unlock(&lock);
}
void scrobble_shutdown(void){
    if(!running)return;
    pthread_mutex_lock(&lock);stop=1;pthread_cond_signal(&cv);pthread_mutex_unlock(&lock);
    pthread_join(worker,NULL);running=0;
}
