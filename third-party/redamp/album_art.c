// Album art: cover.{jpg,jpeg,png}, folder.{jpg,png}, then embedded MP3 APIC / FLAC PICTURE.
// Resolved artwork is shared between tracks and views. Strict caps keep malicious artwork
// from consuming excessive RAM or stalling the 64 MB Miyoo devices.
#include "album_art.h"
#include "stb_image.h"
#include "cover_paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <sys/stat.h>
#include <pthread.h>
#include <unistd.h>
#define ART_INPUT_MAX ALBUM_ART_INPUT_MAX
#define ART_CACHE_COUNT 4
#define ART_SURFACE_MAX 256
static char cache_dir[1024];
static album_art_resolver resolve_album;
void album_art_set_resolver(album_art_resolver resolver){resolve_album=resolver;}
typedef struct { char path[1024]; m2d_surf *source, *large, *small; } art_slot;
static art_slot slots[2];
/* Background loading. art_lock guards the cache, the slots, wanted[] and done.
 * Only the UI thread draws or replaces a slot, and the worker starts no new job
 * before its last result is collected, so a drawn or ready surface is never evicted. */
typedef struct { char path[1024], artist[160], album[160]; int folder_safe; } art_job;
static pthread_mutex_t art_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t art_cv=PTHREAD_COND_INITIALIZER;
static pthread_t art_thread;
static int art_running;
static void (*art_ready)(void);
static art_job wanted[2];
static struct { int ready, slot; unsigned generation; char path[1024]; m2d_surf *source; } done;
static unsigned generation, job_generation; /* generation changes when the cache is cleared */
/* Cache shared by the library and player. External covers use the
 * resolved path and file stamp; embedded covers use exact encoded bytes.
 * At most 3 MiB of compressed embedded images and four small surfaces. */
typedef struct {
    char path[1400];
    struct stat stamp;
    unsigned char *encoded;
    size_t encoded_n;
    m2d_surf *source;
    unsigned long used;
} art_entry;
static art_entry cache[ART_CACHE_COUNT];
static unsigned long clock_tick;
static size_t encoded_total;
static void entry_clear(art_entry *e){
    if(e->source)m2d_surface_free(e->source);
    encoded_total-=e->encoded_n;
    free(e->encoded);
    memset(e,0,sizeof *e);
}
static int entry_pinned(const art_entry *e){
    return e->source&&(e->source==slots[0].source||e->source==slots[1].source);
}
static art_entry *cache_allocate(void){
    art_entry *old=NULL;
    for(int i=0;i<ART_CACHE_COUNT;i++){
        art_entry *e=&cache[i];
        if(!e->source)return e;
        if(!entry_pinned(e)&&(!old||e->used<old->used))old=e;
    }
    if(old)entry_clear(old);
    return old;
}
/* Takes ownership of a decoded surface. Called with art_lock held. */
static art_entry *cache_store(m2d_surf *source){
    art_entry *e=job_generation==generation?cache_allocate():NULL;
    if(e)e->source=source;
    else m2d_surface_free(source); /* cache was cleared while decoding */
    return e;
}
static int same_stamp(const struct stat *a,const struct stat *b){
    return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&a->st_size==b->st_size&&
           a->st_mtim.tv_sec==b->st_mtim.tv_sec&&a->st_mtim.tv_nsec==b->st_mtim.tv_nsec&&
           a->st_ctim.tv_sec==b->st_ctim.tv_sec&&a->st_ctim.tv_nsec==b->st_ctim.tv_nsec;
}
void album_art_set_cache_dir(const char *dir)
{
    snprintf(cache_dir,sizeof cache_dir,"%s",dir?dir:"");
}
static void clear_slot(int i)
{
    art_slot *s=&slots[i];
    if(s->large)m2d_surface_free(s->large);
    if(s->small)m2d_surface_free(s->small);
    memset(s,0,sizeof *s);
}
void album_art_clear_slot(int index){
    if(index<0||index>1)return;
    pthread_mutex_lock(&art_lock);
    clear_slot(index);wanted[index].path[0]=0;
    pthread_mutex_unlock(&art_lock);
}
void album_art_clear(void){
    pthread_mutex_lock(&art_lock);
    for(int i=0;i<2;i++){clear_slot(i);wanted[i].path[0]=0;}
    for(int i=0;i<ART_CACHE_COUNT;i++)entry_clear(&cache[i]);
    generation++;
    pthread_mutex_unlock(&art_lock);
}

static uint32_t be32(const unsigned char *p){return (uint32_t)p[0]<<24|(uint32_t)p[1]<<16|(uint32_t)p[2]<<8|p[3];}
static uint32_t sync32(const unsigned char *p){return ((uint32_t)p[0]&127)<<21|((uint32_t)p[1]&127)<<14|((uint32_t)p[2]&127)<<7|((uint32_t)p[3]&127);}
static int decode_img(const unsigned char *bytes,size_t n,m2d_surf **out)
{
    if(n<16||n>ART_INPUT_MAX)return 0;
    int w=0,h=0,ch=0;
    if(!stbi_info_from_memory(bytes,(int)n,&w,&h,&ch)||w<1||h<1||
       w>ALBUM_ART_DIM_MAX||h>ALBUM_ART_DIM_MAX||
       (size_t)w*h>ALBUM_ART_PIXELS_MAX)return 0;
    unsigned char *rgba=stbi_load_from_memory(bytes,(int)n,&w,&h,&ch,4);
    if(!rgba)return 0;
    int ok=1;
    if(out){
        int dw=w,dh=h,max=w>h?w:h;
        unsigned char *small=NULL;
        if(max>ART_SURFACE_MAX){
            dw=w*ART_SURFACE_MAX/max;dh=h*ART_SURFACE_MAX/max;
            if(dw<1)dw=1;
            if(dh<1)dh=1;
            small=malloc((size_t)dw*dh*4);
            if(!small){stbi_image_free(rgba);return 0;}
            /* Area average before upload: no full-sized UI surface. */
            for(int y=0;y<dh;y++)for(int x=0;x<dw;x++){
                int x0=x*w/dw,x1=(x+1)*w/dw,y0=y*h/dh,y1=(y+1)*h/dh;
                unsigned sum[4]={0};unsigned count=(unsigned)(x1-x0)*(y1-y0);
                for(int yy=y0;yy<y1;yy++)for(int xx=x0;xx<x1;xx++){
                    const unsigned char *p=rgba+((size_t)yy*w+xx)*4;
                    for(int c=0;c<4;c++)sum[c]+=p[c];
                }
                for(int c=0;c<4;c++)small[((size_t)y*dw+x)*4+c]=(unsigned char)(sum[c]/count);
            }
        }
        *out=m2d_surface_new(dw,dh);ok=*out!=NULL;
        if(ok)m2d_surface_upload_rgba(*out,small?small:rgba,dw,dh);
        free(small);
    }
    stbi_image_free(rgba);return ok;
}
static int decode_embedded(const unsigned char *bytes,size_t n,m2d_surf **out){
    if(!out)return decode_img(bytes,n,NULL); /* downloader owns no UI cache */
    if(n<16||n>ART_INPUT_MAX)return 0;
    pthread_mutex_lock(&art_lock);
    for(int i=0;i<ART_CACHE_COUNT;i++){
        art_entry *e=&cache[i];
        if(e->encoded&&e->encoded_n==n&&!memcmp(e->encoded,bytes,n)){
            e->used=++clock_tick;*out=e->source;
            pthread_mutex_unlock(&art_lock);return 1;
        }
    }
    pthread_mutex_unlock(&art_lock);
    m2d_surf *source=NULL;
    if(!decode_img(bytes,n,&source))return 0;
    pthread_mutex_lock(&art_lock);
    art_entry *e=cache_store(source);
    if(!e){pthread_mutex_unlock(&art_lock);return 0;}
    /* Drop older encoded keys as needed, retaining any displayed surface. */
    while(encoded_total+n>ART_INPUT_MAX){
        art_entry *old=NULL;
        for(int i=0;i<ART_CACHE_COUNT;i++)
            if(cache[i].encoded&&(!old||cache[i].used<old->used))old=&cache[i];
        if(!old)break;
        encoded_total-=old->encoded_n;free(old->encoded);old->encoded=NULL;old->encoded_n=0;
    }
    e->encoded=malloc(n);
    if(e->encoded){memcpy(e->encoded,bytes,n);e->encoded_n=n;encoded_total+=n;}
    e->used=++clock_tick;*out=e->source;
    pthread_mutex_unlock(&art_lock);return 1;
}
static int load_file(const char *path,m2d_surf **out)
{
    struct stat st;if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<16||st.st_size>ART_INPUT_MAX)return 0;
    pthread_mutex_lock(&art_lock);
    for(int i=0;i<ART_CACHE_COUNT;i++){
        art_entry *e=&cache[i];
        if(e->source&&e->path[0]&&!strcmp(e->path,path)&&same_stamp(&e->stamp,&st)){
            e->used=++clock_tick;*out=e->source;
            pthread_mutex_unlock(&art_lock);return 1;
        }
    }
    pthread_mutex_unlock(&art_lock);
    FILE *f=fopen(path,"rb");if(!f)return 0;
    size_t n=(size_t)st.st_size;
    unsigned char *data=malloc(n);int ok=0;
    m2d_surf *source=NULL;
    struct stat after;
    if(data&&fread(data,1,n,f)==n&&!fstat(fileno(f),&after)&&same_stamp(&st,&after)){
        if(decode_img(data,n,&source)){
            pthread_mutex_lock(&art_lock);
            art_entry *e=cache_store(source);
            if(e){
                snprintf(e->path,sizeof e->path,"%s",path);
                e->stamp=st;e->used=++clock_tick;*out=e->source;ok=1;
            }
            pthread_mutex_unlock(&art_lock);
        }
    }
    free(data);fclose(f);return ok;
}
static int load_apic(const unsigned char *d,size_t n,m2d_surf **out)
{
    // APIC payload: encoding byte, nul-terminated MIME, picture type,
    // description in encoding-dependent format, then image data.
    if(n<12)return 0;
    int enc=d[0];size_t p=1;
    while(p<n&&d[p])p++;
    if(++p>=n)return 0;
    p++; // picture type
    if(enc==0||enc==3){while(p<n&&d[p])p++;p++;}
    else if(enc==1||enc==2){while(p+1<n&&(d[p]||d[p+1]))p+=2;p+=2;}
    else return 0;
    if(p>=n)return 0;
    return decode_embedded(d+p,n-p,out);
}
static int from_mp3(const char *path,m2d_surf **out)
{
    FILE *f=fopen(path,"rb");if(!f)return 0;
    unsigned char h[10];
    if(fread(h,1,10,f)!=10||memcmp(h,"ID3",3)||(h[3]!=3&&h[3]!=4)) {fclose(f);return 0;}
    uint32_t len=sync32(h+6);
    if(len>ART_INPUT_MAX+1024*128){fclose(f);return 0;}
    unsigned char *buf=malloc(len);
    if(!buf||fread(buf,1,len,f)!=len){free(buf);fclose(f);return 0;}
    fclose(f);
    int s=0;
    size_t p=0;
    while(p+10<=len){
        const unsigned char *q=buf+p;
        uint32_t n=h[3]==4?sync32(q+4):be32(q+4);
        if(!q[0]||n>len-p-10)break;
        if(!memcmp(q,"APIC",4)&&n<=ART_INPUT_MAX){s=load_apic(q+10,n,out);if(s)break;}
        p+=10+n;
    }
    free(buf);return s;
}
static int flac_picture(const unsigned char *data,size_t len,m2d_surf **out)
{
    // Picture block: type, mime length + data, description length + data,
    // width/height/depth/colors, data length + data.
    if(len<32)return 0;
    size_t p=4;
    for(int i=0;i<2;i++){
        if(p+4>len)return 0;
        uint32_t n=be32(data+p);p+=4;
        if(n>len-p)return 0;
        p+=n;
    }
    if(p+20>len)return 0;
    p+=16;
    uint32_t size=be32(data+p);p+=4;
    if(size>len-p||size>ART_INPUT_MAX)return 0;
    return decode_embedded(data+p,size,out);
}
static int from_flac(const char *path,m2d_surf **out)
{
    FILE *f=fopen(path,"rb");if(!f)return 0;
    char magic[4];if(fread(magic,1,4,f)!=4||memcmp(magic,"fLaC",4)){fclose(f);return 0;}
    int s=0;
    for(int b=0;b<64;b++){
        unsigned char h[4];if(fread(h,1,4,f)!=4)break;
        uint32_t n=(uint32_t)h[1]<<16|(uint32_t)h[2]<<8|h[3];
        if((h[0]&127)==6 && n<=ART_INPUT_MAX){
            unsigned char *data=malloc(n);
            if(data&&fread(data,1,n,f)==n)s=flac_picture(data,n,out);
            free(data);if(s)break;
        }else if(fseek(f,n,SEEK_CUR))break;
        if(h[0]&128)break;
    }
    fclose(f);return s;
}
static void resolve_job(const char *path,art_job *job)
{
    job->artist[0]=job->album[0]=0;
    job->folder_safe=resolve_album?resolve_album(path,job->artist,job->album):1;
    snprintf(job->path,sizeof job->path,"%s",path);
}
static m2d_surf *load_track_image(const art_job *job)
{
    const char *path=job->path,*artist=job->artist,*album=job->album;
    const char *names[]={"cover.jpg","cover.jpeg","cover.png","folder.jpg","folder.png",
                         "front.jpg","front.png",NULL};
    char full[1400];
    for(int i=0;job->folder_safe&&names[i];i++) {
        if(cover_folder_image(path,names[i],full,sizeof full)) {
            m2d_surf *found=NULL;load_file(full,&found);
            if(found)return found;
        }
    }
    /* A tagged track's own image takes priority over downloaded art. */
    const char *ext=strrchr(path,'.');
    m2d_surf *embedded=NULL;
    if(ext&&!strcasecmp(ext,".mp3"))from_mp3(path,&embedded);
    else if(ext&&!strcasecmp(ext,".flac"))from_flac(path,&embedded);
    if(embedded)return embedded;
    if(cover_album_folder_image(path,artist,album,full,sizeof full)) {
        m2d_surf *found=NULL;load_file(full,&found);if(found)return found;
    }
    if(cover_cache_path(artist,album,cache_dir,full,sizeof full)) {
        m2d_surf *found=NULL;load_file(full,&found);
        if(found)return found;
    }
    return NULL;
}
/* Leave the old source pinned while resolving the new track. Retain the
 * scaled player surfaces if both tracks have the same artwork. */
static void slot_set(int slot,const char *path,m2d_surf *source)
{
    art_slot *s=&slots[slot];
    if(source!=s->source)clear_slot(slot);
    snprintf(s->path,sizeof s->path,"%s",path);
    s->source=source;
}
/* Resolve tags on the UI thread, which owns the library; read and decode here. */
static void *art_worker(void *arg)
{
    (void)arg;
#ifndef M2D_HOST
    (void)!nice(5); /* per-thread on Linux; keep audio and UI ahead */
#endif
    pthread_mutex_lock(&art_lock);
    for(;;){
        while(art_running&&(done.ready||(!wanted[0].path[0]&&!wanted[1].path[0])))
            pthread_cond_wait(&art_cv,&art_lock);
        if(!art_running)break;
        int slot=wanted[1].path[0]?1:0; /* the playing track goes first */
        art_job job=wanted[slot];
        job_generation=generation;
        pthread_mutex_unlock(&art_lock);
        m2d_surf *source=load_track_image(&job);
        pthread_mutex_lock(&art_lock);
        done.slot=slot;done.generation=job_generation;done.source=source;
        memcpy(done.path,job.path,sizeof done.path);done.ready=1;
        art_ready();
    }
    pthread_mutex_unlock(&art_lock);
    return NULL;
}
void album_art_start(void (*ready)(void))
{
    if(art_running||!ready)return;
    art_ready=ready;art_running=1;
    /* On failure, artwork keeps loading on the calling thread. */
    if(pthread_create(&art_thread,NULL,art_worker,NULL)!=0)art_running=0;
}
void album_art_stop(void)
{
    pthread_mutex_lock(&art_lock);
    int join=art_running;art_running=0;done.ready=0;
    pthread_cond_signal(&art_cv);
    pthread_mutex_unlock(&art_lock);
    if(join)pthread_join(art_thread,NULL);
    done.ready=0;
}
int album_art_poll(void)
{
    int changed=0;
    pthread_mutex_lock(&art_lock);
    if(done.ready){
        art_job *want=&wanted[done.slot];
        /* Drop a result for a track we have already left, or a cleared cache. */
        if(done.generation==generation&&!strcmp(want->path,done.path)){
            slot_set(done.slot,done.path,done.source);
            want->path[0]=0;changed=1;
        }
        done.ready=0;pthread_cond_signal(&art_cv);
    }
    pthread_mutex_unlock(&art_lock);
    return changed;
}
/* Slot 0 belongs to library selection; slot 1 to the actual playing track.
 * While a new cover loads in the background, the slot keeps its old one. */
m2d_surf *album_art_for_track_slot(const char *path,int slot)
{
    if(slot<0||slot>1||!path||!*path)return NULL;
    art_slot *s=&slots[slot];
    if(!strcmp(s->path,path)){
        if(wanted[slot].path[0]){
            pthread_mutex_lock(&art_lock);wanted[slot].path[0]=0;pthread_mutex_unlock(&art_lock);
        }
        return s->source;
    }
    if(art_running&&!strcmp(wanted[slot].path,path))return s->source;
    art_job job;resolve_job(path,&job);
    if(art_running){
        pthread_mutex_lock(&art_lock);
        wanted[slot]=job;pthread_cond_signal(&art_cv);
        pthread_mutex_unlock(&art_lock);
        return s->source;
    }
    job_generation=generation;
    slot_set(slot,path,load_track_image(&job));
    return s->source;
}
m2d_surf *album_art_for_track(const char *path)
{
    return album_art_for_track_slot(path,0);
}
static m2d_surf *scaled_for_player(int sz)
{
    art_slot *s=&slots[1];
    m2d_surf **dst=sz>=100?&s->large:&s->small;
    if(*dst&&((*dst)->w!=sz||(*dst)->h!=sz)){m2d_surface_free(*dst);*dst=NULL;}
    if(!s->source)return NULL;
    if(!*dst) {
        *dst=m2d_surface_new(sz,sz);
        if(*dst) {
            m2d_clear(*dst,0xff000000u,0);
            m2d_blit(s->source,0,0,s->source->w,s->source->h,
                     *dst,0,0,sz,sz,0xffffffffu,M2D_REPLACE,0);
        }
    }
    return *dst;
}
m2d_surf *album_art_player(const char *path,int size)
{
    if(size<16||size>256)return NULL;
    if(!album_art_for_track_slot(path,1))return NULL;
    return scaled_for_player(size);
}
/* Use the exact same image checks as playback, but never allocate a UI surface
 * from the downloader thread. Invalid user art is not deleted or overwritten. */
int album_art_embedded_exists(const char *path){
    const char *ext=strrchr(path,'.');
    return ext&&!strcasecmp(ext,".mp3")?from_mp3(path,NULL):
           ext&&!strcasecmp(ext,".flac")?from_flac(path,NULL):0;
}
