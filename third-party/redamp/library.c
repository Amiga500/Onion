// On-demand, bounded music-library index. Only the worker touches a pending list;
// the main thread publishes it on completion. No metadata I/O in the frame loop.
#include "library.h"
#include "meta.h"
#include "decode.h"
#include "playlist.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>

#define LIB_MAX_DEPTH 16
#define LIB_MAX_PATH 1024
#define LIB_CACHE_MAGIC "RA-LIB07"
#define LIB_MAX_CACHE (16u*1024u*1024u)

typedef struct { library_track *v; int n, cap; library_album *albums; int na;
                 library_artist *artists; int nr; } index_data;
static index_data active, pending;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread;
static int running, complete, cancel_scan;
static char scan_root[LIB_MAX_PATH], second_root[LIB_MAX_PATH], cache_file[LIB_MAX_PATH];
static int cache_loaded, cache_current, pending_saved, incremental, scan_error, reused, refreshed;
static const library_track **lookup, **partial_lookup;
static int lookup_count, partial_count;

static char *copy_nonempty(const char *s, const char *fallback)
{
    return strdup(s && *s ? s : fallback);
}
static void free_index(index_data *d)
{
    for (int i=0;i<d->n;i++) {
        free(d->v[i].path); free(d->v[i].title); free(d->v[i].artist); free(d->v[i].album); free(d->v[i].album_artist);
    }
    free(d->v);free(d->albums);free(d->artists);memset(d,0,sizeof *d);
}
static int add(index_data *d, const char *path, const track_meta *m)
{
    if (d->n >= LIB_MAX_TRACKS) return 0;
    if (d->n == d->cap) {
        int nc=d->cap?d->cap*2:128;
        if (nc>LIB_MAX_TRACKS) nc=LIB_MAX_TRACKS;
        library_track *v=realloc(d->v,sizeof *v*(size_t)nc);
        if(!v)return 0;
        d->v=v;d->cap=nc;
    }
    library_track t={0};
    char base[160];meta_display_name(NULL,path,base,sizeof base);
    t.path=strdup(path);
    t.title=copy_nonempty(m->title,base);
    t.artist=copy_nonempty(m->artist,"Unknown Artist");
    t.album=copy_nonempty(m->album,"Unknown Album");
    t.album_artist=copy_nonempty(m->album_artist,m->artist[0]?m->artist:"Unknown Artist");
    t.track_no=m->track_no>0&&m->track_no<=999?m->track_no:0;
    t.disc_no=m->disc_no>0&&m->disc_no<=999?m->disc_no:0;
    t.duration_ms=m->dur_ms;
    if(!t.path||!t.title||!t.artist||!t.album||!t.album_artist) {
        free(t.path);free(t.title);free(t.artist);free(t.album);free(t.album_artist);return 0;
    }
    d->v[d->n++]=t;
    return 1;
}
static int cmp_track(const void *a, const void *b)
{
    const library_track *x=a,*y=b;
    int z=name_cmp(x->album_artist,y->album_artist);if(z)return z;
    z=name_cmp(x->album,y->album);if(z)return z;
    int xd=x->disc_no?x->disc_no:1,yd=y->disc_no?y->disc_no:1;
    if(xd!=yd)return xd<yd?-1:1;
    if((x->track_no>0)!=(y->track_no>0))return x->track_no>0?-1:1;
    if(x->track_no>0&&y->track_no>0&&x->track_no!=y->track_no)
        return x->track_no<y->track_no?-1:1;
    z=name_cmp(x->title,y->title);if(z)return z;
    z=name_cmp(x->path,y->path);return z?z:strcmp(x->path,y->path);
}
static int build_groups(index_data *d)
{
    if(d->n)qsort(d->v,(size_t)d->n,sizeof *d->v,cmp_track);
    if(!d->n)return 1;
    d->albums=calloc((size_t)d->n,sizeof *d->albums);
    d->artists=calloc((size_t)d->n,sizeof *d->artists);
    if(!d->albums||!d->artists)return 0;
    for(int i=0;i<d->n;i++) {
        library_track *t=&d->v[i];
        if(i==0 || name_cmp(t->album_artist,d->v[i-1].album_artist)) {
            library_artist *a=&d->artists[d->nr++];
            a->name=t->album_artist;a->first_album=d->na;
        }
        if(i==0 || name_cmp(t->album_artist,d->v[i-1].album_artist) || name_cmp(t->album,d->v[i-1].album)) {
            library_album *a=&d->albums[d->na++];
            a->artist=t->album_artist;a->album=t->album;a->first=i;
            d->artists[d->nr-1].album_count++;
        }
        d->albums[d->na-1].count++;
    }
    return 1;
}
static int stopped(void)
{
    pthread_mutex_lock(&lock);int out=cancel_scan;pthread_mutex_unlock(&lock);return out;
}
static int cmp_path_ptr(const void *a,const void *b)
{
    const library_track *const *x=a,*const *y=b;
    return strcmp((*x)->path,(*y)->path);
}
static int cmp_track_path(const void *a,const void *b){
    const library_track *x=a,*y=b;return strcmp(x->path,y->path);
}
static int contains_path(const library_track *v,int n,const char *path){
    int lo=0,hi=n;
    while(lo<hi){int mid=lo+(hi-lo)/2,c=strcmp(path,v[mid].path);
        if(!c)return 1;
        if(c<0)hi=mid;else lo=mid+1;
    }return 0;
}
static const library_track *find_cached(const char *path,const library_track **lookup,int lookup_count)
{
    int lo=0,hi=lookup_count;
    while(lo<hi){int mid=lo+(hi-lo)/2;int c=strcmp(path,lookup[mid]->path);
        if(!c)return lookup[mid];
        if(c<0)hi=mid;else lo=mid+1;}
    return NULL;
}
static const library_track *cached_track(const char *path)
{
    const library_track *t=find_cached(path,partial_lookup,partial_count);
    return t&&t->stamp_valid?t:find_cached(path,lookup,lookup_count);
}
static void scan_dir(index_data *d,const char *dir,int depth)
{
    if(depth>LIB_MAX_DEPTH || d->n>=LIB_MAX_TRACKS || stopped())return;
    DIR *dh=opendir(dir);if(!dh){scan_error=1;return;}
    struct dirent *e;
    while(d->n<LIB_MAX_TRACKS && !stopped()) {
        errno=0;e=readdir(dh);if(!e){if(errno)scan_error=1;break;}
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")||e->d_name[0]=='.')continue;
        char path[LIB_MAX_PATH];
        int len=snprintf(path,sizeof path,"%s/%s",dir,e->d_name);
        if(len<0||(size_t)len>=sizeof path)continue;
        struct stat st;
        if(lstat(path,&st)){if(errno!=ENOENT)scan_error=1;continue;} // don't follow symlink loops/off-card paths
        if(S_ISDIR(st.st_mode))scan_dir(d,path,depth+1);
        else if(S_ISREG(st.st_mode)&&dec_supported(e->d_name)) {
            track_meta m={0};
            const library_track *old=cached_track(path);
            int valid=1;
            if(old&&old->stamp_valid&&old->file_size==(uint64_t)st.st_size&&
               old->file_mtime==(uint64_t)st.st_mtime&&old->mtime_ns==(uint32_t)st.st_mtim.tv_nsec){
                snprintf(m.title,sizeof m.title,"%s",old->title);
                snprintf(m.artist,sizeof m.artist,"%s",old->artist);
                snprintf(m.album,sizeof m.album,"%s",old->album);
                snprintf(m.album_artist,sizeof m.album_artist,"%s",old->album_artist);
                m.track_no=old->track_no;m.disc_no=old->disc_no;m.dur_ms=old->duration_ms;reused++;
            }else{
                valid=meta_read(path,&m);if(!valid)memset(&m,0,sizeof m);refreshed++;
                struct stat after;
                if(lstat(path,&after)||after.st_size!=st.st_size||after.st_mtime!=st.st_mtime||
                   after.st_mtim.tv_nsec!=st.st_mtim.tv_nsec)valid=0;
            }
            if(!add(d,path,&m)){scan_error=1;break;}
            library_track *t=&d->v[d->n-1];t->file_size=(uint64_t)st.st_size;
            t->file_mtime=(uint64_t)st.st_mtime;t->mtime_ns=(uint32_t)st.st_mtim.tv_nsec;t->stamp_valid=valid;
        }
    }
    closedir(dh);
}
static int write_u32(FILE *f,uint32_t n) { unsigned char b[4]={n,n>>8,n>>16,n>>24};return fwrite(b,1,4,f)==4; }
static int read_u32(FILE *f,uint32_t *v)
{unsigned char b[4];if(fread(b,1,4,f)!=4)return 0;*v=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;return 1;}
static int write_u64(FILE *f,uint64_t v){return write_u32(f,(uint32_t)v)&&write_u32(f,(uint32_t)(v>>32));}
static int read_u64(FILE *f,uint64_t *v){uint32_t lo,hi;if(!read_u32(f,&lo)||!read_u32(f,&hi))return 0;*v=(uint64_t)lo|((uint64_t)hi<<32);return 1;}
static int write_str(FILE *f,const char *s)
{size_t n=strlen(s);return n<=LIB_MAX_PATH&&write_u32(f,(uint32_t)n)&&fwrite(s,1,n,f)==n;}
static char *read_str(FILE *f,int max)
{
    uint32_t n;if(!read_u32(f,&n)||n>(uint32_t)max)return NULL;
    char *s=malloc((size_t)n+1);if(!s)return NULL;
    if(fread(s,1,n,f)!=n||memchr(s,0,n)){free(s);return NULL;}
    s[n]=0;return s;
}
static int store_cache(const index_data *d,const char *filename)
{
    char tmp[LIB_MAX_PATH+40];
    if(snprintf(tmp,sizeof tmp,"%s.tmp.XXXXXX",filename)>=(int)sizeof tmp)return 0;
    int fd=mkstemp(tmp);if(fd<0)return 0;
    FILE *f=fdopen(fd,"wb");if(!f){close(fd);unlink(tmp);return 0;}
    int ok=fwrite(LIB_CACHE_MAGIC,1,8,f)==8 && write_str(f,scan_root)&&write_str(f,second_root)&&write_u32(f,(uint32_t)d->n);
    for(int i=0;ok && i<d->n;i++) {
        const library_track *t=&d->v[i];
        ok=write_str(f,t->path)&&write_str(f,t->title)&&write_str(f,t->artist)&&write_str(f,t->album)
            &&write_str(f,t->album_artist)&&write_u32(f,(uint32_t)t->track_no)&&write_u32(f,(uint32_t)t->duration_ms)&&write_u32(f,(uint32_t)t->disc_no)
            &&write_u64(f,t->file_size)&&write_u64(f,t->file_mtime)
            &&write_u32(f,t->mtime_ns)&&write_u32(f,t->stamp_valid);
    }
    if(fflush(f)||fsync(fileno(f)))ok=0;
    if(fclose(f))ok=0;
    if(ok&&rename(tmp,filename)==0)return 1;
    unlink(tmp);return 0;
}
static int under_root(const char *path,const char *root){size_t n=strlen(root);return n&&strncmp(path,root,n)==0&&path[n]=='/';}
static int load_cache(index_data *d,const char *filename,int legacy)
{
    struct stat st;
    if(!filename||!*filename||stat(filename,&st)||st.st_size<16||st.st_size>LIB_MAX_CACHE)return 0;
    FILE *f=fopen(filename,"rb");if(!f)return 0;
    char magic[8];uint32_t n=0;
    int ok=fread(magic,1,8,f)==8;
    int old6=ok&&legacy&&!memcmp(magic,"RA-LIB06",8);
    int old5=ok&&legacy&&!memcmp(magic,"RA-LIB05",8);
    ok=ok&&(legacy?(old5||old6):!memcmp(magic,LIB_CACHE_MAGIC,8));
    char *root=ok?read_str(f,LIB_MAX_PATH-1):NULL;
    char *second=(!old5&&root)?read_str(f,LIB_MAX_PATH-1):NULL;
    ok=root&&(old5?(!strcmp(root,scan_root)||(second_root[0]&&!strcmp(root,second_root))):
        (!strcmp(root,scan_root)&&second&&!strcmp(second,second_root)))&&read_u32(f,&n)&&n<=LIB_MAX_TRACKS;
    free(second);
    if(ok){
        d->v=calloc(n?n:1,sizeof *d->v);ok=d->v!=NULL;
        if(ok){d->cap=n;d->n=(int)n;}
    }
    for(uint32_t i=0;ok&&i<n;i++) {
        library_track *t=&d->v[i];uint32_t tr=0,ms=0,disc=0;
        t->path=read_str(f,LIB_MAX_PATH-1);
        t->title=read_str(f,159);t->artist=read_str(f,159);t->album=read_str(f,159);
        t->album_artist=read_str(f,159);
        if(!t->path||!t->title||!t->artist||!t->album||!t->album_artist||
           !(old5?under_root(t->path,root):(under_root(t->path,scan_root)||under_root(t->path,second_root))))ok=0;
        if(ok)ok=read_u32(f,&tr)&&read_u32(f,&ms)&&tr<=999&&ms<=86400000;
        if(ok&&!legacy)ok=read_u32(f,&disc)&&disc<=999;
        t->track_no=(int)tr;t->disc_no=(int)disc;t->duration_ms=(int)ms;
        if(ok&&!old5)ok=read_u64(f,&t->file_size)&&read_u64(f,&t->file_mtime)&&read_u32(f,&t->mtime_ns)&&
               t->mtime_ns<1000000000u&&read_u32(f,&t->stamp_valid)&&t->stamp_valid<=1;
        if(legacy)t->stamp_valid=0;
    }
    free(root);
    if(fclose(f))ok=0;
    if(ok)ok=build_groups(d);
    if(!ok)free_index(d);
    return ok;
}
static void scan_root_dir(index_data *d,const char *root){
    if(!*root)return;
    struct stat st;if(lstat(root,&st)){if(errno!=ENOENT&&errno!=ENOTDIR)scan_error=1;return;}
    if(S_ISDIR(st.st_mode))scan_dir(d,root,0);
}
static int same_index(const index_data *a,const index_data *b){
    if(a->n!=b->n)return 0;
    for(int i=0;i<a->n;i++){
        const library_track *x=&a->v[i],*y=&b->v[i];
        if(strcmp(x->path,y->path)||strcmp(x->title,y->title)||strcmp(x->artist,y->artist)||
           strcmp(x->album,y->album)||strcmp(x->album_artist,y->album_artist)||
           x->track_no!=y->track_no||x->disc_no!=y->disc_no||x->duration_ms!=y->duration_ms||x->file_size!=y->file_size||
           x->file_mtime!=y->file_mtime||x->mtime_ns!=y->mtime_ns||x->stamp_valid!=y->stamp_valid)return 0;
    }return 1;
}
static void *worker(void *unused)
{
    (void)unused;
#ifndef M2D_HOST
    errno=0;
    if(nice(5)==-1&&errno)fprintf(stderr,"[library] could not lower worker priority: %s\n",strerror(errno));
#endif
    index_data d={0};scan_error=reused=refreshed=0;
    if(incremental&&active.n){
        lookup=malloc((size_t)active.n*sizeof *lookup);
        if(lookup){lookup_count=active.n;for(int i=0;i<active.n;i++)lookup[i]=&active.v[i];
            qsort(lookup,(size_t)lookup_count,sizeof *lookup,cmp_path_ptr);}
    }
    /* Keep an incomplete migration separate from the published index. Stamps
     * make already refreshed entries reusable on the next launch. */
    char partial_file[LIB_MAX_PATH+16];
    snprintf(partial_file,sizeof partial_file,"%s.partial",cache_file);
    index_data partial={0};
    if(incremental&&!cache_current&&load_cache(&partial,partial_file,0)&&partial.n){
        partial_lookup=malloc((size_t)partial.n*sizeof *partial_lookup);
        if(partial_lookup){partial_count=partial.n;for(int i=0;i<partial.n;i++)partial_lookup[i]=&partial.v[i];
            qsort(partial_lookup,(size_t)partial_count,sizeof *partial_lookup,cmp_path_ptr);}
    }
    scan_root_dir(&d,scan_root);scan_root_dir(&d,second_root);
    free(lookup);lookup=NULL;lookup_count=0;
    free(partial_lookup);partial_lookup=NULL;partial_count=0;
    int status=-1;
    if(!stopped()&&!scan_error&&build_groups(&d)){
        /* Directory iteration or sorting ties need not force a write when every
         * entry was reused and the set of paths has not changed. */
        int same=cache_current&&((incremental&&reused==active.n&&d.n==active.n)||same_index(&active,&d));
        if(!same){pending_saved=store_cache(&d,cache_file);if(!pending_saved)fprintf(stderr,"[library] cache save failed\n");status=1;}
        else status=2;
        fprintf(stderr,"[library] %s: %d tracks, %d reused, %d metadata reads, %s\n",
            incremental?"validation":"rescan",d.n,reused,refreshed,same?"unchanged":"updated");
        if(same||pending_saved)unlink(partial_file);
    }else{
        /* Save only refreshed metadata, never publish a partial library.
         * Preserve previous checkpoint entries not reached on this attempt. */
        if(incremental&&!cache_current&&d.n&&refreshed){
            int scanned=d.n;
            qsort(d.v,(size_t)scanned,sizeof *d.v,cmp_track_path);
            for(int i=0;i<partial.n&&d.n<LIB_MAX_TRACKS;i++){
                library_track *t=&partial.v[i];
                if(!t->stamp_valid||contains_path(d.v,scanned,t->path))continue;
                track_meta m={0};snprintf(m.title,sizeof m.title,"%s",t->title);snprintf(m.artist,sizeof m.artist,"%s",t->artist);
                snprintf(m.album,sizeof m.album,"%s",t->album);snprintf(m.album_artist,sizeof m.album_artist,"%s",t->album_artist);
                m.track_no=t->track_no;m.disc_no=t->disc_no;m.dur_ms=t->duration_ms;
                if(!add(&d,t->path,&m))break;
                library_track *v=&d.v[d.n-1];v->file_size=t->file_size;v->file_mtime=t->file_mtime;v->mtime_ns=t->mtime_ns;v->stamp_valid=t->stamp_valid;
            }
            if(!store_cache(&d,partial_file))fprintf(stderr,"[library] migration checkpoint save failed\n");
        }
        fprintf(stderr,"[library] scan cancelled or failed; retaining previous index\n");
    }
    free_index(&partial);
    pthread_mutex_lock(&lock);
    if(status==1)pending=d;else free_index(&d);
    complete=status;running=0;pthread_mutex_unlock(&lock);
    return NULL;
}
void library_init_roots(const char *root,const char *second,const char *cache,const char *legacy)
{
    snprintf(scan_root,sizeof scan_root,"%s",root);
    snprintf(second_root,sizeof second_root,"%s",second?second:"");
    if(!strcmp(scan_root,second_root))second_root[0]=0;
    snprintf(cache_file,sizeof cache_file,"%s",cache);
    index_data d={0};cache_current=load_cache(&d,cache_file,0);
    cache_loaded=cache_current||load_cache(&d,legacy,1);if(cache_loaded)active=d;
    fprintf(stderr,"[library] roots: %s%s%s; cached tracks: %d%s\n",scan_root,
        second_root[0]?", ":"",second_root,active.n,cache_loaded&&!cache_current?" (legacy)":"");
}
void library_init(const char *root,const char *cache){library_init_roots(root,NULL,cache,NULL);}
int library_has_cache(void){return cache_loaded;}
static int start_scan(int reuse)
{
    pthread_mutex_lock(&lock);
    if(running||complete){pthread_mutex_unlock(&lock);return 0;}
    running=1;cancel_scan=0;incremental=reuse;
    pthread_mutex_unlock(&lock);
    if(pthread_create(&thread,NULL,worker,NULL)) {
        pthread_mutex_lock(&lock);running=0;pthread_mutex_unlock(&lock);return 0;
    }
    return 1;
}
int library_start_scan(void){return start_scan(0);}
int library_start_validation(void){return start_scan(1);}
int library_poll(void)
{
    pthread_mutex_lock(&lock);
    int done=complete;
    if(done){complete=0;if(done==1){free_index(&active);active=pending;memset(&pending,0,sizeof pending);cache_loaded=1;cache_current=pending_saved;}}
    pthread_mutex_unlock(&lock);
    if(done)pthread_join(thread,NULL);
    return done;
}
int library_is_scanning(void){pthread_mutex_lock(&lock);int x=running||complete;pthread_mutex_unlock(&lock);return x;}
void library_quit(void)
{
    pthread_mutex_lock(&lock);int join=running||complete;cancel_scan=1;pthread_mutex_unlock(&lock);
    if(join)pthread_join(thread,NULL);
    free_index(&pending);free_index(&active);running=complete=cache_loaded=cache_current=0;
}
int library_count(void){return active.n;}
int library_album_count(void){return active.na;}
int library_artist_count(void){return active.nr;}
const library_track *library_song(int i){return i>=0&&i<active.n?&active.v[i]:NULL;}
const library_album *library_get_album(int i){return i>=0&&i<active.na?&active.albums[i]:NULL;}
const library_artist *library_get_artist(int i){return i>=0&&i<active.nr?&active.artists[i]:NULL;}
