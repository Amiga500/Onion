/* MiniCinema's tiny Linux framebuffer video browser.
 * Copyright (C) 2026 MiniCinema contributors.
 * GPL-3.0-or-later. See App/MiniCinema/LICENSE.
 *
 * No dependency on SDL, FFmpeg or glibc. Intended as a bootstrap browser on
 * the 640x480 Miyoo Mini family until our integrated SDL2 UI is ready.
 * Static ARM EABI Linux syscalls; NOT a general-purpose Linux GUI library.
 */
#include <linux/fb.h>
#include <linux/types.h>
#include <asm/fcntl.h> /* ARM-specific O_DIRECTORY / O_NOFOLLOW values */
#include <asm/stat.h> /* ARM EABI stat64 layout */
#include "ui_assets.h"
#include "ui_latin.h"

_Static_assert(O_DIRECTORY == 040000, "ARM O_DIRECTORY must not be O_DIRECT");

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef unsigned long usize;
#include "minicinema_png.h"
#define SD_ROOT "/mnt/SDCARD"
#define DEFAULT_ROOT SD_ROOT "/Media/Videos"
#define MENU_SWAP_FLAG SD_ROOT "/.tmp_update/config/.swapab"
#define SELECT_FILE "/tmp/minicinema_selected"
#define FOLDER_FILE "/mnt/SDCARD/App/MiniCinema/data/.last-folder.txt"
#define BROWSER_SELECTION_FILE "/mnt/SDCARD/App/MiniCinema/data/.browser-selection.txt"
#define LAST_FILE "/mnt/SDCARD/App/MiniCinema/data/.last-file.txt"
#define SCROLL_FILE "/mnt/SDCARD/App/MiniCinema/data/.last-scroll.txt"
#define ERROR_FILE "/tmp/minicinema_error"
#define PROGRESS_FILE "/mnt/SDCARD/App/MiniCinema/resume/index.tsv"
#define COMPLETED_FILE "/mnt/SDCARD/App/MiniCinema/resume/completed.tsv"
#define BAD_FILE "/mnt/SDCARD/App/MiniCinema/resume/bad.tsv"
#define PLAYLIST_FILE "/mnt/SDCARD/App/MiniCinema/data/playlist.txt"
#define PLAYLIST_TEMP PLAYLIST_FILE ".tmp"
#define SETTINGS_FILE "/mnt/SDCARD/App/MiniCinema/data/player-settings.conf"
#define HELP_PNG "/mnt/SDCARD/App/MiniCinema/help/controls.png"
#define HELP_SWAPPED_PNG "/mnt/SDCARD/App/MiniCinema/help/controls-swapped.png"
#define OVERLAY_DIR "/mnt/SDCARD/App/MiniCinema/overlays"
#define MAX_OVERLAYS 32
#define SETTINGS_TEMP "/mnt/SDCARD/App/MiniCinema/data/.player-settings.browser.tmp"
#define RESTART_FILE "/tmp/minicinema_restart"
#define DELETE_NEXT_FILE "/tmp/minicinema_delete_next"
#define MAX_ITEMS 512
#define NAME_MAXLEN 255
#define PATH_CAP 1024
/* Keep the complete setting within the player's existing 768-byte line reader. */
#define ROOT_MAXLEN 750
static char video_root[PATH_CAP]=DEFAULT_ROOT;
#define AT_FDCWD (-100)
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define POLLIN 1
#define SYS_exit 1
#define SYS_read 3
#define SYS_write 4
#define SYS_openat 322
#define SYS_close 6
#define SYS_ioctl 54
#define SYS_munmap 91
#define SYS_poll 168
#define SYS_mmap2 192
#define SYS_getdents64 217
#define SYS_fstatat64 327
#define SYS_unlinkat 328
#define SYS_renameat 329

static inline long call1(long n, long a) {
    register long r0 __asm__("r0")=a;
    register long r7 __asm__("r7")=n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r7) : "memory", "cc");
    return r0;
}
static inline long call3(long n, long a, long b, long c) {
    register long r0 __asm__("r0")=a;
    register long r1 __asm__("r1")=b;
    register long r2 __asm__("r2")=c;
    register long r7 __asm__("r7")=n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7) : "memory", "cc");
    return r0;
}
static inline long call4(long n, long a, long b, long c, long d) {
    register long r0 __asm__("r0")=a;
    register long r1 __asm__("r1")=b;
    register long r2 __asm__("r2")=c;
    register long r3 __asm__("r3")=d;
    register long r7 __asm__("r7")=n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3), "r"(r7) : "memory", "cc");
    return r0;
}
static inline long call6(long n, long a, long b, long c,
                         long d, long e, long f) {
    register long r0 __asm__("r0")=a;
    register long r1 __asm__("r1")=b;
    register long r2 __asm__("r2")=c;
    register long r3 __asm__("r3")=d;
    register long r4 __asm__("r4")=e;
    register long r5 __asm__("r5")=f;
    register long r7 __asm__("r7")=n;
    __asm__ volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3),
                     "r"(r4), "r"(r5), "r"(r7) : "memory", "cc");
    return r0;
}
static int open_ro(const char *path) {
    return (int)call4(SYS_openat, AT_FDCWD, (long)path, O_RDONLY|O_CLOEXEC, 0);
}
/* Shared RedOnion menu preference: successful open, even for an empty flag. */
static int menu_ab_swapped;
static void load_menu_ab_swap(void){
    int fd=open_ro(MENU_SWAP_FLAG);
    menu_ab_swapped=fd>=0;
    if(fd>=0)call1(SYS_close,fd);
}
static int open_dir(const char *path) {
    return (int)call4(SYS_openat, AT_FDCWD, (long)path, O_RDONLY|O_DIRECTORY|O_CLOEXEC, 0);
}
static int write_file(const char *path, const char *data) {
    int fd=(int)call4(SYS_openat, AT_FDCWD, (long)path, O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC, 0644);
    usize n=0;
    if (fd<0) return -1;
    while (data[n]) ++n;
    if (call3(SYS_write,fd,(long)data,n)!=(long)n) {call1(SYS_close,fd); return -1;}
    call1(SYS_close,fd);
    return 0;
}
static int read_file(const char *path, char *dst, unsigned cap) {
    int fd=open_ro(path);
    long n;
    unsigned i;
    if (fd<0 || cap<2) return -1;
    n=call3(SYS_read,fd,(long)dst,cap-1);
    call1(SYS_close,fd);
    if (n<=0) return -1;
    dst[n]=0;
    for (i=0;i<(unsigned)n;++i) if (dst[i]=='\n' || dst[i]=='\r') {dst[i]=0; break;}
    return 0;
}
static usize str_len(const char *s) {usize n=0;while(s[n])++n;return n;}
static int str_copy(char *to, usize capacity, const char *src) {
    usize i=0;
    if (!capacity) return -1;
    while (src[i] && i+1<capacity) {to[i]=src[i];++i;}
    to[i]=0;
    return src[i]?-1:0;
}
static u8 fold(u8 c){return c>='A'&&c<='Z'?c+32:c;}
static int ci_cmp(const char *a,const char *b){
    while (*a && *b && fold((u8)*a)==fold((u8)*b)){++a;++b;}
    return (int)fold((u8)*a)-(int)fold((u8)*b);
}
/* Natural ASCII ordering: Episode 2 before Episode 10, without integer overflow. */
static int natural_cmp(const char *a, const char *b){
    while (*a && *b) {
        if (*a>='0' && *a<='9' && *b>='0' && *b<='9') {
            const char *ae=a,*be=b,*an=a,*bn=b;
            while(*ae>='0' && *ae<='9')++ae;
            while(*be>='0' && *be<='9')++be;
            while(an<ae-1 && *an=='0')++an;
            while(bn<be-1 && *bn=='0')++bn;
            usize al=(usize)(ae-an),bl=(usize)(be-bn);
            if(al!=bl)return al<bl?-1:1;
            for(usize i=0;i<al;i++)if(an[i]!=bn[i])return an[i]<bn[i]?-1:1;
            /* Equal numeric value: use fewer leading zeroes first. */
            if(ae-a!=be-b)return ae-a<be-b?-1:1;
            a=ae;b=be;continue;
        }
        if(fold((u8)*a)!=fold((u8)*b))return (int)fold((u8)*a)-(int)fold((u8)*b);
        ++a;++b;
    }
    return (int)fold((u8)*a)-(int)fold((u8)*b);
}
static int ends_with(const char *s,const char *tail){
    usize n=str_len(s),m=str_len(tail);
    while(m && n && s[n-1]==tail[m-1]){n--;m--;}
    return !m;
}
static int str_equal(const char *a,const char *b){
    while(*a&&*b&&*a==*b){++a;++b;}return *a==*b;
}
static int path_under(const char *root,const char *p){
    usize i=0;
    while(root[i] && root[i]==p[i])++i;
    return root[i]==0 && (p[i]==0||p[i]=='/');
}
static int path_under_root(const char *p){return path_under(video_root,p);}
/* Walk each component without following symlinks. No lexical traversal,
 * trailing separators or line-protocol control characters are accepted. */
static int open_sd_directory(const char *path){
    if(!path_under(SD_ROOT,path) || str_len(path)>=PATH_CAP)return -1;
    int fd=open_dir(SD_ROOT);
    if(fd<0)return -1;
    const char *q=path+sizeof(SD_ROOT)-1;
    while(*q){
        char component[NAME_MAXLEN+1];unsigned n=0;
        ++q;
        while(*q && *q!='/'){
            if(n>=NAME_MAXLEN || *q=='\r' || *q=='\n' || *q=='\t')goto bad;
            component[n++]=*q++;
        }
        component[n]=0;
        if(!n || str_equal(component,".") || str_equal(component,".."))goto bad;
        int next=(int)call4(SYS_openat,fd,(long)component,
                            O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC,0);
        if(next<0)goto bad;
        call1(SYS_close,fd);fd=next;
    }
    return fd;
bad:
    call1(SYS_close,fd);return -1;
}
static int valid_video_root(const char *path){
    if(str_len(path)>ROOT_MAXLEN)return 0;
    int fd=open_sd_directory(path);
    if(fd<0)return 0;
    call1(SYS_close,fd);return 1;
}
/* Direct stderr diagnostics (no libc): the launcher captures these in
 * App/MiniCinema/reports/last-play.log only with RedOnion logging enabled.
 * Kernel errors are returned as -errno. */
static void diag_puts(const char *s){
    call3(SYS_write,2,(long)s,str_len(s));
}
static void scan_error(const char *operation,long result,const char *path){
    char digits[12];unsigned n=0;
    unsigned err=(unsigned)(result<0?-result:result);
    diag_puts("MiniCinema browser: ");
    diag_puts(operation);
    diag_puts(" failed: ");
    diag_puts(path);
    diag_puts(" (errno=");
    do{digits[n++]=(char)('0'+err%10);err/=10;}while(err&&n<sizeof(digits));
    while(n){char c=digits[--n];call3(SYS_write,2,(long)&c,1);}
    diag_puts(")\n");
}
static int append_path(char *out,usize cap,const char *dir,const char *name){
    usize i=0, j=0;
    while(dir[i]&&i+1<cap){out[i]=dir[i];++i;}
    if(dir[i] || i+1>=cap) return -1;
    out[i++]='/';
    while(name[j]&&i+1<cap)out[i++]=name[j++];
    out[i]=0;
    return name[j]?-1:0;
}
static int has_video_ext(const char *name){
    usize n=str_len(name),i;
    const char *ext;
    if (n<4) return 0;
    for (i=n;i>0;--i) if(name[i-1]=='.') break;
    if(i==0) return 0;
    ext=name+i;
    return ci_cmp(ext,"mp4")==0||ci_cmp(ext,"mkv")==0||ci_cmp(ext,"avi")==0||
           ci_cmp(ext,"mov")==0||ci_cmp(ext,"m4v")==0||ci_cmp(ext,"webm")==0||
           ci_cmp(ext,"mpg")==0||ci_cmp(ext,"mpeg")==0||ci_cmp(ext,"wmv")==0||
           ci_cmp(ext,"flv")==0||ci_cmp(ext,"ts")==0||ci_cmp(ext,"3gp")==0||
           ci_cmp(ext,"ogv")==0;
}
struct item {char name[256];u8 is_dir;u8 resumable;u8 percent;u8 done;u8 bad;
    u8 date_valid;u32 mtime,mtime_ns;};
/* 0: natural A-Z; 1: Z-A; 2: newest; 3: oldest. */
static int browser_sort;
static const char *sort_names[]={"Name (A-Z)","Name (Z-A)",
    "Date (newest first)","Date (oldest first)"};
static struct item items[MAX_ITEMS];
static unsigned nitems, cursor, scrollpos;
#define ROWS_PER_PAGE 8
static char cwd[PATH_CAP], filepath[PATH_CAP];
static int picker_open;
static char picker_dir[PATH_CAP];
static unsigned picker_old_cursor,picker_old_scroll;
static const char *picker_error;
static int omitted;
static int show_error;
static char browser_error[96];
struct linux_dirent64 {unsigned long long ino;long long off;u16 reclen;u8 type;char name[];};
/* Battery is only sampled when Y is pressed. Onion/RedOnion publishes the
 * preferred percentage in /tmp/percBat. Some devices expose a sysfs battery. */
/* RedOnion writes 500 to /tmp/percBat while charging: no percentage is known. */
#define BATTERY_CHARGING 500
static int percent_text(const char *text){
    unsigned value=0,digits=0;
    while(*text==' '||*text=='\t')text++;
    while(*text>='0' && *text<='9'){
        value=value*10u+(unsigned)(*text++-'0');
        if(++digits>3)return -1;
    }
    while(*text==' '||*text=='\t')text++;
    return digits && !*text && (value<=100 || value==BATTERY_CHARGING) ? (int)value : -1;
}
static int read_battery_level(void){
    char buf[64];
    if(read_file("/tmp/percBat",buf,sizeof(buf))==0){
        int n=percent_text(buf);
        if(n>=0)return n;
    }
    int fd=open_dir("/sys/class/power_supply");
    if(fd<0)return -1;
    char entries[2048];
    long count;
    while((count=call3(SYS_getdents64,fd,(long)entries,sizeof(entries)))>0){
        int pos=0;
        while(pos<count){
            struct linux_dirent64 *e=(struct linux_dirent64*)(entries+pos);
            char base[256],path[320],type[64];
            int n;
            if(e->reclen<20 || e->reclen>count-pos){
                call1(SYS_close,fd);return -1;
            }
            pos+=e->reclen;
            if(e->name[0]=='.')continue;
            if(append_path(base,sizeof(base),"/sys/class/power_supply",e->name)<0 ||
               append_path(path,sizeof(path),base,"type")<0 ||
               read_file(path,type,sizeof(type))<0 || ci_cmp(type,"Battery")!=0 ||
               append_path(path,sizeof(path),base,"capacity")<0 ||
               read_file(path,buf,sizeof(buf))<0)continue;
            n=percent_text(buf);
            if(n>=0){call1(SYS_close,fd);return n;}
        }
    }
    call1(SYS_close,fd);
    return -1;
}
static void uint_to_text(unsigned value,char *out);
static int battery_visible, battery_value=-1;
/* Actions and Sort are browser-only. Confirmation requires a fresh A press. */
static int actions_open,actions_selection,sort_open,sort_selection;
static int restart_confirm,delete_confirm,delete_notice;
static int selected_video(void){return nitems && !items[cursor].is_dir;}
static int actions_count(void){return selected_video()?3:nitems?2:1;}
static int previews_enabled=1;
/* Settings: -1 root; 0 playback, 1 controls, 2 audio, 3 subtitles,
 * 4 browser, 5 power & battery; Help is a root-only action. */
static int settings_open,settings_page=-1,settings_selection;
static int opt_b_second_exit=1;
static const char *playback_modes[]={"Single video","Play in order","Repeat video","Repeat directory","Shuffle","Shuffle repeat"};
static int opt_playback_mode,opt_sub_delay,opt_sub_size=1,opt_sub_position;
static int opt_audio_delay,opt_auto_preview=-1,opt_video_scaler=1,opt_default_aspect;
/* Store the actual MHz; only the four supported values are accepted. */
static const int cpu_boost_values[]={0,1400,1600,1800};
static const char *cpu_boost_names[]={"Off","1400 MHz","1600 MHz","1800 MHz"};
static int opt_cpu_boost; /* Index into cpu_boost_values. */
/* Nonzero only while an increase awaits explicit confirmation. */
static int cpu_boost_pending;
static int opt_performance_mode; /* Quality=0, Balanced=1 (default), Speed=2. */
static int opt_pause_dim_seconds=30, opt_night_mode;
static int opt_sleep_timer_minutes; /* -1: end of video; 0: off */
static int opt_audio_language, opt_subtitle_language;
static int opt_low_battery_notice, opt_x_action, opt_osd_seconds=2, opt_subtitles_enabled=1;
static char opt_screen_overlay[64];
static char overlay_names[MAX_OVERLAYS][64];
static unsigned overlay_count;
static int help_open, help_ready;
static const char *x_action_names[] = {
    "Off", "Audio track", "Subtitles", "Screen overlay", "Mute",
    "Cycle overlays", "Live stats", "Close OSD", "Restart video",
    "Next video", "Next chapter", "Exit player", "Next frame", "Take preview"
};
#define MC_X_ACTION_COUNT (sizeof(x_action_names)/sizeof(x_action_names[0]))
/* Auto first; English, Spanish, French, German; remaining names A-Z. */
static const char *mc_languages[]={"Auto","English","Spanish","French","German",
    "Arabic","Chinese","Danish","Dutch","Finnish","Italian","Japanese",
    "Norwegian","Polish","Portuguese","Swedish","Turkish"};
static const char *mc_language_codes[]={"auto","eng","spa","fra","deu",
    "ara","zho","dan","nld","fin","ita","jpn","nor","pol","por","swe","tur"};
#define MC_LANG_COUNT (sizeof(mc_language_codes)/sizeof(mc_language_codes[0]))
static int mc_language_index(const char *name){
    for(unsigned i=0;i<MC_LANG_COUNT;i++)if(str_equal(name,mc_language_codes[i]))return (int)i;
    if(str_equal(name,"dut"))return 8; /* Dutch */
    if(str_equal(name,"chi"))return 6; /* Chinese */
    return 0;
}
static void copy_overlay_name(char *dest,const char *src){
    usize i=0;
    while(src[i] && i<63){dest[i]=src[i];i++;}
    dest[i]=0;
}
static int is_png_file(const char *n){
    usize len=str_len(n);
    return len>4 && n[len-4]=='.' && fold((u8)n[len-3])=='p' &&
           fold((u8)n[len-2])=='n' && fold((u8)n[len-1])=='g';
}
static void load_overlay_names(void){
    char buf[4096];int fd=open_dir(OVERLAY_DIR);long n;
    overlay_count=0;
    if(fd<0)return;
    while((n=call3(SYS_getdents64,fd,(long)buf,sizeof(buf)))>0){
        int off=0;
        while(off<n){
            struct linux_dirent64 *e=(struct linux_dirent64*)(buf+off);
            if(e->reclen<20 || e->reclen>n-off)goto end;
            off+=e->reclen;
            if(e->name[0]=='.' || (e->type!=8 && e->type!=0) ||
               !is_png_file(e->name) || str_len(e->name)>=64)continue;
            if(overlay_count>=MAX_OVERLAYS)goto end;
            unsigned i=overlay_count++;
            while(i>0 && ci_cmp(overlay_names[i-1],e->name)>0){
                copy_overlay_name(overlay_names[i],overlay_names[i-1]);i--;
            }
            copy_overlay_name(overlay_names[i],e->name);
        }
    }
end:
    call1(SYS_close,fd);
}
static int opt_startup_osd_immediate;
static int opt_start_aspect_shortcut=1, opt_a_pause_shortcut;

static int remember_resume=1;
static int shoulder_l1_r1=0, shoulder_l2_r2=0;
#define FOLDER_CACHE_SIZE 32
static struct {char path[PATH_CAP];unsigned count;int valid;} folder_cache[FOLDER_CACHE_SIZE];
static unsigned folder_cache_next;
static unsigned count_folder_videos(const char *path){
    char buf[4096], child[PATH_CAP];long n;unsigned total=0;
    int fd;
    for(unsigned i=0;i<FOLDER_CACHE_SIZE;i++)
        if(folder_cache[i].valid && str_equal(folder_cache[i].path,path))
            return folder_cache[i].count;
    fd=open_dir(path);
    if(fd<0)return 0;
    while((n=call3(SYS_getdents64,fd,(long)buf,sizeof(buf)))>0){
        long off=0;
        while(off<n){
            struct linux_dirent64 *e=(struct linux_dirent64*)(buf+off);
            if(e->reclen<20 || e->reclen>n-off)goto done;
            off+=e->reclen;
            if(e->name[0]=='.' || !has_video_ext(e->name) || e->type==4)continue;
            if(e->type==0){
                if(append_path(child,sizeof(child),path,e->name)<0)continue;
                int check=open_dir(child);
                if(check>=0){call1(SYS_close,check);continue;}
            }
            total++;
        }
    }
done:
    call1(SYS_close,fd);
    unsigned index=folder_cache_next++%FOLDER_CACHE_SIZE;
    folder_cache[index].valid=str_copy(folder_cache[index].path,PATH_CAP,path)==0;
    folder_cache[index].count=total;
    return total;
}

static int item_cmp(const struct item *a,const struct item *b){
    if(a->is_dir!=b->is_dir)return a->is_dir?-1:1;
    if(a->is_dir || browser_sort==0)return natural_cmp(a->name,b->name);
    if(browser_sort==1)return natural_cmp(b->name,a->name);
    if(a->date_valid!=b->date_valid)return a->date_valid?-1:1;
    if(a->date_valid){
        if(a->mtime!=b->mtime)return (a->mtime>b->mtime)==(browser_sort==2)?-1:1;
        if(a->mtime_ns!=b->mtime_ns)return (a->mtime_ns>b->mtime_ns)==(browser_sort==2)?-1:1;
    }
    return natural_cmp(a->name,b->name);
}
static int scan_dir(void){
    const char *dirpath=picker_open?picker_dir:cwd;
    int fd=open_sd_directory(dirpath), r;
    char buf[4096];
    nitems=cursor=scrollpos=0;omitted=0;
    if(fd<0){scan_error("open directory",fd,dirpath);return -1;}
    while((r=(int)call3(SYS_getdents64,fd,(long)buf,sizeof(buf)))>0){
        int p=0;
        while(p<r){
            struct linux_dirent64 *e=(struct linux_dirent64*)(buf+p);
            int dir=0;
            if(e->reclen<20 || e->reclen>r-p){
                diag_puts("MiniCinema browser: invalid directory entry\n");
                call1(SYS_close,fd);
                return -1;
            }
            p+=e->reclen;
            if(e->name[0]=='.') continue; /* hides dotfiles and traversal */
            if(str_len(e->name)>NAME_MAXLEN) continue;
            if(e->type==4) dir=1;
            else if(e->type==8) dir=0;
            else {
                int f=(int)call4(SYS_openat,fd,(long)e->name,
                                 O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC,0);
                if(f>=0){dir=1;call1(SYS_close,f);}
            }
            if(picker_open){
                if(!dir)continue;
            }else{
                if(dir && ci_cmp(e->name,"Imgs")==0)continue;
                if(!dir&&!has_video_ext(e->name))continue;
            }
            if(nitems>=MAX_ITEMS){omitted=1;continue;}
            str_copy(items[nitems].name,sizeof(items[nitems].name),e->name);
            items[nitems].is_dir=dir;
            items[nitems].resumable=0;
            items[nitems].percent=0;
            items[nitems].done=0;
            items[nitems].date_valid=0;
            items[nitems].mtime=items[nitems].mtime_ns=0;
            if(!dir && browser_sort>=2){
                struct stat64 st;
                if(call4(SYS_fstatat64,fd,(long)e->name,(long)&st,0)==0){
                    items[nitems].date_valid=1;
                    items[nitems].mtime=(u32)st.st_mtime;
                    items[nitems].mtime_ns=(u32)st.st_mtime_nsec;
                }
            }
            nitems++;
        }
    }
    if(r<0)scan_error("read directory",r,dirpath);
    call1(SYS_close,fd);
    if(r<0)return -1;
    /* Stable directory-first insertion sort; names break date ties. */
    for(unsigned i=1;i<nitems;++i){
        struct item tmp=items[i];
        unsigned j=i;
        while(j>0 && item_cmp(&items[j-1],&tmp)>0){
            items[j]=items[j-1];--j;
        }
        items[j]=tmp;
    }
    return 0;
}
/* Both history indexes may grow beyond 64 KiB. Stream line-by-line rather
 * than silently ignoring newer entries. Skip overlong/corrupt records. */
static void apply_history_line(char *line, int completed){
    char *tab=0,*tab2=0;
    unsigned seconds=0,duration=0;
    if(completed == 0){
        for(char *q=line;*q;q++)if(*q=='\t'){
            if(!tab)tab=q;else if(!tab2)tab2=q;
        }
        if(!tab)return;
        *tab++=0;
        if(tab2)*tab2++=0;
        for(char *q=tab;*q>='0'&&*q<='9';q++){
            if(seconds>100000000)return;
            seconds=seconds*10+(unsigned)(*q-'0');
        }
        if(tab2)for(char *q=tab2;*q>='0'&&*q<='9';q++){
            if(duration>100000000)break;
            duration=duration*10+(unsigned)(*q-'0');
        }
        if(!seconds)return;
    }
    /* Match the directory prefix once, including its path separator. */
    const char *name=line;
    for(const char *p=cwd;*p;p++,name++)if(*name!=*p)return;
    if(*name++!='/')return;
    if(!*name)return;
    for(unsigned i=0;i<nitems;i++){
        if(items[i].is_dir || !str_equal(name,items[i].name))continue;
        if(completed == 1) items[i].done=1;
        else if(completed == 2) items[i].bad=1;
        else {
            items[i].resumable=1;
            if(duration){
                u32 pct=seconds<=1000000 && duration<=1000000 ?
                        seconds*100u/duration : 0;
                items[i].percent=(u8)(pct>99?99:pct);
                if(!items[i].percent)items[i].percent=1;
            }
        }
        break;
    }
}
static void scan_history(const char *path,int completed){
    char readbuf[4096],line[PATH_CAP+48];
    unsigned used=0;int overflow=0;
    int fd=open_ro(path);
    if(fd<0)return;
    for(;;){
        long n=call3(SYS_read,fd,(long)readbuf,sizeof(readbuf));
        if(n<=0)break;
        for(long k=0;k<n;k++){
            char c=readbuf[k];
            if(c=='\n'){
                if(!overflow && used){line[used]=0;apply_history_line(line,completed);}
                used=0;overflow=0;
            }else if(!overflow){
                if(used+1<sizeof(line))line[used++]=c;
                else overflow=1;
            }
        }
    }
    if(!overflow && used){line[used]=0;apply_history_line(line,completed);}
    call1(SYS_close,fd);
}
static void load_resume_marks(void){
    for(unsigned i=0;i<nitems;i++){
        items[i].resumable=0;items[i].percent=0;items[i].done=0;items[i].bad=0;
    }
    if(remember_resume){
        scan_history(PROGRESS_FILE,0);
        scan_history(COMPLETED_FILE,1);
        /* A new saved position takes precedence over an older END record,
         * including if the completion index could not be updated. */
        for(unsigned i=0;i<nitems;i++)if(items[i].resumable)items[i].done=0;
    }
    scan_history(BAD_FILE,2);
}
/* The browser has no libc. Read the small global preferences file using
 * direct syscalls; reject oversized files instead of silently losing keys. */
static int parse_setting_number(const char *str,int *out){
    int negative=0;unsigned n=0,digits=0;
    if(*str=='-'){negative=1;str++;}
    for(;*str;str++){
        if(*str=='\r' || *str=='\n')break;
        if(*str<'0' || *str>'9' || n>1000000)return 0;
        n=n*10+(unsigned)(*str-'0');digits++;
    }
    if(!digits)return 0;
    *out=negative?-(int)n:(int)n;
    return 1;
}
static void load_browser_settings(void){
    char data[8192];unsigned used=0;
    int fd=open_ro(SETTINGS_FILE);
    str_copy(video_root,sizeof(video_root),DEFAULT_ROOT);
    previews_enabled=1;remember_resume=1;browser_sort=0;
    shoulder_l1_r1=shoulder_l2_r2=0;
    int legacy_auto_next=0;
    opt_playback_mode=-1;
    opt_sub_delay=opt_sub_position=opt_audio_delay=0;
    opt_sub_size=1;opt_auto_preview=-1;opt_video_scaler=1;opt_default_aspect=0;
    opt_performance_mode=1;opt_cpu_boost=0;
    opt_pause_dim_seconds=30;opt_night_mode=0;
    opt_audio_language=opt_subtitle_language=0;
    opt_low_battery_notice=0;opt_x_action=0;opt_osd_seconds=2;
    opt_sleep_timer_minutes=0;
    opt_subtitles_enabled=1;opt_screen_overlay[0]=0;
    opt_startup_osd_immediate=0;
    opt_start_aspect_shortcut=1;opt_a_pause_shortcut=0;
    opt_b_second_exit=1;
    if(fd<0){opt_playback_mode=0;return;}
    while(used+1<sizeof(data)){
        long n=call3(SYS_read,fd,(long)data+used,sizeof(data)-1-used);
        if(n<=0)break;
        used+=(unsigned)n;
    }
    call1(SYS_close,fd);data[used]=0;
    char *line=data;
    while(*line){
        char *end=line;
        while(*end && *end!='\n')end++;
        char saved=*end;*end=0;
        if(end>line && end[-1]=='\r')end[-1]=0;
        char *sep=line;
        while(*sep && *sep!='=')sep++;
        if(*sep){
            *sep++=0;
            int value;
            if(str_equal(line,"video_root")){
                str_copy(video_root,sizeof(video_root),DEFAULT_ROOT);
                if(valid_video_root(sep))str_copy(video_root,sizeof(video_root),sep);
            }else if(str_equal(line,"video_scaler")){
                if(str_equal(sep,"bicubic"))opt_video_scaler=0;
                else if(str_equal(sep,"bilinear"))opt_video_scaler=1;
                else if(str_equal(sep,"fast_bilinear"))opt_video_scaler=2;
            } else if(str_equal(line,"performance_mode")){
                if(str_equal(sep,"quality"))opt_performance_mode=0;
                else if(str_equal(sep,"balanced"))opt_performance_mode=1;
                else if(str_equal(sep,"speed"))opt_performance_mode=2;
            } else if(str_equal(line,"screen_overlay")){
                usize len=str_len(sep);int valid=len<sizeof(opt_screen_overlay) &&
                    (len==0 || (sep[0]!='.' && is_png_file(sep)));
                for(usize i=0;i<len && valid;i++)if(sep[i]=='/' || sep[i]=='\\')valid=0;
                if(valid)copy_overlay_name(opt_screen_overlay,sep);
            } else if(str_equal(line,"preferred_audio_language")){
                opt_audio_language=mc_language_index(sep);
            } else if(str_equal(line,"preferred_subtitle_language")){
                opt_subtitle_language=mc_language_index(sep);
            } else if(parse_setting_number(sep,&value)){
                if(str_equal(line,"remember_resume") && (value==0 || value==1))remember_resume=value;
                else if(str_equal(line,"browser_sort") && value>=0 && value<=3)browser_sort=value;
                else if(str_equal(line,"browser_previews") && (value==0 || value==1))previews_enabled=value;
                else if(str_equal(line,"shoulder_l1_r1") && (value==0 || value==1))shoulder_l1_r1=value;
                else if(str_equal(line,"shoulder_l2_r2") && (value==0 || value==1))shoulder_l2_r2=value;
                else if(str_equal(line,"auto_next") && (value==0 || value==1))legacy_auto_next=value;
                else if(str_equal(line,"playback_mode") && value>=0 && value<=5)opt_playback_mode=value;
                else if(str_equal(line,"audio_delay_ms") && value>=-2000 && value<=2000)opt_audio_delay=value;
                else if(str_equal(line,"subtitle_delay_ms") && value>=-15000 && value<=15000)opt_sub_delay=value;
                else if(str_equal(line,"subtitle_size") && value>=0 && value<=2)opt_sub_size=value;
                else if(str_equal(line,"subtitle_position") && value>=0 && value<=2)opt_sub_position=value;
                else if(str_equal(line,"auto_preview_seconds") && value>=-1 && value<=3600)opt_auto_preview=value;
                else if(str_equal(line,"pause_dim_seconds") &&
                    (value==0 || value==15 || value==30 || value==60 || value==90 || value==120))
                    opt_pause_dim_seconds=value;
                else if(str_equal(line,"cpu_boost")){
                    for(int i=0;i<4;i++)if(value==cpu_boost_values[i])opt_cpu_boost=i;
                }
                else if(str_equal(line,"night_mode") && (value==0 || value==1))opt_night_mode=value;
                else if(str_equal(line,"low_battery_notice") &&
                    (value==0 || value==5 || value==10 || value==15))opt_low_battery_notice=value;
                else if(str_equal(line,"sleep_timer_minutes") &&
                    (value==0 || value==15 || value==30 || value==60 ||
                     value==90 || value==-1))opt_sleep_timer_minutes=value;
                else if(str_equal(line,"x_button_action") && value>=0 && value<(int)MC_X_ACTION_COUNT)opt_x_action=value;
                else if(str_equal(line,"osd_duration_seconds") &&
                    (value==1 || value==2 || value==3 || value==5 || value==8 || value==10))
                    opt_osd_seconds=value;
                else if(str_equal(line,"subtitles_enabled") && (value==0 || value==1))
                    opt_subtitles_enabled=value;
                else if(str_equal(line,"default_aspect_ratio") && value>=0 && value<=3)opt_default_aspect=value;
                else if(str_equal(line,"b_second_press_exit") && (value==0 || value==1))
                    opt_b_second_exit=value;
                else if(str_equal(line,"start_aspect_shortcut") && (value==0 || value==1))
                    opt_start_aspect_shortcut=value;
                else if(str_equal(line,"a_pause_shortcut") && (value==0 || value==1))
                    opt_a_pause_shortcut=value;
                else if(str_equal(line,"startup_osd_immediate") && (value==0 || value==1))
                    opt_startup_osd_immediate=value;
            }
        }
        if(!saved)break;
        line=end+1;
    }
    if(opt_playback_mode<0)opt_playback_mode=legacy_auto_next;
}
/* Atomic single-key update, retaining unknown keys and manual font paths. */
static int save_browser_setting(const char *key,const char *value){
    char data[8192],output[8384];unsigned used=0,out=0;
    int fd=open_ro(SETTINGS_FILE);
    if(fd>=0){
        while(used+1<sizeof(data)){
            long n=call3(SYS_read,fd,(long)data+used,sizeof(data)-1-used);
            if(n<=0)break;
            used+=(unsigned)n;
        }
        if(used+1==sizeof(data)){
            char dummy;
            if(call3(SYS_read,fd,(long)&dummy,1)>0){call1(SYS_close,fd);return -1;}
        }
        call1(SYS_close,fd);
    }
    data[used]=0;
    usize key_len=str_len(key);
    const char *cursor=data;
    while(*cursor){
        const char *end=cursor;
        while(*end && *end!='\n')end++;
        usize length=(usize)(end-cursor);
        int matches=length>key_len && cursor[key_len]=='=';
        for(usize i=0;i<key_len && matches;i++)if(cursor[i]!=key[i])matches=0;
        if(!matches){
            if(out+length+2>=sizeof(output))return -1;
            for(usize i=0;i<length;i++)output[out++]=cursor[i];
            output[out++]='\n';
        }
        cursor=*end?end+1:end;
    }
    usize value_len=str_len(value);
    if(out+key_len+value_len+3>=sizeof(output) ||
       out+key_len+value_len+3>sizeof(data))return -1;
    for(usize i=0;i<key_len;i++)output[out++]=key[i];
    output[out++]='=';
    for(usize i=0;i<value_len;i++)output[out++]=value[i];
    output[out++]='\n';
    int tmp=(int)call4(SYS_openat,AT_FDCWD,(long)SETTINGS_TEMP,
                      O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0644);
    if(tmp<0)return -1;
    unsigned cursor_out=0;
    while(cursor_out<out){
        long written=call3(SYS_write,tmp,(long)(output+cursor_out),out-cursor_out);
        if(written<=0){call1(SYS_close,tmp);
            call3(SYS_unlinkat,AT_FDCWD,(long)SETTINGS_TEMP,0);return -1;}
        cursor_out+=(unsigned)written;
    }
    call1(SYS_close,tmp);
    if(call4(SYS_renameat,AT_FDCWD,(long)SETTINGS_TEMP,AT_FDCWD,(long)SETTINGS_FILE)<0){
        call3(SYS_unlinkat,AT_FDCWD,(long)SETTINGS_TEMP,0);return -1;
    }
    return 0;
}
static void uint_to_text(unsigned value,char *out);
static void int_to_text(int value,char *out){
    if(value<0){*out++='-';uint_to_text((unsigned)(-value),out);}
    else uint_to_text((unsigned)value,out);
}
static void save_int_setting(const char *key,int value){
    char text[16];int_to_text(value,text);
    if(save_browser_setting(key,text)<0)diag_puts("MiniCinema: settings not saved\n");
}
static void toggle_browser_previews(void){
    previews_enabled=!previews_enabled;
    save_int_setting("browser_previews",previews_enabled);
}

/* Browser owns sorting; the playlist follows the displayed video order. */
static int save_playlist(void){
    int fd=(int)call4(SYS_openat,AT_FDCWD,(long)PLAYLIST_TEMP,
                     O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0644);
    if(fd<0)return -1;
    for(unsigned i=0;i<nitems;i++){
        if(items[i].is_dir)continue;
        char full[PATH_CAP+2];
        if(append_path(full,sizeof(full),cwd,items[i].name)<0)continue;
        usize n=str_len(full);
        full[n++]='\n';
        if(call3(SYS_write,fd,(long)full,n)!=(long)n){
            call1(SYS_close,fd);goto failed;
        }
    }
    if(call1(SYS_close,fd)<0)goto failed;
    if(call4(SYS_renameat,AT_FDCWD,(long)PLAYLIST_TEMP,AT_FDCWD,(long)PLAYLIST_FILE)<0)
        goto failed;
    return 0;
failed:
    call3(SYS_unlinkat,AT_FDCWD,(long)PLAYLIST_TEMP,0);
    return -1;
}
/* Sorting elsewhere must not replace the last playback directory's list. */
static int last_played_in_directory(void){
    char last[PATH_CAP];
    if(read_file(LAST_FILE,last,sizeof(last))<0)return 0;
    usize n=str_len(cwd),i=0;
    while(i<n && last[i]==cwd[i])++i;
    if(i!=n || last[i++]!='/' || !last[i])return 0;
    for(usize j=i;last[j];j++)if(last[j]=='/')return 0;
    return has_video_ext(last+i);
}
static int up_directory(void){
    usize n=str_len(cwd);
    if(str_equal(cwd,video_root))return 0;
    while(n>0 && cwd[n-1]!='/')--n;
    if(n>str_len(video_root)){cwd[n-1]=0;}else str_copy(cwd,sizeof(cwd),video_root);
    return scan_dir();
}
static void select_visible(unsigned i){
    if(i>=nitems)return;
    cursor=i;
    if(cursor<scrollpos)scrollpos=cursor;
    if(cursor>=scrollpos+ROWS_PER_PAGE)scrollpos=cursor-(ROWS_PER_PAGE-1);
}

/* Alphabetic groups for folders/name modes; UTC calendar days in date modes.
 * Unknown dates form a final group, independent of the sort direction. */
static int same_nav_group(const struct item *a,const struct item *b){
    if(a->is_dir!=b->is_dir)return 0;
    if(!a->is_dir && browser_sort>=2){
        if(a->date_valid!=b->date_valid)return 0;
        return !a->date_valid || a->mtime/86400u==b->mtime/86400u;
    }
    return fold((u8)a->name[0])==fold((u8)b->name[0]);
}
static unsigned nav_letter(int forward){
    int i=(int)cursor,step=forward?1:-1;
    if(!nitems)return cursor;
    for(i+=step;i>=0 && i<(int)nitems;i+=step){
        if(!same_nav_group(&items[i],&items[cursor])){
            if(!forward)while(i>0 && same_nav_group(&items[i-1],&items[i]))--i;
            return (unsigned)i;
        }
    }
    return cursor;
}
static int change_sort(int mode){
    if(mode==browser_sort)return 0;
    char selected[NAME_MAXLEN+1]="";
    if(nitems)str_copy(selected,sizeof(selected),items[cursor].name);
    browser_sort=mode;
    if(scan_dir()<0)return -1;
    for(unsigned i=0;i<nitems;i++)if(str_equal(items[i].name,selected)){
        select_visible(i);break;
    }
    load_resume_marks();
    save_int_setting("browser_sort",browser_sort);
    if(last_played_in_directory() && save_playlist()<0)
        diag_puts("MiniCinema: cannot write playlist\n");
    return 0;
}
static void save_viewport(void);
static void save_browser_position(void);
static int start_root_picker(void){
    picker_old_cursor=cursor;picker_old_scroll=scrollpos;
    picker_error=0;picker_open=1;
    str_copy(picker_dir,sizeof(picker_dir),SD_ROOT);
    if(scan_dir()==0)return 0;
    picker_open=0;
    if(scan_dir()<0)return -1;
    select_visible(picker_old_cursor);
    if(picker_old_scroll<=cursor && cursor<picker_old_scroll+ROWS_PER_PAGE)
        scrollpos=picker_old_scroll;
    load_resume_marks();
    return 0;
}
static int close_root_picker(int changed){
    picker_open=0;picker_error=0;
    if(scan_dir()<0)return -1;
    if(changed){
        /* Do not change LAST_FILE or PLAYLIST_FILE. The next actual video
         * selection will generate its own playlist as usual. */
        save_browser_position();
        for(unsigned i=0;i<FOLDER_CACHE_SIZE;i++)folder_cache[i].valid=0;
        settings_open=0;settings_page=-1;settings_selection=0;
    }else{
        select_visible(picker_old_cursor);
        if(picker_old_scroll<=cursor && cursor<picker_old_scroll+ROWS_PER_PAGE)
            scrollpos=picker_old_scroll;
    }
    load_resume_marks();
    return 0;
}
static int choose_video_root(const char *path){
    if(!valid_video_root(path)){
        picker_error="Directory unavailable or path too long";return 0;
    }
    if(save_browser_setting("video_root",path)<0){
        picker_error="Could not save video directory";return 0;
    }
    str_copy(video_root,sizeof(video_root),path);
    str_copy(cwd,sizeof(cwd),video_root);
    return close_root_picker(1);
}
static int picker_navigate(int action){
    picker_error=0;
    if(action==15)return close_root_picker(0);
    if(action==14)return choose_video_root(picker_dir);
    if(action==13)return choose_video_root(DEFAULT_ROOT);
    if(action==1 && nitems)select_visible(cursor?cursor-1:nitems-1);
    else if(action==2 && nitems)select_visible(cursor+1<nitems?cursor+1:0);
    else if(action==6)select_visible(cursor>ROWS_PER_PAGE?cursor-ROWS_PER_PAGE:0);
    else if(action==7 && nitems)select_visible(cursor+ROWS_PER_PAGE<nitems?cursor+ROWS_PER_PAGE:nitems-1);
    else if(action==8 || action==9)select_visible(nav_letter(action==9));
    else if(action==10)select_visible(0);
    else if(action==11 && nitems)select_visible(nitems-1);
    else if(action==4 || action==17 || ((action==3 || action==18) && nitems)){
        char previous[PATH_CAP],next[PATH_CAP];
        unsigned oldcursor=cursor,oldscroll=scrollpos;
        str_copy(previous,sizeof(previous),picker_dir);
        if(action==4 || action==17){
            if(str_equal(picker_dir,SD_ROOT))return close_root_picker(0);
            str_copy(next,sizeof(next),picker_dir);
            usize n=str_len(next);
            while(n && next[n-1]!='/')--n;
            next[n-1]=0;
        }else if(append_path(next,sizeof(next),picker_dir,items[cursor].name)<0){
            picker_error="Directory path too long";return 0;
        }
        if(!valid_video_root(next)){picker_error="Directory unavailable or path too long";return 0;}
        str_copy(picker_dir,sizeof(picker_dir),next);
        if(scan_dir()<0){
            str_copy(picker_dir,sizeof(picker_dir),previous);
            if(scan_dir()<0)return close_root_picker(0);
            select_visible(oldcursor);scrollpos=oldscroll;
            picker_error="Could not open directory";return 0;
        }
        if(action==4 || action==17){
            const char *name=previous;
            for(const char *q=previous;*q;q++)if(*q=='/')name=q+1;
            for(unsigned i=0;i<nitems;i++)if(str_equal(items[i].name,name)){
                select_visible(i);break;
            }
        }
    }
    return 0;
}
/* 32-bit framebuffer only: both original Mini and Mini Plus report it. */
/* Help retains only its required 640x480 source pixels for subsequent redraws. */
#define HELP_PNG_MAX_FILE (2u*1024u*1024u)
static u8 help_pixels[640*480*4];
static unsigned read_png_file(const char *path,unsigned limit){
    int fd=open_ro(path);unsigned got=0;long n=0;
    if(fd<0)return 0;
    while(got<limit){
        n=call3(SYS_read,fd,(long)(mc_png_file+got),limit-got);
        if(n<=0)break;
        got+=(unsigned)n;
    }
    if(got==limit){u8 extra;n=call3(SYS_read,fd,(long)&extra,1);if(n!=0)got=0;}
    call1(SYS_close,fd);
    return n<0?0:got;
}
static int help_row(void *ctx,unsigned y,const u8 *row){
    (void)ctx;
    if(mc_png.width!=640 || mc_png.height!=480 ||
       (mc_png.ctype!=2 && mc_png.ctype!=6))return -1;
    u8 *dst=help_pixels+y*mc_png.stride;
    for(unsigned x=0;x<mc_png.stride;x++)dst[x]=row[x];
    return 0;
}
static void load_controls_help(void){
    unsigned got=read_png_file(menu_ab_swapped?HELP_SWAPPED_PNG:HELP_PNG,HELP_PNG_MAX_FILE);
    help_ready=got && mc_png_decode(mc_png_file,got,640,480,help_row,0)==0;
}
static struct fb_var_screeninfo vinfo;
static struct fb_fix_screeninfo finfo;
static volatile u32 *fb;
static u32 canvas[640*480];
static int fbfd=-1,W,H,pitch,origin_x,origin_y;
static u32 color(int r,int g,int b){
    u32 px=0;
    if(vinfo.red.length) px|=((u32)r>>(8-vinfo.red.length))<<vinfo.red.offset;
    if(vinfo.green.length) px|=((u32)g>>(8-vinfo.green.length))<<vinfo.green.offset;
    if(vinfo.blue.length) px|=((u32)b>>(8-vinfo.blue.length))<<vinfo.blue.offset;
    if(vinfo.transp.length)px|=((1u<<vinfo.transp.length)-1)<<vinfo.transp.offset;
    return px;
}
static u32 blend(u32 bg, u32 fg, unsigned alpha){
    u32 out=0, mask;
    unsigned br,gr, n;
    if(alpha==0)return bg;
    if(alpha>=255)return fg;
#define BLEND_CHANNEL(CH) do { \
 n=vinfo.CH.length; if(n){ mask=(1u<<n)-1u; \
 br=(bg>>vinfo.CH.offset)&mask;gr=(fg>>vinfo.CH.offset)&mask; \
 out|=(((br*(255-alpha)+gr*alpha+127)/255)&mask)<<vinfo.CH.offset; } \
 } while(0)
    BLEND_CHANNEL(red);
    BLEND_CHANNEL(green);
    BLEND_CHANNEL(blue);
    BLEND_CHANNEL(transp);
#undef BLEND_CHANNEL
    return out;
}
static void rect(int x,int y,int w,int h,u32 c){
    int x0=x<0?0:x, y0=y<0?0:y;
    int x1=x+w>640?640:x+w, y1=y+h>480?480:y+h;
    if(x0>=x1 || y0>=y1)return;
    for(int yy=y0;yy<y1;yy++){
        u32 *dst=canvas+yy*640+x0;
        for(int xx=x0;xx<x1;xx++) *dst++=c;
    }
}
/* Drawing takes place only in RAM. Partial, 180-degree rotated copying to
 * fb0 happens after a completed frame, eliminating the old clear/flicker on
 * every D-pad press without changing framebuffer page state. */
static void flush_rect(int x,int y,int w,int h){
    int x0=x<0?0:x, y0=y<0?0:y;
    int x1=x+w>640?640:x+w, y1=y+h>480?480:y+h;
    if(x0>=x1||y0>=y1)return;
    for(int yy=y0;yy<y1;yy++){
        int physical_y=H-1-(yy+origin_y);
        volatile u32 *dst=fb+(vinfo.yoffset+physical_y)*pitch+vinfo.xoffset+W-1-(x0+origin_x);
        const u32 *src=canvas+yy*640+x0;
        for(int xx=x0;xx<x1;xx++) *dst--=*src++;
    }
}
static void flush_full(void){flush_rect(0,0,640,480);}
static void draw_glyph(int x,int y,const u8 *a,int w,int h,u32 c){
    for(int gy=0;gy<h;gy++){
        int py=y+gy;
        if(py<0||py>=480)continue;
        for(int gx=0;gx<w;gx++){
            int px=x+gx;
            if(px<0||px>=640)continue;
            unsigned alpha=a[gy*w+gx];
            if(alpha)canvas[py*640+px]=blend(canvas[py*640+px],c,alpha);
        }
    }
}
/* Decode one well-formed UTF-8 character; unsupported Unicode becomes
 * one '?' glyph instead of one question mark for every UTF-8 byte. */
static unsigned utf8_codepoint(const char **text){
    const u8 *p=(const u8 *)*text;
    unsigned v,n;
    if(p[0]<0x80){(*text)++;return p[0];}
    if(p[0]>=0xc2 && p[0]<=0xdf){v=p[0]&31;n=2;}
    else if(p[0]>=0xe0 && p[0]<=0xef){v=p[0]&15;n=3;}
    else if(p[0]>=0xf0 && p[0]<=0xf4){v=p[0]&7;n=4;}
    else{(*text)++;return '?';}
    for(unsigned i=1;i<n;i++){
        if(!p[i] || (p[i]&0xc0)!=0x80){(*text)++;return '?';}
        v=(v<<6)|(p[i]&63);
    }
    *text+=n;
    if((n==2 && v<0x80)||(n==3 && v<0x800)||(n==4 && v<0x10000)||
       v>0x10ffff || (v>=0xd800 && v<=0xdfff))return '?';
    return v;
}
static unsigned char_width(unsigned ch,int face){
    if(ch>=0xc0 && ch<=0xff)
        return face==1?ui_latin_small_advance[ch-0xc0]:
               ui_latin_body_advance[ch-0xc0];
    if(ch<32||ch>126)ch='?';
    if(face==2)return ui_title_advance[ch-32];
    return face==1?ui_small_advance[ch-32]:ui_body_advance[ch-32];
}
static void text_face(int x,int y,const char *text,int maxwidth,u32 c,int face){
    int x0=x,w,h;
    if(face==2){w=UI_TITLE_W;h=UI_TITLE_H;}
    else if(face==1){w=UI_SMALL_W;h=UI_SMALL_H;}
    else{w=UI_BODY_W;h=UI_BODY_H;}
    while(*text){
        unsigned ch=utf8_codepoint(&text);
        unsigned advance=char_width(ch,face);
        const u8 *glyph;
        if(x+(int)advance>x0+maxwidth)break;
        if(ch>=0xc0 && ch<=0xff && face!=2)
            glyph=face==1?ui_latin_small_glyph[ch-0xc0]:
                           ui_latin_body_glyph[ch-0xc0];
        else{
            if(ch<32||ch>126)ch='?';
            if(face==2)glyph=ui_title_glyph[ch-32];
            else if(face==1)glyph=ui_small_glyph[ch-32];
            else glyph=ui_body_glyph[ch-32];
        }
        draw_glyph(x,y,glyph,w,h,c);
        x+=(int)advance;
    }
}
static void label(int x,int y,const char *s,int width,u32 c){
    text_face(x,y,s,width,c,0);
}
static void small(int x,int y,const char *s,int width,u32 c){
    text_face(x,y,s,width,c,1);
}
/* Keep the same actual pixel gap between each footer key and its action. */
static int small_text_width(const char *s){
    int width=0;
    while(*s)width+=char_width(utf8_codepoint(&s),1);
    return width;
}
static void draw_footer_hints(u32 keycolor,u32 textcolor){
    const char *keys[]={menu_ab_swapped?"B":"A",menu_ab_swapped?"A":"B","X","SELECT","MENU"};
    const char *actions[]={"OPEN","BACK","ACTIONS","OPTIONS","EXIT"};
    int widths[5],total=0;
    int x=12;
    const int key_gap=4;
    /* Reserve the right side for a potentially wide video count. */
    const int hint_right=500;
    for(unsigned i=0;i<5;i++){
        widths[i]=small_text_width(keys[i])+key_gap+small_text_width(actions[i]);
        total+=widths[i];
    }
    /* The full hint is preferred, but keep a compact fallback if necessary. */
    if(total+4*5>hint_right-x){
        keys[3]="SEL";
        total=0;
        for(unsigned i=0;i<5;i++){
            widths[i]=small_text_width(keys[i])+key_gap+small_text_width(actions[i]);
            total+=widths[i];
        }
    }
    int gap=(hint_right-x-total)/4;
    if(gap<4)gap=4;
    for(unsigned i=0;i<5;i++){
        small(x,444,keys[i],small_text_width(keys[i])+1,keycolor);
        small(x+small_text_width(keys[i])+key_gap,444,actions[i],
              small_text_width(actions[i])+1,textcolor);
        x+=widths[i]+gap;
    }
}
static void draw_icon(int x,int y){
    for(int iy=0;iy<UI_ICON_H;iy++){
        int py=y+iy;
        if(py<0||py>=480)continue;
        for(int ix=0;ix<UI_ICON_W;ix++){
            int px=x+ix;
            if(px<0||px>=640)continue;
            const u8 *rgba=ui_icon_rgba+(iy*UI_ICON_W+ix)*4;
            if(!rgba[3])continue;
            u32 c=color(rgba[0],rgba[1],rgba[2]);
            u32 *pixel=&canvas[py*640+px];
            *pixel=blend(*pixel,c,rgba[3]);
        }
    }
}
/* Keep only display-sized, preblended pixels; the PNG decoder scratch buffers
 * are shared with Controls Help and may be overwritten at any time. */
#define PREVIEW_CACHE_COUNT 50
#define PREVIEW_WIDTH 186
#define PREVIEW_HEIGHT 237
#define PREVIEW_PANEL_W (PREVIEW_WIDTH+22)
#define PREVIEW_PANEL_H (PREVIEW_HEIGHT+67)
struct preview_entry {
    char path[PATH_CAP];
    unsigned width,height; /* Zero dimensions cache missing/unsupported previews. */
    u32 pixels[PREVIEW_WIDTH*PREVIEW_HEIGHT];
};
static struct preview_entry preview_cache[PREVIEW_CACHE_COUNT];
/* Only move slot numbers, never the large pixel buffers. MRU first. */
static unsigned preview_order[PREVIEW_CACHE_COUNT],preview_count;
static int preview_defer,preview_pending;
static struct preview_entry *preview_lookup(const char *path,int *hit){
    unsigned pos=0,slot;
    for(;pos<preview_count;pos++){
        slot=preview_order[pos];
        if(str_equal(preview_cache[slot].path,path))break;
    }
    *hit=pos<preview_count;
    if(!*hit && preview_defer){preview_pending=1;return 0;}
    if(*hit)slot=preview_order[pos];
    else{
        if(preview_count<PREVIEW_CACHE_COUNT){slot=preview_count++;}
        else{pos=PREVIEW_CACHE_COUNT-1;slot=preview_order[pos];}
        str_copy(preview_cache[slot].path,PATH_CAP,path);
        preview_cache[slot].width=preview_cache[slot].height=0;
    }
    while(pos){preview_order[pos]=preview_order[pos-1];--pos;}
    preview_order[0]=slot;
    return &preview_cache[slot];
}
struct preview_decode {
    struct preview_entry *entry;
    u32 panel;
    unsigned width,height,next_y;
    unsigned xs[PREVIEW_WIDTH],ys[PREVIEW_HEIGHT];
};
static int preview_row(void *opaque,unsigned y,const u8 *row){
    struct preview_decode *d=opaque;
    if(!y){
        unsigned iw=mc_png.width,ih=mc_png.height;
        d->width=PREVIEW_WIDTH;d->height=ih*PREVIEW_WIDTH/iw;
        if(d->height>PREVIEW_HEIGHT){d->height=PREVIEW_HEIGHT;d->width=iw*PREVIEW_HEIGHT/ih;}
        if(!d->width || !d->height)return -1;
        for(unsigned x=0;x<d->width;x++)d->xs[x]=x*iw/d->width;
        for(unsigned j=0;j<d->height;j++)d->ys[j]=j*ih/d->height;
    }
    if(d->next_y<d->height && d->ys[d->next_y]==y){
        u32 *dst=d->entry->pixels+d->next_y*d->width;
        for(unsigned x=0;x<d->width;x++){
            u8 rgba[4];mc_png_pixel(row,d->xs[x],rgba);
            dst[x]=rgba[3]?blend(d->panel,color(rgba[0],rgba[1],rgba[2]),rgba[3]):d->panel;
        }
        /* Small source images may map to multiple identical output rows. */
        while(++d->next_y<d->height && d->ys[d->next_y]==y){
            u32 *repeat=d->entry->pixels+d->next_y*d->width;
            for(unsigned x=0;x<d->width;x++)repeat[x]=dst[x];
        }
    }
    return 0;
}
static struct preview_entry *preview_load(u32 panel){
    int hit;
    char base[NAME_MAXLEN+1],dir[PATH_CAP],path[PATH_CAP];
    const char *name;
    usize cut,len;
    if(cursor>=nitems || items[cursor].is_dir)return 0;
    name=items[cursor].name;
    cut=str_len(name);
    while(cut && name[cut-1]!='.')--cut;
    if(!cut)return 0;
    cut--;
    if(cut+5>sizeof(base))return 0;
    for(usize i=0;i<cut;i++)base[i]=name[i];
    base[cut]=0;
    if(append_path(dir,sizeof(dir),cwd,"Imgs")<0 ||
       append_path(path,sizeof(path),dir,base)<0)return 0;
    len=str_len(path);
    if(len+5>sizeof(path))return 0;
    path[len++]='.';path[len++]='p';path[len++]='n';path[len++]='g';path[len]=0;
    struct preview_entry *entry=preview_lookup(path,&hit);
    if(!entry || hit)return entry;
    unsigned got=read_png_file(path,MC_PNG_MAX_FILE);
    if(!got)return entry;
    struct preview_decode d;
    d.entry=entry;d.panel=panel;d.width=d.height=d.next_y=0;
    /* Publish the cache dimensions only after the entire PNG succeeds. */
    if(mc_png_decode(mc_png_file,got,MC_PNG_MAX_DIM,MC_PNG_MAX_DIM,preview_row,&d)==0 &&
       d.next_y==d.height){entry->width=d.width;entry->height=d.height;}
    return entry;
}
static void preview_draw(int px,int py){
    const int pw=PREVIEW_PANEL_W,ph=PREVIEW_PANEL_H;
    u32 panel=color(26,33,45),muted=color(125,140,160);
    rect(px,py,pw,ph,panel);
    small(px+(pw-small_text_width("PREVIEW"))/2,py+6,"PREVIEW",pw-26,muted);
    rect(px+13,py+36,pw-26,1,color(57,68,84));
    preview_pending=0;
    const struct preview_entry *entry=previews_enabled?preview_load(panel):0;
    if(entry && entry->width && entry->height){
        int x0=px+11+(PREVIEW_WIDTH-(int)entry->width)/2;
        int y0=py+48+(PREVIEW_HEIGHT-(int)entry->height)/2;
        for(unsigned y=0;y<entry->height;y++){
            const u32 *src=entry->pixels+y*entry->width;
            u32 *dst=canvas+(y0+y)*640+x0;
            for(unsigned x=0;x<entry->width;x++)dst[x]=src[x];
        }
    }else{
        const char *message=!previews_enabled ? "Previews off" :
                            (nitems && !items[cursor].is_dir)?
                            (preview_pending?"Loading preview...":"No preview"):"Select a video";
        int label_w=small_text_width(message);
        /* Both empty-state labels share the exact same centered baseline. */
        small(px+(pw-label_w)/2,py+162,message,pw,muted);
    }
    rect(px,py+ph,pw,1,color(52,62,78));
}
/* Matches the player's compact top-right battery pill. */
static void draw_battery(void){
    if(!battery_visible)return;
    u32 panel=color(15,19,27),muted=color(138,152,170);
    u32 white=color(244,246,250);
    u32 fill=battery_value>=0 && battery_value<=15 ? color(251,86,89) :
             color(123,206,166);
    char digits[14];
    rect(527,23,27,16,muted);
    rect(529,25,23,12,panel);
    rect(554,28,3,6,muted);
    if(battery_value==BATTERY_CHARGING){
        rect(530,26,21,10,fill);
        str_copy(digits,sizeof(digits),"CHG");
    }else if(battery_value>=0){
        int inside=battery_value*21/100;
        if(battery_value>0 && inside==0)inside=1;
        rect(530,26,inside,10,fill);
        unsigned value=(unsigned)battery_value;
        char reverse[4];unsigned n=0,i=0;
        do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);
        while(n)digits[i++]=reverse[--n];
        digits[i++]='%';digits[i]=0;
    }else{
        str_copy(digits,sizeof(digits),"--%");
    }
    /* Center visible glyph pixels on the battery icon, not the 24px font box. */
    int ink_top=UI_SMALL_H,ink_bottom=-1;
    for(const char *p=digits;*p;p++){
        unsigned code=(unsigned char)*p;
        if(code<32 || code>126)continue;
        const u8 *glyph=ui_small_glyph[code-32];
        for(int y=0;y<UI_SMALL_H;y++){
            for(int x=0;x<UI_SMALL_W;x++)if(glyph[y*UI_SMALL_W+x]>=32){
                if(y<ink_top)ink_top=y;
                if(y>ink_bottom)ink_bottom=y;
            }
        }
    }
    int ink_mid=ink_bottom>=ink_top ? (ink_top+ink_bottom)/2 : UI_SMALL_H/2;
    small(568,31-ink_mid,digits,55,white);
}
/* Browser settings use the same DejaVu bitmap font and dark selected rows
 * as the player's SELECT menu. Pages keep the text readable on 640x480. */
static int menu_row_count(void){
    return settings_page<0?7:settings_page==0?9:
           settings_page==1?6:settings_page==2?3:
           settings_page==3?5:settings_page==4?3:settings_page==5?3:0;
}
static const char *menu_row_name(int page,int row){
    static const char *sections[]={"Playback","Controls","Audio",
        "Subtitles","Browser & previews","Power & Battery","Controls help"};
    static const char *play[]={"Remember resume","Playback mode",
        "Video scaler","Performance mode","CPU boost","Default aspect ratio","Startup OSD",
        "OSD duration", "Screen overlay"};
    static const char *controls[]={"L1/R1 prev/next chapter", "L2/R2 prev/next video",
        "START aspect shortcut","A pause/resume shortcut","B twice exits video","X button"};
    static const char *audio[]={"Audio delay","Preferred language","Dialogue boost"};
    static const char *subs[]={"Subtitles On/Off","Subtitle delay","Subtitle size",
        "Subtitle position","Preferred language"};
    static const char *browse[]={"Show previews","Auto capture preview","Video directory"};
    static const char *power[]={"Pause auto dim","Low battery notice","Sleep timer"};
    if(page<0)return sections[row];
    if(page==0)return play[row];
    if(page==1){
        if(menu_ab_swapped && row==3)return "B pause/resume shortcut";
        if(menu_ab_swapped && row==4)return "A twice exits video";
        return controls[row];
    }
    if(page==2)return audio[row];
    if(page==3)return subs[row];
    if(page==4)return browse[row];
    if(page==5)return power[row];
    return "";
}
static const char *menu_row_value(int page,int row,char *buff){
    int n=0;
    if(page<0)return ">";
    if(page==0){
        if(row==0)return remember_resume?"On":"Off";
        if(row==1)return playback_modes[opt_playback_mode];
        if(row==2)return opt_video_scaler==0?"Bicubic (best)":
                         opt_video_scaler==1?"Bilinear (balanced)":"Fast bilinear (fastest)";
        if(row==3)return opt_performance_mode==0?"Quality (normal decode)":
                         opt_performance_mode==1?"Balanced (faster HD)":"Speed (may skip frames)";
        if(row==4)return cpu_boost_names[opt_cpu_boost];
        if(row==5)return opt_default_aspect==0?"Fit":opt_default_aspect==1?"Fill":
                         opt_default_aspect==2?"Stretch":"Original";
        if(row==6)return opt_startup_osd_immediate?"On":"Off";
        if(row==7){int_to_text(opt_osd_seconds,buff);
            usize k=str_len(buff);buff[k++]='s';buff[k]=0;return buff;}
        if(row==8)return opt_screen_overlay[0]?opt_screen_overlay:"Off";
    }else if(page==1){
        if(row==0)return shoulder_l1_r1?"On":"Off";
        if(row==1)return shoulder_l2_r2?"On":"Off";
        if(row==2)return opt_start_aspect_shortcut?"On":"Off";
        if(row==3)return opt_a_pause_shortcut?"On":"Off";
        if(row==4)return opt_b_second_exit?"On":"Off";
        if(row==5)return x_action_names[opt_x_action];
    }else if(page==2){
        if(row==0)n=opt_audio_delay;
        if(row==1)return mc_languages[opt_audio_language];
        if(row==2)return opt_night_mode?"On":"Off";
    }else if(page==3){
        if(row==0)return opt_subtitles_enabled?"On":"Off";
        if(row==1)n=opt_sub_delay;
        if(row==2)return opt_sub_size==0?"Small":opt_sub_size==1?"Normal":"Large";
        if(row==3)return opt_sub_position==0?"Low":opt_sub_position==1?"Raised":"High";
        if(row==4)return mc_languages[opt_subtitle_language];
    }else if(page==4){
        if(row==0)return previews_enabled?"On":"Off";
        if(row==2)return ">";
        if(row==1 && opt_auto_preview<0)return "Off";
        if(row==1){int_to_text(opt_auto_preview,buff);
            usize k=str_len(buff);if(k+1<24){buff[k++]='s';buff[k]=0;}return buff;}
    }else if(page==5){
        if(row==0){if(!opt_pause_dim_seconds)return "Off";
            int_to_text(opt_pause_dim_seconds,buff);
            usize k=str_len(buff);buff[k++]='s';buff[k]=0;return buff;}
        if(row==1){if(!opt_low_battery_notice)return "Off";
            int_to_text(opt_low_battery_notice,buff);
            usize k=str_len(buff);buff[k++]='%';buff[k]=0;return buff;}
        if(row==2){if(opt_sleep_timer_minutes<0)return "End of video";
            if(!opt_sleep_timer_minutes)return "Off";
            int_to_text(opt_sleep_timer_minutes,buff);
            usize k=str_len(buff);buff[k++]=' ';buff[k++]='m';buff[k++]='i';
            buff[k++]='n';buff[k]=0;return buff;}
    }
/* Display a signed decimal number of seconds without libc formatting. */
    unsigned abs=(unsigned)(n<0?-n:n);
    buff[0]=n<0?'-':'+';
    char secs[12];uint_to_text(abs/1000,secs);
    usize index=1;
    for(usize i=0;secs[i];i++)buff[index++]=secs[i];
    buff[index++]='.';
    buff[index++]=(char)('0'+(abs%1000)/100);
    buff[index++]='s';buff[index]=0;
    return buff;
}
/* Footer-style green button tokens within small popup instructions. */
static void draw_popup_hints(const char *text, int left, int width, int y){
    const char *p=text;
    int full=small_text_width(text);
    int x=left+(width-full)/2;
    u32 green=color(123,206,166), muted=color(172,186,207);
    while(*p){
        char word[64];int n=0,spaces=0;
        while(*p==' '){spaces++;p++;}
        x+=spaces*small_text_width(" ");
        if(!*p)break;
        while(*p && *p!=' ' && n<63)word[n++]=*p++;
        word[n]=0;
        int w=small_text_width(word);
        int is_key=(spaces>=3 || x==left+(width-full)/2);
        if(str_equal(word,"A") || str_equal(word,"B") ||
           str_equal(word,"RIGHT") || str_equal(word,"UP/DOWN") ||
           str_equal(word,"LEFT/RIGHT"))is_key=1;
        small(x,y,word,w+1,is_key?green:muted);
        x+=w;
    }
}
/* Fit file names to actual free row width instead of a 17-character limit. */
static const char *overlay_row_text(const char *name, int max_px, char out[64]){
    usize len=str_len(name);
    if(small_text_width(name)<=max_px)return name;
    if(max_px<=small_text_width("..."))return "...";
    usize n=0;
    while(n<len && n<sizeof(opt_screen_overlay)-4){
        out[n]=name[n];out[n+1]=0;
        if(small_text_width(out)+small_text_width("...")>max_px)break;
        n++;
    }
    out[n++]='.';out[n++]='.';out[n++]='.';out[n]=0;
    return out;
}
/* Measure the visible ink, not the padded 24px glyph box. Match text_face's
 * UTF-8 fallback and width clipping, and ignore very faint antialias pixels. */
static void settings_ink_bounds(const char *text,int maxwidth,int *top,int *bottom){
    int used=0;
    while(*text){
        unsigned ch=utf8_codepoint(&text);
        int advance=(int)char_width(ch,1);
        if(used+advance>maxwidth)break;
        const u8 *glyph;
        if(ch>=0xc0 && ch<=0xff)glyph=ui_latin_small_glyph[ch-0xc0];
        else{
            if(ch<32 || ch>126)ch='?';
            glyph=ui_small_glyph[ch-32];
        }
        for(int y=0;y<UI_SMALL_H;y++){
            for(int x=0;x<UI_SMALL_W;x++)if(glyph[y*UI_SMALL_W+x]>=32){
                if(y<*top)*top=y;
                if(y>*bottom)*bottom=y;
            }
        }
        used+=advance;
    }
}
static void draw_settings_menu(void){
    const int left=43,top=26,width=554,height=428;
    u32 white=color(238,243,250),muted=color(172,186,207);
    u32 accent=color(253,132,140);
    rect(0,0,640,480,color(10,14,21));
    rect(left-3,top-3,width+6,height+6,color(9,14,22));
    rect(left,top,width,height,color(25,34,47));
    rect(left,top,width,3,color(247,107,120));
    const char *title=settings_page<0?"SETTINGS":
        settings_page==0?"SETTINGS  /  PLAYBACK":
        settings_page==1?"SETTINGS  /  CONTROLS":
        settings_page==2?"SETTINGS  /  AUDIO":
        settings_page==3?"SETTINGS  /  SUBTITLES":
        settings_page==4?"SETTINGS  /  BROWSER":"SETTINGS  /  POWER & BATTERY";
    small(left+25,top+13,title,width-50,white);
    rect(left+23,top+46,width-46,1,color(58,72,92));
    int count=menu_row_count();
    for(int i=0;i<count;i++){
        int row_step=count>8?35:count>7?39:43;
        int y=top+67+i*row_step;
        char number[64], filename[64];
        const char *name=menu_row_name(settings_page,i);
        const char *value=menu_row_value(settings_page,i,number);
        if(settings_page==0 && i==8){
            int free_px=width-85-small_text_width(name)-16;
            value=overlay_row_text(value,free_px,filename);
        }
        int w=small_text_width(value);
        if(i==settings_selection){
            int highlight_h=row_step-4;
            int highlight_y=y-2+(43-row_step)/2;
            if(count>8){
                int ink_top=UI_SMALL_H,ink_bottom=-1;
                settings_ink_bounds(name,width-85-w,&ink_top,&ink_bottom);
                settings_ink_bounds(value,w+1,&ink_top,&ink_bottom);
                /* Pixel-inclusive bounds: center the background and marker
                 * on the visible label/value pair, to the nearest pixel. */
                if(ink_bottom>=ink_top)
                    highlight_y=y+8+(ink_top+ink_bottom+1)/2-(highlight_h-1)/2;
            }
            rect(left+13,highlight_y,width-26,highlight_h,color(47,63,82));
            rect(left+13,highlight_y+4,3,highlight_h-8,color(247,107,120));
        }
        small(left+29,y+8,name,width-85-w,i==settings_selection?white:muted);
        small(left+width-29-w,y+8,value,w+1,i==settings_selection?accent:white);
    }
    if(settings_page==4){
        const char *path=video_root+sizeof(SD_ROOT)-1;
        while(*path && small_text_width(path)>width-58){
            ++path;while(((u8)*path&0xc0)==0x80)++path;
        }
        small(left+29,top+205,*path?path:"/ (SD card)",width-58,muted);
    }
    rect(left+23,top+389,width-46,1,color(58,72,92));
    const char *hint=settings_page<0?
        (menu_ab_swapped?"B OPEN   RIGHT OPEN   A CLOSE":"A OPEN   RIGHT OPEN   B CLOSE"):
        settings_page==4 && settings_selection==2?
        (menu_ab_swapped?"B OPEN   RIGHT OPEN   A BACK":"A OPEN   RIGHT OPEN   B BACK"):
        (menu_ab_swapped?"UP/DOWN MOVE   LEFT/RIGHT CHANGE   A BACK":
                         "UP/DOWN MOVE   LEFT/RIGHT CHANGE   B BACK");
    draw_popup_hints(hint,left,width,top+397);
}
/* Keep the saved and displayed setting unchanged until a warning is accepted.
 * If the atomic settings write fails, retain the previous selection. */
static void commit_cpu_boost(int index){
    char text[16];int_to_text(cpu_boost_values[index],text);
    if(save_browser_setting("cpu_boost",text)==0)opt_cpu_boost=index;
    else diag_puts("MiniCinema: CPU boost setting not saved\n");
}
static void change_cpu_boost(int direction){
    int next=(opt_cpu_boost+(direction>0?1:3))%4;
    if(next>opt_cpu_boost)cpu_boost_pending=next;
    else commit_cpu_boost(next);
}
static void finish_cpu_boost_warning(int accept){
    int next=cpu_boost_pending;
    cpu_boost_pending=0;
    if(accept && next>opt_cpu_boost && next<4)commit_cpu_boost(next);
}
static void settings_change(int direction,int a_pressed){
    int row=settings_selection,now=0;const char *key=0;
    if(settings_page==0){
        switch(row){
        case 0:remember_resume=!remember_resume;key="remember_resume";now=remember_resume;
               load_resume_marks();break;
        case 1:opt_playback_mode=(opt_playback_mode+(direction>0?1:5))%6;
               key="playback_mode";now=opt_playback_mode;break;
        case 2:opt_video_scaler=(opt_video_scaler+(direction>0?1:2))%3;
               if(save_browser_setting("video_scaler",opt_video_scaler==0?"bicubic":
                   opt_video_scaler==1?"bilinear":"fast_bilinear")<0)
                   diag_puts("MiniCinema: scaler not saved\n");
               return;
        case 3:opt_performance_mode=(opt_performance_mode+(direction>0?1:2))%3;
               if(save_browser_setting("performance_mode",opt_performance_mode==0?"quality":
                   opt_performance_mode==1?"balanced":"speed")<0)
                   diag_puts("MiniCinema: performance mode not saved\n");
               return;
        case 4:change_cpu_boost(direction);return;
        case 5:opt_default_aspect=(opt_default_aspect+(direction>0?1:3))%4;
               key="default_aspect_ratio";now=opt_default_aspect;break;
        case 6:opt_startup_osd_immediate=!opt_startup_osd_immediate;
               key="startup_osd_immediate";now=opt_startup_osd_immediate;break;
        case 7:{static const int times[]={1,2,3,5,8,10};int idx=1;
               for(int i=0;i<6;i++)if(opt_osd_seconds==times[i])idx=i;
               opt_osd_seconds=times[(idx+(direction>0?1:5))%6];
               key="osd_duration_seconds";now=opt_osd_seconds;break;}
        case 8:{int idx=-1;
               for(unsigned i=0;i<overlay_count;i++)
                   if(str_equal(opt_screen_overlay,overlay_names[i]))idx=(int)i;
               idx+=direction>0?1:-1;
               if(idx<-1)idx=(int)overlay_count-1;
               if(idx>=(int)overlay_count)idx=-1;
               if(idx<0)opt_screen_overlay[0]=0;
               else copy_overlay_name(opt_screen_overlay,overlay_names[idx]);
               if(save_browser_setting("screen_overlay",opt_screen_overlay)<0)
                   diag_puts("MiniCinema: overlay setting not saved\n");
               return;}

        }
    }else if(settings_page==1){
        switch(row){
        case 0:shoulder_l1_r1=!shoulder_l1_r1;key="shoulder_l1_r1";now=shoulder_l1_r1;break;
        case 1:shoulder_l2_r2=!shoulder_l2_r2;key="shoulder_l2_r2";now=shoulder_l2_r2;break;
        case 2:opt_start_aspect_shortcut=!opt_start_aspect_shortcut;
               key="start_aspect_shortcut";now=opt_start_aspect_shortcut;break;
        case 3:opt_a_pause_shortcut=!opt_a_pause_shortcut;
               key="a_pause_shortcut";now=opt_a_pause_shortcut;break;
        case 4:opt_b_second_exit=!opt_b_second_exit;
               key="b_second_press_exit";now=opt_b_second_exit;break;
        case 5:opt_x_action=(opt_x_action+(direction>0?1:(int)MC_X_ACTION_COUNT-1))%
                     (int)MC_X_ACTION_COUNT;
               key="x_button_action";now=opt_x_action;break;
        }
    }else if(settings_page==2){
        if(row==0){
            opt_audio_delay+=direction*100;
            if(opt_audio_delay>2000)opt_audio_delay=2000;
            if(opt_audio_delay< -2000)opt_audio_delay=-2000;
            key="audio_delay_ms";now=opt_audio_delay;
        }else if(row==1){
            opt_audio_language=(opt_audio_language+(direction>0?1:(int)MC_LANG_COUNT-1))%(int)MC_LANG_COUNT;
            if(save_browser_setting("preferred_audio_language",
                mc_language_codes[opt_audio_language])<0)
                diag_puts("MiniCinema: audio language not saved\n");
            return;
        }else if(row==2){
            opt_night_mode=!opt_night_mode;key="night_mode";now=opt_night_mode;
        }
    }else if(settings_page==3){
        switch(row){
        case 0:opt_subtitles_enabled=!opt_subtitles_enabled;
               key="subtitles_enabled";now=opt_subtitles_enabled;break;
        case 1:opt_sub_delay+=direction*100;
               if(opt_sub_delay>15000)opt_sub_delay=15000;
               if(opt_sub_delay< -15000)opt_sub_delay=-15000;
               key="subtitle_delay_ms";now=opt_sub_delay;break;
        case 2:opt_sub_size=(opt_sub_size+(direction>0?1:2))%3;
               key="subtitle_size";now=opt_sub_size;break;
        case 3:opt_sub_position=(opt_sub_position+(direction>0?1:2))%3;
               key="subtitle_position";now=opt_sub_position;break;
        case 4:opt_subtitle_language=(opt_subtitle_language+
               (direction>0?1:(int)MC_LANG_COUNT-1))%(int)MC_LANG_COUNT;
               if(save_browser_setting("preferred_subtitle_language",
                  mc_language_codes[opt_subtitle_language])<0)
                   diag_puts("MiniCinema: subtitle language not saved\n");
               return;
        }
    }else if(settings_page==4){
        if(row==0){toggle_browser_previews();return;}
        if(row==1){
            /* A always enables from Off/0 at 5s. RIGHT passes through
             * 0s first; LEFT from 0 returns to Off. */
            if(a_pressed && opt_auto_preview<=0)opt_auto_preview=5;
            else if(opt_auto_preview<0)opt_auto_preview=direction>0?0:-1;
            else if(direction<0 && opt_auto_preview==0)opt_auto_preview=-1;
            else {opt_auto_preview+=direction*5;
                  if(opt_auto_preview>3600)opt_auto_preview=3600;}
            key="auto_preview_seconds";now=opt_auto_preview;
        }
    }else if(settings_page==5){
        if(row==0){static const int times[]={0,15,30,60,90,120};int idx=2;
            for(int i=0;i<6;i++)if(opt_pause_dim_seconds==times[i])idx=i;
            opt_pause_dim_seconds=times[(idx+(direction>0?1:5))%6];
            key="pause_dim_seconds";now=opt_pause_dim_seconds;
        }else if(row==1){static const int low[]={0,5,10,15};int idx=0;
            for(int i=0;i<4;i++)if(opt_low_battery_notice==low[i])idx=i;
            opt_low_battery_notice=low[(idx+(direction>0?1:3))%4];
            key="low_battery_notice";now=opt_low_battery_notice;
        }else if(row==2){static const int times[]={0,15,30,60,90,-1};int idx=0;
            for(int i=0;i<6;i++)if(opt_sleep_timer_minutes==times[i])idx=i;
            opt_sleep_timer_minutes=times[(idx+(direction>0?1:5))%6];
            key="sleep_timer_minutes";now=opt_sleep_timer_minutes;
        }
    }
    if(key)save_int_setting(key,now);
}

static void popup_center(const char *text,int y,int max_width,u32 c){
    int w=small_text_width(text);
    small(320-(w<max_width?w:max_width)/2,y,text,max_width,c);
}
/* Same centered modal style as Restart/Delete, with room for the warning. */
static void draw_cpu_boost_warning(void){
    const int left=43,width=554,top=90,height=300,available=width-32;
    u32 red=color(251,86,89),white=color(244,246,250),soft=color(198,207,218);
    rect(left-4,top-4,width+8,height+8,color(8,13,20));
    rect(left,top,width,height,color(24,33,46));
    rect(left,top,width,3,red);
    popup_center("CPU BOOST WARNING",top+14,available,red);
    popup_center(cpu_boost_names[cpu_boost_pending],top+43,available,white);
    popup_center("Overclocking may cause crashes, instability,",top+76,available,soft);
    popup_center("heat, battery drain and data loss.",top+98,available,soft);
    popup_center("1800 MHz: some Miyoo Mini Plus units only.",top+132,available,
                 cpu_boost_pending==3?red:white);
    popup_center("Do not use 1800 MHz on other models.",top+154,available,soft);
    popup_center("Start at 1400 MHz. Use at your own risk.",top+191,available,white);
    rect(left+23,top+245,width-46,1,color(58,72,92));
    draw_popup_hints(menu_ab_swapped?"B CONFIRM    A CANCEL":"A CONFIRM    B CANCEL",left,width,top+260);
}
/* Return the end of one filename line without splitting UTF-8 characters. */
static const char *filename_line_end(const char *start,int width){
    const char *p=start;
    int used=0;
    while(*p){
        const char *next=p;
        int advance=(int)char_width(utf8_codepoint(&next),1);
        if(used+advance>width && p!=start)break;
        used+=advance;p=next;
    }
    return p;
}
static void draw_delete_confirm(void){
    const int left=59,width=522,available=490,step=22;
    const char *name=items[cursor].name,*p=name;
    int lines=0;
    while(*p){p=filename_line_end(p,available);lines++;}
    int height=160+lines*step,top=(480-height)/2;
    u32 red=color(251,86,89),white=color(244,246,250),soft=color(198,207,218);
    rect(left-4,top-4,width+8,height+8,color(8,13,20));
    rect(left,top,width,height,color(24,33,46));
    rect(left,top,width,3,red);
    popup_center(selected_video()?"DELETE VIDEO?":"DELETE FOLDER?",top+17,available,red);
    p=name;
    for(int i=0;i<lines;i++){
        char line[NAME_MAXLEN+1];
        const char *end=filename_line_end(p,available);
        usize n=(usize)(end-p);
        for(usize j=0;j<n;j++)line[j]=p[j];
        line[n]=0;p=end;
        popup_center(line,top+53+i*step,available,white);
    }
    popup_center(selected_video()?"This will permanently delete the video.":
                 "Only empty folders can be deleted.",top+65+lines*step,available,soft);
    draw_popup_hints(menu_ab_swapped?"B DELETE    A CANCEL":"A DELETE    B CANCEL",left,width,top+height-42);
}
static void draw_actions_menu(void){
    const int left=95,width=450,top=sort_open?104:110;
    u32 white=color(244,246,250),muted=color(174,190,211),red=color(247,107,120);
    int count=sort_open?4:actions_count();
    int first_y=top+80, height=119+count*40;
    rect(left-4,top-4,width+8,height+8,color(8,13,20));
    rect(left,top,width,height,color(24,33,46));
    rect(left,top,width,3,red);
    popup_center(sort_open?"SORT VIDEOS":"ACTIONS",top+17,width-32,white);
    popup_center(sort_open?"Choose video order":nitems?items[cursor].name:
                 "Browser actions",top+43,width-36,muted);
    for(int i=0;i<count;i++){
        int y=first_y+i*40,selected=i==(sort_open?sort_selection:actions_selection);
        const char *name=sort_open?sort_names[i]:i==count-1?"Sort videos":
            count==2?"Delete folder":i==0?"Restart video":"Delete video";
        if(selected){rect(left+14,y-4,width-28,35,color(47,63,82));
            rect(left+14,y,3,27,red);}
        small(left+29,y+4,name,width-65,(!sort_open && i==count-2)?red:
              selected?white:muted);
        if(sort_open && i==browser_sort)small(left+width-82,y+4,"Active",66,color(123,206,166));
        if(!sort_open && i==count-1){
            const char *value=browser_sort==0?"A-Z":browser_sort==1?"Z-A":
                browser_sort==2?"Newest":"Oldest";
            int w=small_text_width(value);
            small(left+width-29-w,y+4,value,w+1,color(123,206,166));
        }
    }
    rect(left+23,top+height-35,width-46,1,color(58,72,92));
    draw_popup_hints(menu_ab_swapped?"B SELECT   A BACK":"A SELECT   B BACK",left,width,top+height-27);
}
static void draw_root_picker(void){
    u32 white=color(244,246,250),muted=color(174,190,211),red=color(251,86,89);
    rect(0,0,640,480,color(10,14,21));
    rect(22,16,596,448,color(25,34,47));
    rect(22,16,596,3,red);
    small(38,30,"SELECT VIDEO DIRECTORY",550,white);
    const char *path=picker_dir;
    /* Preserve the final folder name when the path is wider than the screen. */
    while(*path && small_text_width(path)>550){
        ++path;while(((u8)*path&0xc0)==0x80)++path;
    }
    small(38,57,path,550,muted);
    if(omitted)small(545,30,"512+",64,red);
    rect(38,81,564,1,color(58,72,92));
    if(!nitems)small(42,112,"No subfolders",550,muted);
    for(unsigned i=scrollpos;i<nitems && i<scrollpos+ROWS_PER_PAGE;i++){
        int y=90+(int)(i-scrollpos)*36;
        if(i==cursor){rect(35,y,570,33,color(47,63,82));rect(35,y,3,33,red);}
        rect(48,y+10,20,15,color(129,151,177));
        rect(49,y+7,9,4,color(129,151,177));
        small(81,y+7,items[i].name,505,i==cursor?white:muted);
    }
    if(picker_error)small(38,385,picker_error,560,red);
    else small(38,385,"X selects the folder shown above",560,muted);
    rect(38,412,564,1,color(58,72,92));
    draw_popup_hints(menu_ab_swapped?"B OPEN    X USE CURRENT FOLDER    A BACK":"A OPEN    X USE CURRENT FOLDER    B BACK",22,596,419);
    draw_popup_hints("Y RESTORE DEFAULT    SELECT CANCEL",22,596,442);
}
static void display(void){
    if(picker_open){draw_root_picker();return;}
    if(help_open){
        rect(0,0,640,480,color(10,14,21));
        if(help_ready){
            for(unsigned y=0;y<480;y++)for(unsigned x=0;x<640;x++){
                u8 rgba[4];mc_png_pixel(help_pixels+y*mc_png.stride,x,rgba);
                if(rgba[3]){
                    u32 fg=color(rgba[0],rgba[1],rgba[2]);
                    u32 *px=&canvas[y*640+x];
                    *px=rgba[3]==255?fg:blend(*px,fg,rgba[3]);
                }
            }
        }else{
            label(72,205,"Help image not found",500,color(244,246,250));
            small(75,238,menu_ab_swapped?"help/controls-swapped.png":"help/controls.png",
                  480,color(172,186,207));
        }
        return;
    }
    u32 bg=color(15,19,27),panel=color(27,34,46),muted=color(128,143,161);
    u32 soft=color(198,207,218),white=color(244,246,250),red=color(251,86,89);
    u32 green=color(123,206,166);
    rect(0,0,640,480,bg);
    rect(0,0,640,3,red);
    draw_icon(19,17); /* Align icon center with the title, six pixels lower. */
    text_face(87,21,"MiniCinema",440,white,2);
    {   /* Place the smaller version after the title, lowered for visual alignment. */
        const char *title = "MiniCinema";
        int advance = 0;
        for (const char *ch = title; *ch; ++ch)
            advance += ui_title_advance[(unsigned char)*ch - 32];
        rect(88, 62, advance, 2, red);
        small(87+advance+15,35,"v1.3.2",95,muted);
    }
    rect(22,78,596,1,color(53,62,75));
    const char *folder=cwd;
    for(const char *p=cwd;*p;++p)if(*p=='/' && p[1])folder=p+1;
    small(23,89,"FOLDER",76,muted);
    small(96,89,folder,omitted?(previews_enabled?222:450):
                              (previews_enabled?298:(show_error?343:514)),white);
    if(omitted)small(previews_enabled?330:557,89,"512+",60,red);
    if(nitems==0){
        label(33,187,"No videos found",356,white);
        small(34,215,"Add videos to this directory",360,soft);
    }
    for(unsigned i=scrollpos;i<nitems&&i<scrollpos+ROWS_PER_PAGE;++i){
        int y=113+(int)(i-scrollpos)*38,selected=i==cursor;
        if(selected){
            int selected_y=y+(items[i].is_dir?0:1);
            rect(21,selected_y,previews_enabled?375:597,35,panel);
            rect(21,selected_y,3,35,red);
        }
        if(items[i].is_dir){
            /* Quiet two-tone folder icon with a small tab and inset highlight. */
            u32 edge=color(129,151,177),face=color(68,98,128);
            rect(33,y+12,22,16,edge);
            rect(34,y+11,10,4,edge);
            rect(35,y+14,18,12,face);
            rect(37,y+16,14,1,color(151,174,198));
        }else{
            /* Modern play tile instead of the previous nested squares. */
            u32 frame=color(68,89,114),light=color(126,151,177);
            rect(33,y+7,22,22,frame);
            rect(34,y+8,20,20,color(32,42,56));
            rect(35,y+9,18,1,light);
            for(int h=0;h<13;h++){
                int dy=h<7?h:12-h;
                rect(41,y+12+h,3+dy,1,selected?red:color(174,188,208));
            }
        }
        int marked=items[i].bad || items[i].done || items[i].resumable;
        int status_x=previews_enabled?351:567;
        label(65,y+8,items[i].name,
              previews_enabled ? (items[i].is_dir ? 280 : marked?272:316) :
                                 (marked || items[i].is_dir ? 491 : 547),
              selected?white:soft);
        if(items[i].bad)small(status_x,y+9,"BAD",43,red);
        else if(items[i].done)small(status_x,y+9,"END",43,green);
        else if(items[i].percent){
            char pct[8];unsigned at=0;
            uint_to_text(items[i].percent,pct);
            while(pct[at])at++;
            pct[at++]='%';pct[at]=0;
            small(status_x,y+9,pct,43,selected?white:muted);
        }else if(items[i].resumable)rect(previews_enabled?384:602,y+15,5,5,red);
        if(items[i].is_dir)small(status_x,y+9,"DIR",39,muted);
    }
    if(previews_enabled) preview_draw(410,113);
    if(show_error && !delete_notice){
        int unsupported=ends_with(browser_error," not supported");
        if(previews_enabled){
            rect(417,371,194,40,color(85,36,43));
            if(unsupported){
                char codec[24];
                usize n=str_len(browser_error)-14,i=0; /* without " not supported" */
                for(;i<n && i+1<sizeof(codec);i++)codec[i]=browser_error[i];
                codec[i]=0;
                small(424,377,codec,179,white);
                small(424,392,"not supported",184,soft);
            }else{
                small(424,377,"Playback error",179,white);
                small(424,392,"See log if enabled",184,soft);
            }
        }else{
            /* With the preview panel hidden, keep every video row clear. */
            const char *message=unsupported?browser_error:"Playback failed";
            int w=small_text_width(message);
            if(w>300)w=300;
            rect(602-w,83,w+14,25,color(85,36,43));
            small(609-w,84,message,w+4,white);
        }
    }
    rect(12,434,616,1,color(53,62,75));
    draw_footer_hints(green,soft);
    /* Folder count is lazy and cached; movie numbering remains unchanged. */
    if(nitems>0 && items[cursor].is_dir){
        char path[PATH_CAP], digits[12], shown[16];
        unsigned n=0;
        if(append_path(path,sizeof(path),cwd,items[cursor].name)==0){
            uint_to_text(count_folder_videos(path),digits);
            shown[n++]='(';
            for(unsigned i=0;digits[i] && n<sizeof(shown)-2;i++)shown[n++]=digits[i];
            shown[n++]=')';shown[n]=0;
            int width=small_text_width(shown);
            small(628-width,444,shown,width+1,muted);
        }
    } else if(nitems>0){
        char countbuf[22];unsigned x=0,num=0,total=0;
        char temp[10];unsigned j=0;
        for(unsigned i=0;i<nitems;i++){
            if(!items[i].is_dir){
                total++;
                if(i<=cursor)num++;
            }
        }
        do{temp[j++]=(char)('0'+num%10);num/=10;}while(num&&j<10);
        while (j) {
            countbuf[x++] = temp[--j];
        }
        countbuf[x++] = '/';
        j = 0;
        do{temp[j++]=(char)('0'+total%10);total/=10;}while(total&&j<10);
        while (j) {
            countbuf[x++] = temp[--j];
        }
        countbuf[x] = 0;
        int count_width=small_text_width(countbuf);
        small(628-count_width,444,countbuf,count_width+1,muted);
    }
    if(settings_open)draw_settings_menu();
    if(cpu_boost_pending)draw_cpu_boost_warning();
    if(actions_open || sort_open)draw_actions_menu();
    if(delete_confirm)draw_delete_confirm();
    if(delete_notice){
        rect(55,170,530,140,color(8,13,20));
        rect(59,174,522,132,color(24,33,46));
        rect(59,174,522,3,red);
        popup_center(browser_error,200,490,white);
        draw_popup_hints(menu_ab_swapped?"B OK    A CLOSE":"A OK    B CLOSE",59,522,265);
    }
    if(restart_confirm){
        u32 back=color(24,33,46),white2=color(244,246,250),muted2=color(174,190,211);
        rect(91,169,458,142,color(8,13,20));
        rect(95,173,450,134,back);
        rect(95,173,450,3,red);
        const char *title="RESTART VIDEO?";
        const char *message="Play this video from the beginning?";
        small(320-small_text_width(title)/2,192,title,450,white2);
        small(320-small_text_width(message)/2,224,message,450,muted2);
        draw_popup_hints(menu_ab_swapped?"B RESTART    A CANCEL":"A RESTART    B CANCEL",95,450,266);
    }
    draw_battery();
}
static int init_fb(void){
    fbfd=(int)call4(SYS_openat,AT_FDCWD,(long)"/dev/fb0",O_RDWR|O_CLOEXEC,0);
    if(fbfd<0)return -1;
    if(call3(SYS_ioctl,fbfd,FBIOGET_VSCREENINFO,(long)&vinfo)<0 ||
       call3(SYS_ioctl,fbfd,FBIOGET_FSCREENINFO,(long)&finfo)<0)return -1;
    W=(int)vinfo.xres;H=(int)vinfo.yres;
    pitch=(int)finfo.line_length/4;
    if(W<640 || H<480 || vinfo.bits_per_pixel!=32 ||
       finfo.line_length<(u32)(vinfo.xoffset+W)*4 ||
       vinfo.yoffset+vinfo.yres>vinfo.yres_virtual ||
       finfo.smem_len< (vinfo.yoffset+vinfo.yres)*finfo.line_length ||
       vinfo.red.length>8 || vinfo.green.length>8 || vinfo.blue.length>8 ||
       vinfo.transp.length>8)return -1;
    long mem=call6(SYS_mmap2,0,finfo.smem_len,PROT_READ|PROT_WRITE,MAP_SHARED,fbfd,0);
    if(mem<0 && mem>-4096)return -1;
    fb=(volatile u32*)mem;
    origin_x=(W-640)/2;origin_y=(H-480)/2;
    return 0;
}
struct input_event32 {int sec,usec;u16 type,code;int value;};
struct pollfd32 {int fd;short events,revents;};
static int evfds[12],evcount;
static void setup_inputs(void){
    char path[20]="/dev/input/event0";
    for(int i=0;i<12;i++){
        if(i<10)path[16]=(char)('0'+i);
        else {path[16]='1';path[17]=(char)('0'+i-10);path[18]=0;}
        int fd=open_ro(path);
        if(fd>=0)evfds[evcount++]=fd;
    }
}
/* Actions: 1 up, 2 down, 3 open, 4 back, 5 exit,
 * 6/7 pages, 8/9 sort groups, 10/11 endpoints,
 * 13 Y down, 14 X (actions), 15 SELECT (settings), 16 START (previews),
 * 19 Y released,
 * 17 LEFT, 18 RIGHT (settings). */
static int decode_button(unsigned code){
    switch(code){
    case 103: case 544: return 1;
    case 105: case 546: return 17;
    case 106: case 547: return 18;
    case 108: case 545: return 2;
    case 57: case 304: return menu_ab_swapped?4:3;
    case 56: case 308: return 13; /* Y: battery OSD */
    case 42: case 307: return 14; /* X: browser actions */
    case 29: case 305: return menu_ab_swapped?3:4;
    case 1: case 139: case 316: return 5;
    /* These always navigate in the browser; the Settings toggles apply only
     * to player chapter/video skips, not browser sort groups or pages. */
    case 15: case 109: case 312: return 6; /* L2 */
    case 14: case 104: case 313: return 7; /* R2 */
    case 18: case 310: return 8; /* L1 */
    case 20: case 311: return 9; /* R1 */
    default:return 0;
    }
}
static int combo_select,combo_start,combo_latched,combo_select_used,combo_start_used,held_up,held_down,menu_held,menu_used;
static int next_button(void){
    static struct input_event32 events[16];
    static unsigned used,at;
    struct pollfd32 fds[12];
    for(int i=0;i<evcount;i++){fds[i].fd=evfds[i];fds[i].events=POLLIN;fds[i].revents=0;}
    for(;;){
        while(at<used){
            struct input_event32 event=events[at++];
            if(event.type!=1)continue;
            unsigned code=event.code;
            int value=event.value;
            /* MENU exits on release, and only when it was pressed alone:
             * MENU+volume and MENU+POWER are RedOnion shortcuts. */
            if(code==1 || code==139 || code==316){
                if(value==1){
                    menu_held=1;menu_used=combo_select || combo_start;
                    if(combo_select)combo_select_used=1;
                    if(combo_start)combo_start_used=1;
                }
                else if(value==0 && menu_held){menu_held=0;if(!menu_used)return 5;}
                continue;
            }
            if(menu_held && value){menu_used=1;continue;}
            /* START or SELECT + L2/R2: sound boost and brightness. */
            if(value && (combo_start || combo_select) &&
               (code==15 || code==109 || code==312 || code==14 || code==104 || code==313)){
                if(combo_start)combo_start_used=1;
                if(combo_select)combo_select_used=1;
                continue;
            }
            if(code==97 || code==314 || code==28 || code==315){
                if(value==0 || value==1){
                    int is_select=(code==97 || code==314);
                    if(is_select){
                        if(value){combo_select=1;combo_select_used=combo_start;
                                  if(combo_start)combo_start_used=1;}
                        else {
                            /* A press made while MENU was held was skipped. */
                            int trigger=combo_select && !combo_select_used && !combo_start;
                            combo_select=0;combo_select_used=0;
                            if(!combo_start)combo_latched=0;
                            if(trigger)return 15;
                        }
                    }else{
                        if(value){combo_start=1;combo_start_used=combo_select;
                                  if(combo_select)combo_select_used=1;}
                        else{
                            int trigger=combo_start && !combo_start_used && !combo_select;
                            combo_start=0;combo_start_used=0;
                            if(!combo_select)combo_latched=0;
                            if(trigger)return 16;
                        }
                    }
                    if(!combo_select && !combo_start)combo_latched=0;
                    if(combo_select && combo_start && !combo_latched){
                        combo_latched=1;combo_select_used=combo_start_used=1;return 5;
                    }
                }
                continue;
            }
            if(code==56 || code==308){
                if(value==1)return 13;
                if(value==0)return 19;
                continue;
            }
            if(code==103 || code==544)held_up=value!=0;
            if(code==108 || code==545)held_down=value!=0;
            if(value==1 || (value==2 && (code==103 || code==108 ||
                                           code==544 || code==545))){
                int action=decode_button(code);
                if(action==6 && held_up)return 10;
                if(action==7 && held_down)return 11;
                if(action)return action;
            }
        }
        long r=call3(SYS_poll,(long)fds,evcount,preview_pending?120:-1);
        if(r==0)return 0; /* quiet interval: decode the selected preview */
        if(r==-4)continue; /* EINTR */
        if(r<0)return 5;
        for(int i=0;i<evcount;i++)if(fds[i].revents&POLLIN){
            long n=call3(SYS_read,evfds[i],(long)events,sizeof(events));
            if(n<=0)continue;
            at=0;used=(unsigned)n/sizeof(events[0]);
            break;
        }
        if(at==used)
            for(int i=0;i<evcount;i++)if(fds[i].revents&(8|16|32))return 5;
    }
}
static void uint_to_text(unsigned value,char *out){
    char tmp[12];unsigned n=0,i=0;
    do{tmp[n++]=(char)('0'+value%10);value/=10;}while(value && n<sizeof(tmp));
    while (n) {
        out[i++] = tmp[--n];
    }
    out[i] = 0;
}
static unsigned read_scroll(void){
    char text[20];unsigned n=0;
    if(read_file(SCROLL_FILE,text,sizeof(text))<0)return 0;
    for(unsigned i=0;text[i];i++){
        if(text[i]<'0'||text[i]>'9')return 0;
        n=n*10+(unsigned)(text[i]-'0');
        if(n>=MAX_ITEMS)return 0;
    }
    return n;
}
/* Replace each small state file atomically, retaining its old contents on
 * a failed write or rename. These independent files are also used by the
 * launcher; do not touch LAST_FILE or the saved playlist here. */
static int write_state_file(const char *path,const char *data){
    char temp[PATH_CAP];
    if(str_copy(temp,sizeof(temp),path)<0)return -1;
    usize n=str_len(temp);
    if(n+4>=sizeof(temp))return -1;
    str_copy(temp+n,sizeof(temp)-n,".tmp");
    int fd=(int)call4(SYS_openat,AT_FDCWD,(long)temp,
                     O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0644);
    if(fd<0)return -1;
    usize len=str_len(data),done=0;
    while(done<len){
        long w=call3(SYS_write,fd,(long)(data+done),len-done);
        if(w<=0)break;
        done+=(usize)w;
    }
    if(call1(SYS_close,fd)==0 && done==len &&
       call4(SYS_renameat,AT_FDCWD,(long)temp,AT_FDCWD,(long)path)==0)return 0;
    call3(SYS_unlinkat,AT_FDCWD,(long)temp,0);
    return -1;
}
static void save_viewport(void){
    char num[16];
    if(write_state_file(FOLDER_FILE,cwd)<0)diag_puts("MiniCinema: folder not saved\n");
    uint_to_text(scrollpos,num);
    if(write_state_file(SCROLL_FILE,num)<0)diag_puts("MiniCinema: scroll not saved\n");
}
static void save_browser_position(void){
    char selection[PATH_CAP+2]="";
    if(nitems && append_path(selection,PATH_CAP,cwd,items[cursor].name)<0)
        selection[0]=0;
    for(const char *p=selection;*p;p++)if(*p=='\n'||*p=='\r'){
        selection[0]=0;break;
    }
    /* A newline represents an explicitly empty selection (not a missing file). */
    usize n=str_len(selection);
    selection[n++]='\n';selection[n]=0;
    if(write_state_file(BROWSER_SELECTION_FILE,selection)<0)
        diag_puts("MiniCinema: selection not saved\n");
    save_viewport();
}
static void save_exit_position(void){
    /* Picker scan results are not the video browser's list. Restore the
     * original directory and viewport before saving an exit from the picker. */
    if(picker_open && close_root_picker(0)<0)return;
    save_browser_position();
}
/* Launcher owns destructive I/O and history cleanup. A distinct exit code
 * prevents interpreting a deletion request as a playback selection. */
static int request_delete(void){
    char target[PATH_CAP],next[PATH_CAP]="";
    if(!nitems || append_path(target,sizeof(target),cwd,items[cursor].name)<0)return -1;
    for(const char *p=target;*p;p++)if(*p=='\n'||*p=='\r'||*p=='\t')return -1;
    unsigned neighbor=cursor+1<nitems?cursor+1:cursor?cursor-1:cursor;
    if(neighbor!=cursor){
        if(append_path(next,sizeof(next),cwd,items[neighbor].name)<0)next[0]=0;
        for(const char *p=next;*p;p++)if(*p=='\n'||*p=='\r'){next[0]=0;break;}
    }
    /* Restore the target on failure, or its neighbor on success. */
    if(write_file(DELETE_NEXT_FILE,next)<0 || write_file(SELECT_FILE,target)<0)return -1;
    if(write_state_file(BROWSER_SELECTION_FILE,target)<0)return -1;
    save_viewport();
    return 0;
}
static int restore_browser_position(void){
    load_browser_settings();
    if(str_copy(cwd,sizeof(cwd),video_root)<0)return 3;
    char saved[PATH_CAP];
    if(read_file(FOLDER_FILE,saved,sizeof(saved))==0 && path_under_root(saved)){
        int fd=open_sd_directory(saved);
        if(fd>=0){str_copy(cwd,sizeof(cwd),saved);call1(SYS_close,fd);}
    }
    if(scan_dir()<0)return 4;
    char lastfile[PATH_CAP];
    if((read_file(BROWSER_SELECTION_FILE,lastfile,sizeof(lastfile))==0 ||
        read_file(LAST_FILE,lastfile,sizeof(lastfile))==0) && path_under_root(lastfile)){
        for(unsigned i=0;i<nitems;i++){
            if(append_path(filepath,sizeof(filepath),cwd,items[i].name)==0 &&
               str_equal(filepath,lastfile)){select_visible(i);break;}
        }
    }
    /* Restore exact previous viewport, not just the selected filename. */
    unsigned saved_scroll=read_scroll();
    if(nitems && saved_scroll<=cursor && cursor<saved_scroll+ROWS_PER_PAGE)
        scrollpos=saved_scroll;
    return 0;
}
static int run(void){
    load_menu_ab_swap();
    int restored=restore_browser_position();
    if(restored)return restored;
    load_resume_marks();
    show_error=read_file(ERROR_FILE,browser_error,sizeof(browser_error))==0;
    if(show_error){
        call3(SYS_unlinkat,AT_FDCWD,(long)ERROR_FILE,0);
        delete_notice=str_equal(browser_error,"Video deleted") ||
            str_equal(browser_error,"Video deleted; cleanup incomplete") ||
            str_equal(browser_error,"Could not delete video") ||
            str_equal(browser_error,"Folder deleted") ||
            str_equal(browser_error,"Folder not empty or could not be deleted");
    }
    if(init_fb()<0)return 5;
    setup_inputs();
    if(evcount==0)return 6;
    display();
    flush_full();
    for(;;){
        unsigned oldcursor=cursor, oldscroll=scrollpos;
        int full_redraw=0;
        int action=next_button();
        if(action==0){
            preview_pending=preview_defer=0;
            display();flush_full();continue;
        }
        if(picker_open){
            if(action==5)return 1;
            if(picker_navigate(action)<0)return 4;
            display();flush_full();continue;
        }
        if(help_open){
            if(action==4 || action==15){
                help_open=0;help_ready=0;
                display();flush_full();
            }
            continue;
        }
        if(action==13){
            battery_value=read_battery_level();
            battery_visible=1;
            display();flush_rect(510,10,120,50);
            continue;
        }
        if(action==19){
            battery_visible=0;
            display();flush_rect(510,10,120,50);
            continue;
        }
        /* A fresh press confirms. Left/right and held navigation keys cannot
         * advance the choice or dismiss the warning. Exit never commits it. */
        if(cpu_boost_pending){
            if(action==5){finish_cpu_boost_warning(0);return 1;}
            if(action==3 || action==4 || action==14 || action==15){
                finish_cpu_boost_warning(action==3);
                if(action==15){settings_open=0;settings_page=-1;settings_selection=0;}
                display();flush_full();
            }
            continue;
        }
        /* Y remains visible through navigation until the physical key is released. */
        int dismiss_battery=0;
        int restart_approved=0;
        if(delete_notice){
            if(action==5)return 1;
            if(action==3 || action==4 || action==14 || action==15){
                delete_notice=show_error=0;display();flush_full();
            }
            continue;
        }
        if(restart_confirm || delete_confirm){
            if(action==3){
                if(delete_confirm){
                    delete_confirm=actions_open=0;
                    if(request_delete()==0)return selected_video()?2:7;
                    str_copy(browser_error,sizeof(browser_error),selected_video()?"Could not delete video":
                             "Folder not empty or could not be deleted");
                    delete_notice=show_error=1;display();flush_full();continue;
                }
                restart_confirm=actions_open=0;restart_approved=1;action=14;
            }else if(action==4 || action==14 || action==15 || action==5){
                restart_confirm=delete_confirm=0;
                if(action==5)return 1;
                if(action!=4)actions_open=0;
                display();flush_full();continue;
            }else continue;
        }
        if(!restart_approved && (actions_open || sort_open)){
            if(action==5)return 1;
            if(action==14 || action==15){actions_open=sort_open=0;}
            else if(sort_open){
                if(action==4 || action==17)sort_open=0;
                else if(action==1)sort_selection=(sort_selection+3)%4;
                else if(action==2)sort_selection=(sort_selection+1)%4;
                else if(action==3){
                    if(change_sort(sort_selection)<0)return 4;
                    actions_open=sort_open=0;
                }
            }else{
                int count=actions_count();
                if(action==4 || action==17)actions_open=0;
                else if(action==1)actions_selection=(actions_selection+count-1)%count;
                else if(action==2)actions_selection=(actions_selection+1)%count;
                else if(action==3 || (action==18 && actions_selection==count-1)){
                    if(actions_selection==count-1){sort_open=1;sort_selection=browser_sort;}
                    else if(count==3 && actions_selection==0)restart_confirm=1;
                    else delete_confirm=1;
                }
            }
            display();flush_full();continue;
        }
        if(!restart_approved && action==14 && !settings_open){
            actions_open=1;actions_selection=0;show_error=0;
            display();flush_full();continue;
        }
        /* Dismiss one-shot error notification as soon as navigation resumes. */
        if(show_error){show_error=0;full_redraw=1;}
        if(action==5)return 1;
        if(action==16){toggle_browser_previews();full_redraw=1;}
        else if(action==15){
            settings_open=!settings_open;settings_page=-1;settings_selection=0;
            if(settings_open)load_overlay_names();
            full_redraw=1;
        }else if(settings_open){
            if(action==4){
                if(settings_page>=0){settings_selection=settings_page;settings_page=-1;}
                else settings_open=0;
            }else if(action==1){
                int count=menu_row_count();
                settings_selection=settings_selection?settings_selection-1:count-1;
            }else if(action==2){
                settings_selection=(settings_selection+1)%menu_row_count();
            }else if(action==3 || (action==18 && settings_page<0)){
                if(settings_page<0){
                    if(settings_selection==6){help_open=1;load_controls_help();}
                    else {settings_page=settings_selection;settings_selection=0;}
                }
                else if(settings_page==4 && settings_selection==2){
                    if(start_root_picker()<0)return 4;
                }else settings_change(1,action==3);
            }else if(action==17 || action==18){
                if(settings_page==4 && settings_selection==2){
                    if(action==18 && start_root_picker()<0)return 4;
                }else if(settings_page>=0)settings_change(action==17?-1:1,0);
            }
            full_redraw=1;
        }
        else if(action==1){if(nitems)select_visible(cursor?cursor-1:nitems-1);}
        else if(action==2){if(nitems)select_visible(cursor+1<nitems?cursor+1:0);}
        else if(action==5)return 1;
        else if(action==6){if(cursor>ROWS_PER_PAGE)select_visible(cursor-ROWS_PER_PAGE);else select_visible(0);}
        else if(action==7){select_visible(cursor+ROWS_PER_PAGE<nitems?cursor+ROWS_PER_PAGE:nitems?nitems-1:0);}
        else if(action==8 || action==9){select_visible(nav_letter(action==9));}
        else if(action==10){select_visible(0);}
        else if(action==11){if(nitems)select_visible(nitems-1);}
        else if(action==4){
            if(str_equal(cwd,video_root))continue; /* B never exits MiniCinema. */
            char previous[PATH_CAP];
            str_copy(previous,sizeof(previous),cwd);
            if(up_directory()<0)return 4;
            for(unsigned i=0;i<nitems;i++){
                if(append_path(filepath,sizeof(filepath),cwd,items[i].name)==0 &&
                   str_equal(filepath,previous)){select_visible(i);break;}
            }
            load_resume_marks();
            full_redraw=1;
        }else if((action==3 || (action==14 && restart_approved)) && nitems &&
                 (action!=14 || !items[cursor].is_dir)){
            if(append_path(filepath,sizeof(filepath),cwd,items[cursor].name)==0){
                if(items[cursor].is_dir){
                    int fd=open_sd_directory(filepath);
                    if(fd>=0){
                        call1(SYS_close,fd);
                        str_copy(cwd,sizeof(cwd),filepath);
                        if(scan_dir()<0)return 4;
                        load_resume_marks();
                        full_redraw=1;
                    }
                }else{
                    if(action==14)write_file(RESTART_FILE,"1\n");
                    else call3(SYS_unlinkat,AT_FDCWD,(long)RESTART_FILE,0);
                    char out[PATH_CAP+2];
                    if(str_copy(out,sizeof(out),filepath)==0){
                        usize n=str_len(out);
                        out[n]='\n';out[n+1]=0;
                        if(write_file(SELECT_FILE,out)==0){
                            save_viewport();
                            call3(SYS_unlinkat,AT_FDCWD,(long)BROWSER_SELECTION_FILE,0);
                            if(save_playlist()<0)diag_puts("MiniCinema: cannot write playlist\n");
                            /* Immediate visual acknowledgement before video initialization. */
                            rect(417,368,194,43,color(44,53,67));
                            small(436,381,"Opening video...",169,color(244,246,250));
                            flush_rect(417,368,194,43);
                            return 0;
                        }
                    }
                }
            }
        }
        if(!full_redraw && oldcursor==cursor && oldscroll==scrollpos &&
           !dismiss_battery)continue;
        if(!settings_open && !actions_open && !picker_open && !help_open &&
           !full_redraw && oldcursor!=cursor)
            preview_defer=1;
        else if(full_redraw){preview_defer=0;preview_pending=0;}
        display();
        if(full_redraw)flush_full();
        else {
            /* Always redraw the preview; refresh list region only as needed. */
            int list_width=previews_enabled?375:597;
            if(oldscroll!=scrollpos)flush_rect(21,113,list_width,307);
            else {
                flush_rect(21,113+(int)(oldcursor-scrollpos)*38,list_width,37);
                flush_rect(21,113+(int)(cursor-scrollpos)*38,list_width,37);
            }
            if(previews_enabled)flush_rect(410,113,208,305);
            flush_rect(507,439,126,27);
            if(dismiss_battery)flush_rect(510,10,120,50);
        }
    }
}
void _start(void){
    int result=run();
    if(result==1)save_exit_position();
    call1(SYS_exit,result);
    __builtin_unreachable();
}
/* No libc: keep the handful of possible ARM compiler intrinsics local. */
void *memcpy(void *d,const void *s,usize n){
    u8 *p=d;const u8 *q=s;for(usize i=0;i<n;i++)p[i]=q[i];return d;
}
void *memset(void *d,int v,usize n){
    u8 *p=d;for(usize i=0;i<n;i++)p[i]=(u8)v;return d;
}
void __aeabi_memcpy(void *d,const void *s,usize n){memcpy(d,s,n);}
void __aeabi_memcpy4(void *d,const void *s,usize n){memcpy(d,s,n);}
void __aeabi_memcpy8(void *d,const void *s,usize n){memcpy(d,s,n);}
void __aeabi_memclr(void *d,usize n){memset(d,0,n);}
void __aeabi_memclr4(void *d,usize n){memset(d,0,n);}
void __aeabi_memset(void *d,usize n,int v){memset(d,v,n);}
/* Required by freestanding ARM builds: no libgcc or target libc at link time. */
unsigned __aeabi_uidiv(unsigned numerator, unsigned denominator){
    unsigned quotient=0,remainder=0;
    if(!denominator)return 0;
    for(int bit=31;bit>=0;bit--){
        remainder=(remainder<<1)|((numerator>>(unsigned)bit)&1u);
        if(remainder>=denominator){
            remainder-=denominator; quotient|=1u<<(unsigned)bit;
        }
    }
    return quotient;
}

/* The browser also uses signed division. GCC lowers signed / and % to
 * __aeabi_idiv and __aeabi_idivmod on this ARM target. Use unsigned magnitudes
 * so the helper itself never requires another signed-division runtime symbol.
 */
int __aeabi_idiv(int numerator, int denominator){
    unsigned n=(unsigned)numerator,d=(unsigned)denominator;
    if(numerator<0)n=0u-n;
    if(denominator<0)d=0u-d;
    unsigned q=__aeabi_uidiv(n,d);
    if((numerator<0)!=(denominator<0))q=0u-q;
    return (int)q;
}

/* Signed quotient in r0 and signed remainder in r1 (ARM EABI/AAPCS).
 * The subtraction is done in registers, so even INT_MIN is safe here.
 */
__asm__(
    ".text\n"
    ".align 2\n"
    ".global __aeabi_idivmod\n"
    ".type __aeabi_idivmod, %function\n"
    "__aeabi_idivmod:\n"
    "    push {r4, r5, r6, lr}\n"
    "    mov r4, r0\n"
    "    mov r5, r1\n"
    "    bl __aeabi_idiv\n"
    "    mul r2, r0, r5\n"
    "    sub r1, r4, r2\n"
    "    pop {r4, r5, r6, pc}\n"
    ".size __aeabi_idivmod, .-__aeabi_idivmod\n"
);

/* ARM EABI expects __aeabi_uidivmod to return quotient in r0 and remainder
 * in r1. Implement both using our libc-free __aeabi_uidiv above, rather than
 * pulling in libgcc (which also defines __aeabi_uidiv and references raise).
 * Saving four registers maintains AAPCS stack alignment across the BL.
 */
__asm__(
    ".text\n"
    ".align 2\n"
    ".global __aeabi_uidivmod\n"
    ".type __aeabi_uidivmod, %function\n"
    "__aeabi_uidivmod:\n"
    "    push {r4, r5, r6, lr}\n"
    "    mov r4, r0\n"
    "    mov r5, r1\n"
    "    bl __aeabi_uidiv\n"
    "    mul r2, r0, r5\n"
    "    sub r1, r4, r2\n"
    "    pop {r4, r5, r6, pc}\n"
    ".size __aeabi_uidivmod, .-__aeabi_uidivmod\n"
);
