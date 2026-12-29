#include "album_art.h"
#include "cover_paths.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "stb_image.h"

static int allocations;
m2d_surf *m2d_surface_new(int w,int h){allocations++;m2d_surf *s=calloc(1,sizeof *s);if(!s)return NULL;
 s->w=w;s->h=h;s->px=calloc((size_t)w*h,4);if(!s->px){free(s);return NULL;}return s;}
void m2d_surface_free(m2d_surf *s){if(s){free(s->px);free(s);}}
static void decode_hook(void);
void m2d_surface_upload_rgba(m2d_surf *s,const unsigned char *rgba,int w,int h){
 decode_hook();
 for(int i=0;i<w*h;i++)s->px[i]=0xff000000|(uint32_t)rgba[i*4]<<16|(uint32_t)rgba[i*4+1]<<8|rgba[i*4+2];
}
void m2d_clear(m2d_surf *s,uint32_t argb,int c) {(void)s;(void)argb;(void)c;}
void m2d_blit(m2d_surf *src,int x,int y,int w,int h,m2d_surf *dst,int dx,int dy,
              int dw,int dh,uint32_t tint,int blend,int flip)
{(void)src;(void)x;(void)y;(void)w;(void)h;(void)dst;(void)dx;(void)dy;
 (void)dw;(void)dh;(void)tint;(void)blend;(void)flip;}
static int resolve(const char *path,char artist[160],char album[160]){
 snprintf(artist,160,"Sample Artist");
 snprintf(album,160,"%s",strstr(path,"second")?"Second Album":strstr(path,"missing")?"Missing Album":"Sample Album");
 return !strstr(path,"mixed/");
}
/* Background loading: a slow decode never holds up the caller. */
static pthread_t ui;
static int gate, uploads, notified; /* gate 1: hold the next decode */
static double clock_s(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void ready(void){assert(!pthread_equal(pthread_self(),ui));__atomic_add_fetch(&notified,1,__ATOMIC_SEQ_CST);}
static void decode_hook(void){
 if(pthread_equal(pthread_self(),ui))return;
 __atomic_add_fetch(&uploads,1,__ATOMIC_SEQ_CST);
 while(__atomic_load_n(&gate,__ATOMIC_SEQ_CST)){struct timespec t={0,1000000};nanosleep(&t,NULL);}
}
static void wait_for(int *value,int n){double end=clock_s()+10;
 while(__atomic_load_n(value,__ATOMIC_SEQ_CST)<n){assert(clock_s()<end);struct timespec t={0,1000000};nanosleep(&t,NULL);}}
static void set_gate(int on){__atomic_store_n(&gate,on,__ATOMIC_SEQ_CST);}
static void background(char **argv){
 ui=pthread_self();album_art_clear();album_art_start(ready);
 /* First cover: nothing yet, then one notification and one change. */
 assert(!album_art_for_track_slot(argv[1],1));wait_for(&notified,1);
 assert(album_art_poll()==1&&album_art_poll()==0);
 m2d_surf *small=album_art_for_track_slot(argv[1],1);assert(small&&small->w==16);
 /* A slow one: the caller returns at once and keeps the old cover. */
 set_gate(1);assert(album_art_for_track_slot(argv[11],1)==small);wait_for(&uploads,2);
 assert(album_art_for_track_slot(argv[11],1)==small&&album_art_poll()==0);
 /* Another track is chosen meanwhile: the late result is not shown. */
 assert(album_art_for_track_slot(argv[3],1)==small);
 set_gate(0);wait_for(&notified,2);assert(album_art_poll()==0);
 assert(album_art_for_track_slot(argv[3],1)==small);
 wait_for(&notified,3);assert(album_art_poll()==1);
 m2d_surf *flac=album_art_for_track_slot(argv[3],1);assert(flac&&flac->w==32);
 /* Back to the shown track before the new one is ready. */
 set_gate(1);assert(album_art_for_track_slot(argv[2],1)==flac);wait_for(&uploads,4);
 assert(album_art_for_track_slot(argv[3],1)==flac);
 set_gate(0);wait_for(&notified,4);assert(album_art_poll()==0&&album_art_for_track_slot(argv[3],1)==flac);
 /* The cache is cleared during a decode: the stale result is dropped, then asked for again. */
 album_art_clear();set_gate(1);assert(!album_art_for_track_slot(argv[11],1));wait_for(&uploads,5);
 album_art_clear();assert(!album_art_for_track_slot(argv[11],1));
 set_gate(0);wait_for(&notified,5);assert(album_art_poll()==0);
 wait_for(&notified,6);assert(album_art_poll()==1);
 assert(album_art_for_track_slot(argv[11],1)->w==256);
 /* A track without a cover blanks the slot; stopping with a job waiting is safe. */
 assert(album_art_for_track_slot(argv[13],1));wait_for(&notified,7);
 assert(album_art_poll()==1&&!album_art_for_track_slot(argv[13],1));
 album_art_for_track_slot(argv[1],0);album_art_for_track_slot(argv[2],1);
 album_art_stop();album_art_clear();
}
int main(int argc,char **argv){assert(argc==14);ui=pthread_self();
 m2d_surf *s=album_art_for_track(argv[1]);assert(s&&s->w==16&&s->h==16);
 assert(album_art_for_track(argv[1])==s);
 int alloc=allocations;
 assert(album_art_for_track(argv[9])==s&&allocations==alloc);
 assert(album_art_for_track_slot(argv[1],1)==s&&allocations==alloc);
 m2d_surf *scaled=album_art_player(argv[1],236);assert(scaled&&scaled->w==236&&scaled->h==236);
 assert(album_art_player(argv[1],236)==scaled);
 alloc=allocations;assert(album_art_player(argv[9],236)==scaled&&allocations==alloc);
 scaled=album_art_player(argv[1],112);assert(scaled&&scaled->w==112&&scaled->h==112);
 scaled=album_art_player(argv[1],236);assert(scaled&&scaled->w==236&&scaled->h==236);
 album_art_clear();
 s=album_art_for_track(argv[2]);assert(s&&s->w==24&&s->h==24);
 alloc=allocations;assert(album_art_for_track(argv[10])==s&&allocations==alloc);album_art_clear();
 s=album_art_for_track(argv[3]);assert(s&&s->w==32&&s->h==32);album_art_clear();
 album_art_set_cache_dir(argv[4]);
 album_art_set_resolver(resolve);
 s=album_art_for_track(argv[5]);assert(s&&s->w==42&&s->h==42);album_art_clear();
 s=album_art_for_track(argv[6]);assert(s&&s->w==35);album_art_clear();
 s=album_art_for_track(argv[7]);assert(s&&s->w==36);album_art_clear();
 assert(!album_art_for_track(argv[8]));album_art_clear();
 album_art_set_resolver(NULL);s=album_art_for_track(argv[11]);assert(s&&s->w==256&&s->h==256);
 alloc=allocations;assert(album_art_for_track(argv[12])==s&&allocations==alloc);
 /* Same external path, changed file stamp: do not keep stale artwork. */
 char cover[1024];snprintf(cover,sizeof cover,"%s",argv[12]);
 char *slash=strrchr(cover,'/');assert(slash);strcpy(slash+1,"cover.jpg");
 FILE *changed=fopen(cover,"ab");assert(changed);fputc(0,changed);fclose(changed);
 assert(album_art_for_track(argv[11])&&allocations==alloc+1);
 assert(!album_art_for_track(argv[13]));album_art_clear();
 background(argv);
 puts("external and embedded art, shared cache, bounded large images, folder-cover priority mixed albums and background loading: PASS");return 0;
}
