#include "collections.h"
#include "utf8_text.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
int main(void){
    assert(text_contains("Björk – JÓGA", "bjÖRK"));
    assert(text_contains("Straße", "STRASSE"));
    assert(text_contains("МОСКВА", "москва"));
    assert(!text_contains("Björk", "Bjork"));
    assert(!text_contains("abc", "abcd"));
    assert(text_casecmp("Ångström", "ångström")==0);
    assert(text_casecmp("abc", "abd")<0);
    assert(text_count("åé€😀")==4 && text_count("\xc0\x80")==-1);
    char utf[COL_NAME+1]="Åä😀";text_erase(utf);assert(!strcmp(utf,"Åä"));
    text_erase(utf);assert(text_append(utf,sizeof utf,40,"é")&&!strcmp(utf,"Åé"));
    assert(!text_append(utf,sizeof utf,2,"x"));
    assert(col_valid_name("Björk & Åsa (2026)!"));
    assert(!col_valid_name("foo/bar")&&!col_valid_name("a:b")&&!col_valid_name("AUX.txt"));
    assert(!col_valid_name("hidden.")&&!col_valid_name(".hidden")&&!col_valid_name("COM¹"));
    assert(!col_valid_name("bad\xc0\x80"));
    char longname[COL_NAME+1]="";for(int i=0;i<40;i++)assert(text_append(longname,sizeof longname,40,"å"));
    assert(col_valid_name(longname)&&!text_append(longname,sizeof longname,40,"å"));
    char dir[1024];snprintf(dir,sizeof dir,"%s/redamp-collections-XXXXXX",getenv("TMPDIR")?getenv("TMPDIR"):"/tmp");assert(mkdtemp(dir));
    char file[1200],bad[1200];snprintf(file,sizeof file,"%s/Åsa & Mix.m3u",dir);snprintf(bad,sizeof bad,"%s/no-dir/fail.m3u",dir);
    collection c={0},r={0};assert(col_valid_name("My Mix 1"));assert(!col_valid_name("../bad"));assert(!col_valid_name("CON"));assert(!col_valid_name(" bad"));
    assert(col_add(&c,"/music/Track 1.mp3","Track one"));assert(col_add(&c,"https://example.org/radio","Radio station"));
    assert(!col_add(&c,"/music/bad\npath",NULL));assert(col_write(&c,file));assert(col_read(&r,file));assert(r.count==2);assert(!strcmp(r.items[1].title,"Radio station"));
    assert(col_find(&r,"/music/Track 1.mp3")==0);col_remove(&r,0);assert(r.count==1);assert(!col_write(&r,bad));
    assert(col_read(&r,file)&&r.count==2);char names[COL_NAMES][COL_NAME+1];assert(col_list(dir,names)==1&&!strcmp(names[0],"Åsa & Mix"));
    FILE *f=fopen(file,"w");assert(f);fputs("\xef\xbb\xbf#EXTM3U\n#EXTINF:-1,Station\nhttps://example.org/radio\n/music/./Album/../Track 1.mp3\n",f);fclose(f);
    assert(col_read(&r,file)&&r.count==2&&!strcmp(r.items[0].title,"Station"));
    assert(col_find(&r,"/music/Track 1.mp3")==1&&col_find(&r,"/music/./Track 1.mp3")==1);
    /* Ambient presets round-trip in favorites and saved playlists alongside
     * local files and radio. Invalid virtual IDs must not partially load. */
    col_clear(&c);col_clear(&r);
    assert(col_add(&c,"ambient:3","Night Rain"));
    assert(col_add(&c,"/music/Track 1.mp3","Track one"));
    assert(col_add(&c,"https://example.org/radio","Radio station"));
    assert(col_add(&c,"ambient:9","Warm Pads"));
    assert(col_write(&c,file)&&col_read(&r,file)&&r.count==4);
    for(int i=0;i<c.count;i++){
        assert(!strcmp(c.items[i].path,r.items[i].path));
        assert(!strcmp(c.items[i].title,r.items[i].title));
    }
    assert(col_find(&r,"ambient:3")==0);
    f=fopen(file,"w");assert(f);fputs("#EXTM3U\n/music/valid.mp3\nambient:10\n",f);fclose(f);
    assert(!col_read(&r,file)&&r.count==4&&col_find(&r,"ambient:3")==0);
    /* Hand-edited station lists: one bad line must not lose the others. */
    col_clear(&r);
    f=fopen(file,"w");assert(f);
    fputs("\xef\xbb\xbf#EXTM3U\r\n\r\n  #EXTINF:-1, My station \r\n HTTPS://example.org/A  \r\n"
          "#EXTINF:-1,Typo\r\nwww.example.org/no-scheme\r\nhttp://example.org/no title\r\n"
          "/music/a.mp3\r\nambient:3\r\nhttp://\r\nhttp://example.org/b\r\nhttps://example.org/A",f);
    fclose(f);
    assert(col_append_stations(&r,file)==2&&r.count==2);
    assert(!strcmp(r.items[0].path,"https://example.org/A")&&!strcmp(r.items[0].title,"My station"));
    assert(!strcmp(r.items[1].path,"http://example.org/b")&&!r.items[1].title[0]);
    f=fopen(file,"w");assert(f);fputs("#EXTINF:-1,Bundled\nhttps://example.org/A\nhttp://example.org/c",f);fclose(f);
    assert(col_append_stations(&r,file)==1&&r.count==3&&!strcmp(r.items[0].title,"My station"));
    assert(col_append_stations(&r,bad)==-1&&r.count==3);
    col_clear(&c);col_clear(&r);
    char path[80];
    for(int i=0;i<10000;i++){snprintf(path,sizeof path,"/music/%d.mp3",i);assert(col_add(&c,path,NULL));}
    for(int i=0;i<10000;i++){snprintf(path,sizeof path,"/music/./%d.mp3",i);assert(col_find(&c,path)==i);}
    assert(col_find(&c,"/music/missing.mp3")==-1);
    col_remove(&c,0);assert(col_find(&c,"/music/1.mp3")==0);
    assert(col_add(&c,"/music/1.mp3","duplicate"));assert(col_find(&c,"/music/1.mp3")==0);
    col_remove(&c,0);assert(col_find(&c,"/music/1.mp3")==9998);
    col_clear(&c);col_clear(&r);unlink(file);rmdir(dir);puts("PASS collections persistence, ambient round-trip, names, radio titles, failed write and removal");return 0;
}
