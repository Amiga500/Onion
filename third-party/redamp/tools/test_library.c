#include "library.h"
#include "meta.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <assert.h>
#include <stdatomic.h>
int dec_supported(const char *p){const char *e=strrchr(p,'.');return e && !strcmp(e,".mp3");}
int name_cmp(const char *a,const char *b){return strcasecmp(a,b);}
static atomic_int metadata_reads, slow_metadata;
int meta_read(const char *p,track_meta *m){
 metadata_reads++;
 if(slow_metadata)usleep(30000);
 memset(m,0,sizeof *m);
 const char *f=strrchr(p,'/');f=f?f+1:p;
 if(strstr(p,"artist-a"))strcpy(m->artist,"Artist A");else strcpy(m->artist,"Artist B");
 if(strstr(p,"album-one"))strcpy(m->album,"Album One");
 else strcpy(m->album,"Album Two");
 snprintf(m->title,sizeof m->title,"%s",f);
 m->track_no=atoi(f);if(strstr(f,"disc2"))m->disc_no=2;
 m->dur_ms=60000;return 1;
}
void meta_display_name(const track_meta *m,const char *p,char *out,int n){(void)m;snprintf(out,n,"%s",strrchr(p,'/')+1);}
static void put32(FILE *f,uint32_t v){unsigned char b[4]={v,v>>8,v>>16,v>>24};assert(fwrite(b,1,4,f)==4);}
static void putstr(FILE *f,const char *s){put32(f,(uint32_t)strlen(s));assert(fwrite(s,1,strlen(s),f)==strlen(s));}
static void touch(const char *p){int fd=open(p,O_CREAT|O_WRONLY,0644);assert(fd>=0);close(fd);}
static int wait_result(void){for(int i=0;i<1000;i++){int done=library_poll();if(done)return done;usleep(5000);}assert(!"scan timed out");return 0;}
static void wait_scan(void){assert(wait_result()==1);}
int main(void){
 char root[]="/tmp/redamp-lib-test-XXXXXX";assert(mkdtemp(root));
 char a[500],b[500],c[500],f[500],cache[500];
 snprintf(a,sizeof a,"%s/artist-a",root);assert(!mkdir(a,0755));
 snprintf(b,sizeof b,"%s/album-one",a);assert(!mkdir(b,0755));
 snprintf(c,sizeof c,"%s/album-two",a);assert(!mkdir(c,0755));
 snprintf(f,sizeof f,"%s/02.mp3",b);touch(f);
 snprintf(f,sizeof f,"%s/01.mp3",b);touch(f);
 snprintf(f,sizeof f,"%s/03.mp3",c);touch(f);
 snprintf(f,sizeof f,"%s/artist-b",root);assert(!mkdir(f,0755));
 char d[500];snprintf(d,sizeof d,"%s/album-two",f);assert(!mkdir(d,0755));
 snprintf(f,sizeof f,"%s/01.mp3",d);touch(f);
 snprintf(f,sizeof f,"%s/symlink",a);assert(!symlink(a,f));
 snprintf(cache,sizeof cache,"%s/cache.bin",root);
 library_init(root,cache);assert(library_count()==0);
 assert(library_start_scan());wait_scan();
 assert(library_count()==4);assert(library_album_count()==3);assert(library_artist_count()==2);
 const library_album *al=library_get_album(0);assert(al && !strcmp(al->album,"Album One")&&al->count==2);
 assert(!strcmp(library_song(0)->title,"01.mp3"));
 library_quit();
 library_init(root,cache);assert(library_count()==4);assert(library_album_count()==3);
 snprintf(f,sizeof f,"%s/04.mp3",c);touch(f);
 assert(library_start_scan());wait_scan();assert(library_count()==5);
 /* Unchanged startup performs no metadata reads and does not replace the cache. */
 library_quit();library_init(root,cache);assert(library_has_cache());
 struct stat before,after;assert(!stat(cache,&before));metadata_reads=0;
 assert(library_start_validation());assert(wait_result()==2);assert(metadata_reads==0);
 assert(!stat(cache,&after));assert(before.st_ino==after.st_ino&&before.st_mtim.tv_sec==after.st_mtim.tv_sec&&before.st_mtim.tv_nsec==after.st_mtim.tv_nsec);
 /* Add, remove, rename and modify files (only three metadata reads). */
 char added[500],removed[500],renamed[500],modified[500],old[500];
 snprintf(added,sizeof added,"%s/new.mp3",c);touch(added);
 snprintf(removed,sizeof removed,"%s/04.mp3",c);assert(!unlink(removed));
 snprintf(old,sizeof old,"%s/02.mp3",b);snprintf(renamed,sizeof renamed,"%s/05.mp3",b);assert(!rename(old,renamed));
 snprintf(modified,sizeof modified,"%s/03.mp3",c);int fd=open(modified,O_WRONLY|O_APPEND);assert(fd>=0);assert(write(fd,"x",1)==1);close(fd);
 metadata_reads=0;assert(library_start_validation());wait_scan();assert(metadata_reads==3);assert(library_count()==5);
 int seen=0;for(int i=0;i<library_count();i++){const library_track*t=library_song(i);assert(strcmp(t->path,removed)&&strcmp(t->path,old));if(!strcmp(t->path,added))seen|=1;if(!strcmp(t->path,renamed))seen|=2;if(!strcmp(t->path,modified)&&t->file_size==1)seen|=4;}assert(seen==7);
 library_quit();library_init(root,cache);metadata_reads=0;assert(library_start_validation());assert(wait_result()==2&&metadata_reads==0);
 /* Legacy cache remains readable with auto update off; migration establishes stamps. */
 library_quit();char legacy[500],next[500],second[500];
 snprintf(legacy,sizeof legacy,"%s/v5.bin",root);snprintf(next,sizeof next,"%s/v6.bin",root);
 snprintf(second,sizeof second,"%s/second",root);assert(!mkdir(second,0755));
 FILE *fp=fopen(legacy,"wb");assert(fp);assert(fwrite("RA-LIB05",1,8,fp)==8);
 putstr(fp,root);put32(fp,1);putstr(fp,added);putstr(fp,"new.mp3");putstr(fp,"Artist A");putstr(fp,"Album Two");putstr(fp,"Artist A");put32(fp,0);put32(fp,60000);assert(!fclose(fp));
 library_init_roots(root,second,next,legacy);assert(library_has_cache()&&library_count()==1);
 assert(access(next,F_OK)!=0&&!library_is_scanning());metadata_reads=0;
 assert(library_start_validation());wait_scan();assert(metadata_reads==5&&library_count()==5);
 assert(access(legacy,F_OK)==0&&access(next,F_OK)==0);library_quit();
 library_init_roots(root,second,next,legacy);metadata_reads=0;assert(library_start_validation());assert(wait_result()==2&&metadata_reads==0);
 library_quit();
 /* Interrupted legacy refresh checkpoints metadata without publishing a partial index. */
 assert(!unlink(next));library_init_roots(root,second,next,legacy);
 metadata_reads=0;slow_metadata=1;assert(library_start_validation());
 for(int i=0;i<1000&&metadata_reads<2;i++)usleep(1000);
 assert(metadata_reads>=2);library_quit();slow_metadata=0;
 char partial[520];snprintf(partial,sizeof partial,"%s.partial",next);
 assert(access(next,F_OK)!=0&&access(partial,F_OK)==0);
 library_init_roots(root,second,next,legacy);assert(library_count()==1);
 metadata_reads=0;assert(library_start_validation());wait_scan();
 assert(metadata_reads<5&&library_count()==5&&access(partial,F_OK)!=0);
 library_quit();
 /* Real permission denial only applies to an unprivileged user. */
 if(geteuid()!=0){
    char blocked[500];snprintf(blocked,sizeof blocked,"%s/blocked",second);assert(!mkdir(blocked,0700));
    assert(!chmod(blocked,0000));assert(!unlink(next));
    library_init_roots(root,second,next,legacy);metadata_reads=0;
    assert(library_start_validation());assert(wait_result()==-1);assert(library_count()==1&&metadata_reads==5);
    library_quit();assert(access(next,F_OK)!=0&&access(partial,F_OK)==0);
    library_init_roots(root,second,next,legacy);metadata_reads=0;
    assert(library_start_validation());assert(wait_result()==-1);assert(library_count()==1&&metadata_reads==0);
    library_quit();assert(!chmod(blocked,0700));assert(!rmdir(blocked));
    library_init_roots(root,second,next,legacy);metadata_reads=0;
    assert(library_start_validation());wait_scan();assert(metadata_reads==0&&library_count()==5);
    library_quit();assert(access(partial,F_OK)!=0);
 }
 /* Disc 1 tracks, unnumbered, then disc 2; no contradictory comparisons. */
 snprintf(f,sizeof f,"%s/01-disc2.mp3",b);touch(f);
 snprintf(f,sizeof f,"%s/02-disc2.mp3",b);touch(f);
 snprintf(f,sizeof f,"%s/Alpha.mp3",b);touch(f);
 library_init_roots(root,second,next,legacy);assert(library_start_validation());wait_scan();
 const char *expected[]={"01.mp3","05.mp3","Alpha.mp3","01-disc2.mp3","02-disc2.mp3"};
 for(int pass=0;pass<2;pass++){
   for(int i=0;i<5;i++)assert(!strcmp(library_song(i)->title,expected[i]));
   library_quit();if(!pass)library_init_roots(root,second,next,legacy);
 }
 puts("library index, sort, cache reload, legacy migration, incremental add/delete/rename/modify, unchanged writes and symlink safety: PASS");
 return 0;
}
