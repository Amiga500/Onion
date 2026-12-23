/* Focused regression for M3U radio names, saved playlists and PLS station URLs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include "path_identity.h"
#include "playlist.h"
#include "decode.h"
#include "meta.h"
int radio_is_url(const char *s) { return s && (!strncasecmp(s,"http://",7)||!strncasecmp(s,"https://",8)); }
int dec_supported(const char *p) { const char *e=strrchr(p,'.');return e&&!strcasecmp(e,".mp3"); }
int meta_read(const char *p,track_meta *m) { (void)p;memset(m,0,sizeof *m);return 0; }
void meta_display_name(const track_meta *m,const char *p,char *out,int n) {
    (void)m;snprintf(out,(size_t)n,"%s",p);
}
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL: %s\n",#x);return 1;} } while (0)
int main(int argc,char **argv) {
    if (argc!=4) return 2;
    pl_init();
    CHECK(!pl_m3u_has_tracks(argv[3]));
    CHECK(pl_m3u_has_tracks(argv[1]));
    CHECK(pl_load_m3u(argv[1])==2);
    CHECK(pl_count()==2);
    pl_item it;
    CHECK(pl_get(0,&it));
    CHECK(!strcmp(it.path,"https://example.invalid/jazz.mp3"));
    CHECK(!strcmp(it.name,"Jazz Station"));
    CHECK(pl_save_m3u(argv[3]));
    pl_clear();
    CHECK(pl_load_m3u(argv[3])==2);
    CHECK(pl_get(0,&it) && !strcmp(it.name,"Jazz Station"));
    pl_clear();
    CHECK(pl_load_m3u(argv[2])==1);
    CHECK(pl_get(0,&it) && !strcmp(it.path,"https://example.invalid/live"));
    /* Import failure must not mutate the queue, even after persistence. */
    char dir[]="/tmp/redamp-import-XXXXXX";CHECK(mkdtemp(dir));
    char list[512],local[512],saved[512],sub[512];
    snprintf(list,sizeof list,"%s/list.m3u",dir);snprintf(local,sizeof local,"%s/track.mp3",dir);
    snprintf(saved,sizeof saved,"%s/queue.m3u",dir);snprintf(sub,sizeof sub,"%s/sub",dir);CHECK(!mkdir(sub,0755));
    FILE *f=fopen(local,"w");CHECK(f);fputs("audio",f);fclose(f);
    f=fopen(list,"w");CHECK(f);fputs("\xef\xbb\xbf#EXTM3U\nC:\\Music\\Missing.mp3\nfile:///missing.mp3\n",f);fclose(f);
    unsigned rev=pl_structure_revision();CHECK(!pl_m3u_has_tracks(list));CHECK(!pl_import_m3u(list,1));
    CHECK(pl_count()==1&&pl_structure_revision()==rev);
    CHECK(pl_save_m3u(saved));pl_clear();CHECK(pl_load_m3u(saved)==1);
    CHECK(pl_get(0,&it)&&!strcmp(it.path,"https://example.invalid/live"));
    f=fopen(list,"w");CHECK(f);fputs("\xef\xbb\xbf#EXTM3U\nmissing.mp3\n.\\track.mp3\nsub/../track.mp3\nhttps://example.invalid/stream\n",f);fclose(f);
    CHECK(pl_m3u_has_tracks(list));CHECK(pl_import_m3u(list,1)==3);CHECK(pl_count()==3);
    CHECK(!strcmp(pl_path(0),local)&&!strcmp(pl_path(1),local)); /* preserve duplicate rows */
    CHECK(!strcmp(pl_path(2),"https://example.invalid/stream"));
    CHECK(pl_save_m3u(saved));pl_clear();CHECK(pl_load_m3u(saved)==3);
    CHECK(!strcmp(pl_path(0),local)&&!strcmp(pl_path(1),local));
    CHECK(path_equal("/music/./album/../track.mp3","/music/track.mp3"));
    CHECK(!path_equal("https://example.invalid/a/../b","https://example.invalid/b"));
    int result=0,replace=0;
    CHECK(pl_import_begin(list,1));CHECK(!pl_import_begin(list,1));
    CHECK(pl_add(local)); /* changes structural revision before commit */
    for(int i=0;i<1000&&!pl_import_poll(&result,&replace);i++)usleep(1000);
    CHECK(result==-1&&replace&&pl_count()==4);
    CHECK(pl_import_begin(list,1));result=0;
    for(int i=0;i<1000&&!pl_import_poll(&result,&replace);i++)usleep(1000);
    CHECK(result==3&&replace&&pl_count()==3);
    pl_clear();unlink(list);unlink(saved);unlink(local);rmdir(sub);rmdir(dir);
    pl_quit();
    puts("M3U / PLS radio playlists: PASS");
    return 0;
}
