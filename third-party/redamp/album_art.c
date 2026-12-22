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
#define ART_INPUT_MAX ALBUM_ART_INPUT_MAX
#define ART_CACHE_COUNT 4
#define ART_SURFACE_MAX 256
static char cache_dir[1024];
static album_art_resolver resolve_album;
void album_art_set_resolver(album_art_resolver resolver){resolve_album=resolver;}
typedef struct { char path[1024]; m2d_surf *source, *large, *small; } art_slot;
static art_slot slots[2];
/* UI-thread cache shared by the library and player. External covers use the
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
void album_art_clear_slot(int index){if(index>=0&&index<2)clear_slot(index);}
void album_art_clear(void){clear_slot(0);clear_slot(1);for(int i=0;i<ART_CACHE_COUNT;i++)entry_clear(&cache[i]);}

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
    for(int i=0;i<ART_CACHE_COUNT;i++){
        art_entry *e=&cache[i];
        if(e->encoded&&e->encoded_n==n&&!memcmp(e->encoded,bytes,n)){
            e->used=++clock_tick;*out=e->source;return 1;
        }
    }
    art_entry *e=cache_allocate();
    if(!e||!decode_img(bytes,n,&e->source))return 0;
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
    e->used=++clock_tick;*out=e->source;return 1;
}
static int load_file(const char *path,m2d_surf **out)
{
    struct stat st;if(stat(path,&st)||!S_ISREG(st.st_mode)||st.st_size<16||st.st_size>ART_INPUT_MAX)return 0;
    for(int i=0;i<ART_CACHE_COUNT;i++){
        art_entry *e=&cache[i];
        if(e->source&&e->path[0]&&!strcmp(e->path,path)&&same_stamp(&e->stamp,&st)){
            e->used=++clock_tick;*out=e->source;return 1;
        }
    }
    FILE *f=fopen(path,"rb");if(!f)return 0;
    size_t n=(size_t)st.st_size;
    unsigned char *data=malloc(n);int ok=0;
    art_entry *e=NULL;
    struct stat after;
    if(data&&fread(data,1,n,f)==n&&!fstat(fileno(f),&after)&&same_stamp(&st,&after)){
        e=cache_allocate();
        if(e&&decode_img(data,n,&e->source)){
            snprintf(e->path,sizeof e->path,"%s",path);
            e->stamp=st;e->used=++clock_tick;*out=e->source;ok=1;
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
static m2d_surf *load_track_image(const char *path)
{
    const char *names[]={"cover.jpg","cover.jpeg","cover.png","folder.jpg","folder.png",
                         "front.jpg","front.png",NULL};
    char full[1400],artist[160]={0},album[160]={0};
    int folder_safe=resolve_album?resolve_album(path,artist,album):1;
    for(int i=0;folder_safe&&names[i];i++) {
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
/* Slot 0 belongs to library selection; slot 1 to the actual playing track. */
m2d_surf *album_art_for_track_slot(const char *path,int slot)
{
    if(slot<0||slot>1||!path||!*path)return NULL;
    art_slot *s=&slots[slot];
    if(!strcmp(s->path,path))return s->source;
    /* Leave the old source pinned while resolving the new track. Retain the
     * scaled player surfaces if both tracks have the same artwork. */
    m2d_surf *source=load_track_image(path);
    if(source!=s->source)clear_slot(slot);
    snprintf(s->path,sizeof s->path,"%s",path);
    s->source=source;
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
