/* Main-thread saved M3U collections, independent of the live playback queue. */
#include "collections.h"
#include "ambient.h"
#include "utf8_text.h"
#include "path_identity.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <fcntl.h>
void col_clear(collection *c){
    for(int i=0;i<c->count;i++){free(c->items[i].path);free(c->items[i].title);}
    free(c->items);free(c->lookup);memset(c,0,sizeof *c);
}
/* Entries are stored in canonical form by col_add. Keep the first row for
 * duplicate paths, matching the original linear lookup semantics. */
static unsigned path_hash(const char *p){
    uint32_t h=2166136261u;
    for(;*p;p++)h=(h^(unsigned char)*p)*16777619u;
    return h;
}
static void lookup_insert(collection *c,int row){
    unsigned k=path_hash(c->items[row].path)&(c->lookup_cap-1);
    while(c->lookup[k]){
        if(!strcmp(c->items[c->lookup[k]-1].path,c->items[row].path))return;
        k=(k+1)&(c->lookup_cap-1);
    }
    c->lookup[k]=row+1;
}
static void lookup_rebuild(collection *c){
    unsigned cap=32;
    while(cap<(unsigned)c->count*2)cap*=2;
    if(cap!=c->lookup_cap){
        int *table=calloc(cap,sizeof *table);
        free(c->lookup);c->lookup=table;c->lookup_cap=table?cap:0;
    }else if(c->lookup)memset(c->lookup,0,cap*sizeof *c->lookup);
    if(c->lookup)for(int i=0;i<c->count;i++)lookup_insert(c,i);
}
int col_find(const collection *c,const char *path){
    if(!path)return -1;
    if(c->lookup){
        char norm[2048];
        if(path[0]=='/'&&path_needs_normalizing(path)){
            if(!path_normalize(path,norm,sizeof norm))return -1;
            path=norm;
        }
        unsigned k=path_hash(path)&(c->lookup_cap-1);
        while(c->lookup[k]){
            int row=c->lookup[k]-1;
            if(!strcmp(c->items[row].path,path))return row;
            k=(k+1)&(c->lookup_cap-1);
        }
        return -1;
    }
    for(int i=0;i<c->count;i++)if(path_equal(c->items[i].path,path))return i;
    return -1;
}
int col_add(collection *c,const char *path,const char *title){
    if(!path||!path[0]||strlen(path)>2046||strpbrk(path,"\r\n")||c->count>=COL_MAX)return 0;
    if(c->count==c->cap){int cap=c->cap?c->cap*2:32;if(cap>COL_MAX)cap=COL_MAX;
        col_track *p=realloc(c->items,cap*sizeof *p);if(!p)return 0;c->items=p;c->cap=cap;}
    char norm[2048];if(!path_normalize(path,norm,sizeof norm))return 0;
    char *p=strdup(norm),*t=strdup(title?title:"");
    if(!p||!t){free(p);free(t);return 0;}
    t[strcspn(t,"\r\n")]=0;c->items[c->count++]=(col_track){p,t};
    if(!c->lookup||(unsigned)c->count*2>c->lookup_cap)lookup_rebuild(c);
    else lookup_insert(c,c->count-1);
    return 1;
}
void col_remove(collection *c,int row){
    if(row<0||row>=c->count)return;
    free(c->items[row].path);free(c->items[row].title);
    memmove(c->items+row,c->items+row+1,(--c->count-row)*sizeof *c->items);
    lookup_rebuild(c);
}
int col_read(collection *c,const char *file){
    FILE *f=fopen(file,"r");if(!f)return 0;
    collection next={0};char line[4096],title[512]="";int ok=1,first=1;
    while(fgets(line,sizeof line,f)){
        strip_playlist_bom(line,&first);
        if(!strchr(line,'\n')&&!feof(f)){ok=0;break;}
        line[strcspn(line,"\r\n")]=0;
        if(!strncmp(line,"#EXTINF:",8)){char *p=strchr(line,',');snprintf(title,sizeof title,"%.511s",p?p+1:"");continue;}
        if(!line[0]||line[0]=='#')continue;
        /* Ambient sources are virtual tracks. Accept only valid preset IDs,
         * just as the decoder does, so a saved preset can be read back. */
        if(line[0]!='/'&&strncmp(line,"http://",7)&&strncmp(line,"https://",8)&&ambient_id(line)<0){ok=0;break;}
        if(!col_add(&next,line,title)){ok=0;break;}title[0]=0;
    }
    if(ferror(f))ok=0;
    fclose(f);if(ok){col_clear(c);*c=next;}else col_clear(&next);return ok;
}
int col_append_stations(collection *c,const char *file){
    FILE *f=fopen(file,"r");if(!f)return -1;
    char line[4096],title[512]="";int added=0,skipped=0,first=1;
    while(fgets(line,sizeof line,f)){
        strip_playlist_bom(line,&first);
        if(!strchr(line,'\n')&&!feof(f)){
            int ch;while((ch=fgetc(f))!='\n'&&ch!=EOF){}
            title[0]=0;skipped++;continue;
        }
        char *p=line+strspn(line," \t");
        size_t n=strlen(p);while(n&&strchr(" \t\r\n",p[n-1]))p[--n]=0;
        if(!strncasecmp(p,"#EXTINF:",8)){
            char *comma=strchr(p,',');
            snprintf(title,sizeof title,"%.511s",comma?comma+1+strspn(comma+1," \t"):"");
            continue;
        }
        if(!n||p[0]=='#')continue;
        size_t scheme=!strncasecmp(p,"http://",7)?4:!strncasecmp(p,"https://",8)?5:0;
        int ok=scheme&&n>scheme+3&&n<=1800;
        for(size_t i=0;ok&&i<n;i++)if((unsigned char)p[i]<=32||p[i]==127)ok=0;
        /* Favorites and saved playlists accept a lowercase scheme only. */
        for(size_t i=0;ok&&i<scheme;i++)p[i]=(char)tolower((unsigned char)p[i]);
        if(!ok)skipped++;
        else if(col_find(c,p)<0&&col_add(c,p,title))added++;
        title[0]=0;
    }
    fclose(f);
    if(skipped)fprintf(stderr,"[radio] %s: skipped %d invalid line(s)\n",file,skipped);
    return added;
}
int col_write(const collection *c,const char *file){
    char tmp[1200];if(snprintf(tmp,sizeof tmp,"%s.tmp.XXXXXX",file)>=(int)sizeof tmp)return 0;
    int fd=mkstemp(tmp);if(fd<0)return 0;FILE *f=fdopen(fd,"w");
    if(!f){close(fd);unlink(tmp);return 0;}
    int ok=fputs("#EXTM3U\n",f)>=0;
    for(int i=0;ok&&i<c->count;i++){
        const col_track *t=c->items+i;
        if(t->title[0]&&fprintf(f,"#EXTINF:-1,%s\n",t->title)<0)ok=0;
        if(fprintf(f,"%s\n",t->path)<0)ok=0;
    }
    if(fflush(f)||fsync(fd))ok=0;
    if(fclose(f))ok=0;
    if(ok&&rename(tmp,file)==0)return 1;
    unlink(tmp);return 0;
}
int col_valid_name(const char *name){
    size_t n=strlen(name);int chars=text_count(name);
    if(!n||n>COL_NAME||chars<1||chars>COL_NAME_CHARS||name[0]==' '||name[0]=='.'||
       name[n-1]==' '||name[n-1]=='.')return 0;
    const char *p=name;uint32_t cp;
    while(text_next(&p,&cp)>0){
        if(cp<32||(cp>=127&&cp<=159)||(cp<128&&strchr("<>:\"/\\|?*",(int)cp)))return 0;
    }
    /* FAT/DOS reserved basenames also remain reserved with extensions. */
    size_t stem=strcspn(name,".");while(stem&&name[stem-1]==' ')stem--;
    char base[COL_NAME+1];memcpy(base,name,stem);base[stem]=0;
    if(!strcasecmp(base,"CON")||!strcasecmp(base,"PRN")||!strcasecmp(base,"AUX")||
       !strcasecmp(base,"NUL")||!strcasecmp(base,"CONIN$")||!strcasecmp(base,"CONOUT$"))return 0;
    if(stem>=4&&(!strncasecmp(base,"COM",3)||!strncasecmp(base,"LPT",3))&&
       ((stem==4&&base[3]>='0'&&base[3]<='9')||!strcmp(base+3,"¹")||
        !strcmp(base+3,"²")||!strcmp(base+3,"³")))return 0;
    return 1;
}
static int cmp(const void *a,const void *b){return text_casecmp(a,b);}
int col_list(const char *dir,char names[COL_NAMES][COL_NAME+1]){
    DIR *d=opendir(dir);if(!d)return 0;int n=0;struct dirent *e;
    while(n<COL_NAMES&&(e=readdir(d))){size_t len=strlen(e->d_name);
        if(len<5||len>COL_NAME+4||strcasecmp(e->d_name+len-4,".m3u"))continue;
        char name[COL_NAME+1];memcpy(name,e->d_name,len-4);name[len-4]=0;
        if(!col_valid_name(name))continue;
        char p[1200];struct stat st;snprintf(p,sizeof p,"%s/%s",dir,e->d_name);
        if(lstat(p,&st)||!S_ISREG(st.st_mode))continue;
        /* RedAmp writes lowercase .m3u extensions. */
        if(strcmp(e->d_name+len-4,".m3u"))continue;
        strcpy(names[n++],name);
    }
    closedir(d);qsort(names,n,sizeof names[0],cmp);return n;
}
