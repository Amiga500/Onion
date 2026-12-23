#define _DEFAULT_SOURCE
#include "scrobble.h"
#include "meta.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int meta_read(const char *path,track_meta *m){
    (void)path;memset(m,0,sizeof *m);
    strcpy(m->artist,"Artist\tName");strcpy(m->album,"Album\nName");strcpy(m->title,"Song\rName");m->track_no=3;return 1;
}
int main(void){
    char dir[]="/tmp/redamp-scrobble-XXXXXX";assert(mkdtemp(dir));
    char path[512];snprintf(path,sizeof path,"%s/.scrobbler.log",dir);
    assert(scrobble_start(dir));scrobble_shutdown();assert(access(path,F_OK)!=0);
    char song[512];snprintf(song,sizeof song,"%s/song.mp3",dir);
    FILE *media=fopen(song,"w");assert(media);fclose(media);
    assert(scrobble_start(dir));scrobble_submit(song,40,1797120000);scrobble_shutdown();
    assert(scrobble_start(dir));scrobble_submit(song,40,10);scrobble_shutdown();
    FILE *f=fopen(path,"r");assert(f);char line[512];int headers=0,rows=0;
    while(fgets(line,sizeof line,f)){
        if(line[0]=='#'){headers++;continue;}
        assert(!strcmp(line,rows?"Artist Name\tAlbum Name\tSong Name\t3\t40\tL\t0\n":
                               "Artist Name\tAlbum Name\tSong Name\t3\t40\tL\t1797120000\n"));rows++;
    }
    fclose(f);assert(headers==3&&rows==2);unlink(path);unlink(song);rmdir(dir);puts("Scrobble log append, metadata escaping and invalid clock: PASS");return 0;
}
