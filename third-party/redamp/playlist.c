// The play list, plus a background thread that reads tags for its entries.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/stat.h>
#include <fcntl.h>
#include "playlist.h"
#include "ambient.h"
#include "decode.h"
#include "radio.h"
#include "path_identity.h"

static pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static pthread_t worker;
static pthread_t import_thread;
static int import_active,import_done,import_replace,import_n,import_cap;
static unsigned import_revision;
static pl_item *import_rows;
static char import_path[2048];
static int import_cancel;
static void import_shutdown(void);
static int running;
static pl_item *items;
static int count, cap;
static unsigned gen, meta_revision;
static int hint;

void pl_lock(void) { pthread_mutex_lock(&mtx); }
void pl_unlock(void) { pthread_mutex_unlock(&mtx); }

static void name_from_path(const char *path, char *out, int n)
{
    meta_display_name(NULL, path, out, n);
}

static void *meta_worker(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&mtx);
    while (running) {
        int idx = -1;
        // first unread item at or after the hint, then from the top
        for (int k = 0; k < count && idx < 0; k++) {
            int i = (hint + k) % count;
            if (!items[i].has_meta) idx = i;
        }
        if (idx < 0) { pthread_cond_wait(&cv, &mtx); continue; }
        char *path = strdup(items[idx].path);
        if (!path) { items[idx].has_meta = 1; continue; }
        unsigned g = gen;
        pthread_mutex_unlock(&mtx);
        track_meta m;
        int ok = meta_read(path, &m);
        pthread_mutex_lock(&mtx);
        if (g == gen && idx < count && !strcmp(items[idx].path, path)) {
            items[idx].has_meta = 1;
            meta_revision++;
            if (ok) {
                meta_display_name(&m, path, items[idx].name, sizeof items[idx].name);
                items[idx].dur_ms = m.dur_ms;
            }
        }
        free(path);
    }
    pthread_mutex_unlock(&mtx);
    return NULL;
}

void pl_init(void)
{
    running = 1;
    pthread_create(&worker, NULL, meta_worker, NULL);
}

void pl_quit(void)
{
    import_shutdown();
    pthread_mutex_lock(&mtx);
    running = 0;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
    pthread_join(worker, NULL);
}

unsigned pl_structure_revision(void)
{
    pthread_mutex_lock(&mtx);
    unsigned r=gen;
    pthread_mutex_unlock(&mtx);
    return r;
}

unsigned pl_revision(void)
{
    pthread_mutex_lock(&mtx);
    unsigned r=gen+meta_revision;
    pthread_mutex_unlock(&mtx);
    return r;
}

int pl_count(void)
{
    pthread_mutex_lock(&mtx);
    int n = count;
    pthread_mutex_unlock(&mtx);
    return n;
}

void pl_clear(void)
{
    pthread_mutex_lock(&mtx);
    for (int i = 0; i < count; i++) free(items[i].path);
    count = 0;
    gen++;
    pthread_mutex_unlock(&mtx);
}

static int add_to(pl_item **list,int *len,int *capacity,const char *path)
{
    int count=*len,cap=*capacity;pl_item *items=*list;
    if (count >= 10000) return 0;
    if (count == cap) {
        int next = cap ? cap * 2 : 256;
        if (next > 10000) next = 10000;
        pl_item *more = realloc(items, sizeof *items * (size_t)next);
        if (!more) return 0;
        items = more;
        *list=items; *capacity=cap=next;
    }
    char *copy = strdup(path);
    if (!copy) return 0;
    pl_item *it = &items[count++];
    *len=count;
    memset(it, 0, sizeof *it);
    it->path = copy;
    if (radio_is_url(path)) {
        const char *host=strstr(path,"://")+3;
        const char *end=strchr(host,'/');
        snprintf(it->name,sizeof it->name,"Radio: %.*s",end?(int)(end-host):(int)strlen(host),host);
    } else name_from_path(path, it->name, sizeof it->name);
    return 1;
}

static int add_locked(const char *path){return add_to(&items,&count,&cap,path);}

int pl_add_named(const char *path,const char *title)
{
    pthread_mutex_lock(&mtx);
    int ok=add_locked(path);
    if(ok){if(title&&title[0])snprintf(items[count-1].name,sizeof items[count-1].name,"%s",title);gen++;pthread_cond_broadcast(&cv);}
    pthread_mutex_unlock(&mtx);return ok;
}

int pl_add(const char *path)
{
    pthread_mutex_lock(&mtx);
    int ok = add_locked(path);
    if (ok) { gen++; pthread_cond_broadcast(&cv); }
    pthread_mutex_unlock(&mtx);
    return ok;
}

int name_cmp(const char *a, const char *b)
{
    // case-insensitive, numbers compared by value ("2 x" before "10 x")
    while (*a && *b) {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            char *ea, *eb;
            unsigned long long va = strtoull(a, &ea, 10), vb = strtoull(b, &eb, 10);
            if (va != vb) return va < vb ? -1 : 1;
            a = ea; b = eb;
            continue;
        }
        int ca = tolower((unsigned char)*a), cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++; b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

static int cmp_str(const void *x, const void *y) { return name_cmp(*(char *const *)x, *(char *const *)y); }

static int add_dir_rec(const char *dir, int recursive, int depth, int *budget)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    char **files = NULL, **dirs = NULL;
    int nf = 0, nd = 0, cf = 0, cd = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[1024];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (!recursive || depth >= 8) continue;
            if (nd == cd) {
                int next = cd ? cd * 2 : 16;
                char **more = realloc(dirs, sizeof(char *) * (size_t)next);
                if (!more) continue;
                dirs = more; cd = next;
            }
            char *name = strdup(e->d_name);
            if (name) dirs[nd++] = name;
        } else if (dec_supported(e->d_name)) {
            if (nf == cf) {
                int next = cf ? cf * 2 : 64;
                char **more = realloc(files, sizeof(char *) * (size_t)next);
                if (!more) continue;
                files = more; cf = next;
            }
            char *name = strdup(e->d_name);
            if (name) files[nf++] = name;
        }
    }
    closedir(d);
    if (nf) qsort(files, nf, sizeof(char *), cmp_str);
    if (nd) qsort(dirs, nd, sizeof(char *), cmp_str);
    int added = 0;
    for (int i = 0; i < nf; i++) {
        if (*budget > 0) {
            char p[1024];
            snprintf(p, sizeof p, "%s/%s", dir, files[i]);
            pthread_mutex_lock(&mtx);
            int ok = add_locked(p);
            pthread_mutex_unlock(&mtx);
            if (ok) { added++; (*budget)--; }
        }
        free(files[i]);
    }
    for (int i = 0; i < nd; i++) {
        char p[1024];
        snprintf(p, sizeof p, "%s/%s", dir, dirs[i]);
        if (*budget > 0) added += add_dir_rec(p, recursive, depth + 1, budget);
        free(dirs[i]);
    }
    free(files);
    free(dirs);
    return added;
}

static int has_dir_tracks(const char *dir, int recursive, int depth)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char path[1024];
        if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) continue;
        struct stat st;
        if (stat(path, &st) != 0) continue;
        if (S_ISREG(st.st_mode) && dec_supported(e->d_name)) found = 1;
        else if (S_ISDIR(st.st_mode) && recursive && depth < 8)
            found = has_dir_tracks(path, recursive, depth + 1);
    }
    closedir(d);
    return found;
}

int pl_dir_has_tracks(const char *dir, int recursive)
{
    return has_dir_tracks(dir, recursive, 0);
}

static int playlist_is_pls(const char *path)
{
    const char *e=strrchr(path,'.');
    return e && !strcasecmp(e,".pls");
}
static int playlist_entry(const char *line,int pls,char *out,size_t cap)
{
    const char *p=line;
    while (*p==' ' || *p=='\t') p++;
    if (pls) {
        if (strncasecmp(p,"File",4)) return 0;
        p+=4;
        if (!(*p>='0' && *p<='9')) return 0;
        while (*p>='0' && *p<='9') p++;
        if (*p++!='=') return 0;
    } else if (!*p || *p=='#') return 0;
    while (*p==' ' || *p=='\t') p++;
    if (!*p) return 0;
    snprintf(out,cap,"%s",p);
    size_t n=strlen(out);
    while (n && (out[n-1]==' ' || out[n-1]=='\t')) out[--n]=0;
    return n>0;
}

int pl_add_dir(const char *dir, int recursive)
{
    int budget = 10000;
    int n = add_dir_rec(dir, recursive, 0, &budget);
    pthread_mutex_lock(&mtx);
    gen++;
    pthread_cond_broadcast(&cv);
    pthread_mutex_unlock(&mtx);
    return n;
}

int pl_get(int i, pl_item *out)
{
    pthread_mutex_lock(&mtx);
    int ok = i >= 0 && i < count;
    if (ok) *out = items[i];
    pthread_mutex_unlock(&mtx);
    return ok;
}

const char *pl_path(int i)
{
    pthread_mutex_lock(&mtx);
    const char *p = i >= 0 && i < count ? items[i].path : NULL;
    pthread_mutex_unlock(&mtx);
    return p;
}

void pl_set_hint(int first)
{
    pthread_mutex_lock(&mtx);
    hint = first < 0 ? 0 : first;
    pthread_mutex_unlock(&mtx);
}

long long pl_total_ms(int *complete)
{
    pthread_mutex_lock(&mtx);
    long long t = 0;
    int all = 1;
    for (int i = 0; i < count; i++) { t += items[i].dur_ms; if (!items[i].has_meta) all = 0; }
    pthread_mutex_unlock(&mtx);
    if (complete) *complete = all;
    return t;
}

void pl_remove(int i)
{
    pthread_mutex_lock(&mtx);
    if (i >= 0 && i < count) {
        free(items[i].path);
        memmove(items + i, items + i + 1, sizeof *items * (count - i - 1));
        count--;
        gen++;
    }
    pthread_mutex_unlock(&mtx);
}

int pl_move(int from,int to)
{
    pthread_mutex_lock(&mtx);
    int ok=from>=0&&from<count&&to>=0&&to<count;
    if(ok&&from!=to){pl_item item=items[from];if(from<to)memmove(items+from,items+from+1,(to-from)*sizeof *items);else memmove(items+to+1,items+to,(from-to)*sizeof *items);items[to]=item;gen++;}
    pthread_mutex_unlock(&mtx);return ok;
}

int pl_save_m3u(const char *path)
{
    char tmp[1200];
    if(snprintf(tmp,sizeof tmp,"%s.tmp.XXXXXX",path)>=(int)sizeof tmp)return 0;
    int fd=mkstemp(tmp);if(fd<0)return 0;
    FILE *f=fdopen(fd,"w");if(!f){close(fd);unlink(tmp);return 0;}
    int ok=fputs("#EXTM3U\n",f)>=0;
    pthread_mutex_lock(&mtx);
    for(int i=0;ok&&i<count;i++){
        if(strpbrk(items[i].path,"\r\n")){ok=0;break;}
        if(radio_is_url(items[i].path)&&fprintf(f,"#EXTINF:-1,%.*s\n",(int)strcspn(items[i].name,"\r\n"),items[i].name)<0)ok=0;
        if(fprintf(f,"%s\n",items[i].path)<0)ok=0;
    }
    pthread_mutex_unlock(&mtx);
    if(fflush(f)||fsync(fd))ok=0;
    if(fclose(f))ok=0;
    if(ok&&rename(tmp,path)==0)return 1;
    unlink(tmp);return 0;
}

/* Parse off-queue. The restore path keeps missing tracks; external imports
 * validate entries before committing and never destroy a working queue on failure. */
static void free_rows(pl_item *v,int n){for(int i=0;i<n;i++)free(v[i].path);free(v);}
static int parse_list(const char *path,int strict,pl_item **out,int *capacity,int async){
    int fd=open(path,O_RDONLY|O_NONBLOCK);if(fd<0)return 0;
    struct stat input;
    if(fstat(fd,&input)||!S_ISREG(input.st_mode)){close(fd);return 0;}
    FILE *f=fdopen(fd,"r");if(!f){close(fd);return 0;}
    char line[2048],item[2048],base[2048],next_title[160]="";
    if(snprintf(base,sizeof base,"%s",path)>=(int)sizeof base){fclose(f);return 0;}
    char *sl=strrchr(base,'/');if(sl)*sl=0;else strcpy(base,".");
    int pls=playlist_is_pls(path),n=0,first=1,failed=0;
    while(n<10000&&fgets(line,sizeof line,f)){
        if(async&&__atomic_load_n(&import_cancel,__ATOMIC_RELAXED)){failed=1;break;}
        strip_playlist_bom(line,&first);
        if(!strchr(line,'\n')&&!feof(f)){int c;while((c=fgetc(f))!='\n'&&c!=EOF){}next_title[0]=0;continue;}
        line[strcspn(line,"\r\n")]=0;
        if(!pls&&!strncmp(line,"#EXTINF:",8)){
            const char *comma=strchr(line,',');snprintf(next_title,sizeof next_title,"%s",comma?comma+1:"");continue;
        }
        if(!playlist_entry(line,pls,item,sizeof item))continue;
        char full[2048],norm[2048];int usable=1;
        if(ambient_id(item)>=0||radio_is_url(item)||item[0]=='/')snprintf(full,sizeof full,"%s",item);
        else if(strstr(item,"://"))usable=0;
        else if(snprintf(full,sizeof full,"%s/%s",base,item)>=(int)sizeof full)usable=0;
        if(usable&&!radio_is_url(full)&&ambient_id(full)<0){
            for(char *c=full;*c;c++)if(*c=='\\')*c='/';
            if(!path_normalize(full,norm,sizeof norm))usable=0;
            else {snprintf(full,sizeof full,"%s",norm);
                if(strict){struct stat st;usable=dec_supported(full)&&!stat(full,&st)&&S_ISREG(st.st_mode)&&!access(full,R_OK);}
            }
        }
        if(usable){if(!add_to(out,&n,capacity,full)){failed=1;break;}
            if(next_title[0])snprintf((*out)[n-1].name,sizeof (*out)[n-1].name,"%s",next_title);}
        next_title[0]=0;
    }
    if(ferror(f))failed=1;
    fclose(f);if(failed){free_rows(*out,n);*out=NULL;*capacity=0;return 0;}return n;
}
static int commit_list(pl_item *v,int vc,int n,int replace){
    if(!n){free(v);return 0;}
    int parsed=n;
    pthread_mutex_lock(&mtx);
    if(replace){free_rows(items,count);items=v;count=n;cap=vc;v=NULL;hint=0;}
    else{
        if(n>10000-count)n=10000-count;
        int total=count+n;
        if(total>cap){pl_item *p=realloc(items,(size_t)total*sizeof *items);if(p){items=p;cap=total;}else n=0;}
        if(n){memcpy(items+count,v,(size_t)n*sizeof *v);count+=n;}
    }
    if(n){gen++;pthread_cond_broadcast(&cv);}
    pthread_mutex_unlock(&mtx);
    if(v){for(int i=n;i<parsed;i++)free(v[i].path);
        free(v);
    }
    return n;
}
static int load_list(const char *path,int strict,int replace){
    pl_item *v=NULL;int vc=0,n=parse_list(path,strict,&v,&vc,0);
    return commit_list(v,vc,n,replace);
}
static void *import_worker(void *arg){
    (void)arg;
    pl_item *v=NULL;int cap=0,n=parse_list(import_path,1,&v,&cap,1);
    pthread_mutex_lock(&mtx);import_rows=v;import_cap=cap;import_n=n;import_done=1;pthread_mutex_unlock(&mtx);
    return NULL;
}
int pl_import_begin(const char *path,int replace){
    if(import_active||strlen(path)>=sizeof import_path)return 0;
    strcpy(import_path,path);import_replace=replace;import_revision=pl_structure_revision();
    import_done=0;__atomic_store_n(&import_cancel,0,__ATOMIC_RELAXED);
    if(pthread_create(&import_thread,NULL,import_worker,NULL))return 0;
    import_active=1;return 1;
}
/* Called only on UI thread. Parse worker never changes the live queue. */
int pl_import_poll(int *result,int *replace){
    if(!import_active)return 0;
    pthread_mutex_lock(&mtx);int done=import_done;pthread_mutex_unlock(&mtx);
    if(!done)return 0;
    pthread_join(import_thread,NULL);import_active=0;*replace=import_replace;
    if(import_revision!=pl_structure_revision()){free_rows(import_rows,import_n);*result=-1;}
    else *result=commit_list(import_rows,import_cap,import_n,import_replace);
    import_rows=NULL;import_n=import_cap=0;return 1;
}
static void import_shutdown(void){
    if(!import_active)return;
    __atomic_store_n(&import_cancel,1,__ATOMIC_RELAXED);pthread_join(import_thread,NULL);
    free_rows(import_rows,import_n);import_rows=NULL;import_active=0;import_n=import_cap=0;
}
int pl_load_m3u(const char *path){return load_list(path,0,0);}
int pl_import_m3u(const char *path,int replace){return load_list(path,1,replace);}
int pl_m3u_has_tracks(const char *path){pl_item *v=NULL;int cap=0,n=parse_list(path,1,&v,&cap,0);free_rows(v,n);return n>0;}
