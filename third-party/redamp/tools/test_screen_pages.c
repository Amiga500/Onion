/* Runs the real device screen code against a fake two-page framebuffer. */
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
#include "mi_sys.h"
#include "mi_gfx.h"
#define W 64
#define H 48
static uint32_t fb[W*H*3];
static unsigned shown;
static int bad;
static uint32_t top(void){return fb[shown*W];}
static uint32_t want_picture;
static void check(void){if(want_picture&&top()!=want_picture)bad=1;}
static int fake_open(const char *p,int f){(void)f;return strcmp(p,"/dev/fb0")?-1:100;}
static int fake_close(int fd){(void)fd;return 0;}
static int fake_ioctl(int fd,unsigned long r,...){
    (void)fd;va_list a;va_start(a,r);void *v=va_arg(a,void*);va_end(a);
    if(r==FBIOGET_FSCREENINFO)((struct fb_fix_screeninfo*)v)->smem_start=0;
    else{
        struct fb_var_screeninfo *s=v;
        if(r==FBIOGET_VSCREENINFO){memset(s,0,sizeof *s);s->xres=W;s->yres=H;s->yres_virtual=H;s->yoffset=shown;}
        else shown=s->yoffset;
    }
    return 0;
}
int MI_SYS_Init(void){return 0;} int MI_SYS_Exit(void){return 0;}
int MI_GFX_Open(void){return 0;} int MI_GFX_Close(void){return 0;}
int MI_SYS_MMA_Alloc(void *n,unsigned s,MI_PHY *p){(void)n;*p=(MI_PHY)(uintptr_t)malloc(s);return 0;}
int MI_SYS_MMA_Free(MI_PHY p){free((void*)(uintptr_t)p);return 0;}
int MI_SYS_Mmap(MI_PHY p,unsigned s,void **v,int c){(void)s;(void)c;*v=(void*)(uintptr_t)p;return 0;}
int MI_SYS_Munmap(void *v,unsigned s){(void)v;(void)s;return 0;}
int MI_SYS_FlushInvCache(void *v,unsigned s){(void)v;(void)s;return 0;}
int MI_SYS_MemsetPa(MI_PHY p,unsigned v,unsigned n){memset((char*)fb+p,(int)v,n);check();return 0;}
int MI_GFX_WaitAllDone(int w,MI_U16 f){(void)w;(void)f;return 0;}
int MI_GFX_BitBlit(MI_GFX_Surface_t *s,MI_GFX_Rect_t *a,MI_GFX_Surface_t *d,MI_GFX_Rect_t *b,MI_GFX_Opt_t *o,MI_U16 *f){
    (void)a;(void)b;(void)o;(void)f;
    memcpy((char*)fb+d->phyAddr,(void*)(uintptr_t)s->phyAddr,W*H*4);check();return 0;
}
#define open fake_open
#define close fake_close
#define ioctl fake_ioctl
#include "../third_party/mini2d.c"

static int run(unsigned page,int frames){
    const uint32_t launcher=0xff0000aau;
    for(int i=0;i<W*H*3;i++)fb[i]=0xff111111u;
    for(int i=0;i<W*H;i++)fb[page*W+i]=launcher;
    shown=page;bad=0;cur=0;frame_no=0;quitting=0;job=-1;
    /* A page beyond our two cannot be kept, only cleared. */
    want_picture=page>H?0:launcher;
    if(m2d_init(W,H)!=0)return 1;
    if(want_picture&&top()!=launcher){printf("page %u: launcher picture lost at start\n",page);return 1;}
    uint32_t last=launcher;
    want_picture=0;
    for(int i=0;i<frames;i++){last=0xff000001u+(unsigned)i;m2d_clear(m2d_backbuffer(),last,0);m2d_present();}
    /* Let the last frame reach the screen, then nothing else may show. */
    pthread_mutex_lock(&mtx);while(job>=0)pthread_cond_wait(&cv,&mtx);pthread_mutex_unlock(&mtx);
    if(frames)want_picture=last;
    m2d_quit();
    if(bad||(want_picture&&top()!=last)||(frames&&shown!=0)){
        printf("page %u, %d frames: shows %08x at line %u, expected %08x\n",page,frames,top(),shown,last);return 1;}
    return 0;
}
int main(void){
    int fail=0;
    for(int frames=0;frames<5;frames++)for(unsigned page=0;page<=2*H;page+=H)fail|=run(page,frames);
    if(!fail)puts("launcher picture kept at start, last picture kept at exit on page 0: PASS");
    return fail;
}
