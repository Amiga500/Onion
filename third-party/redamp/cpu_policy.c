/* Never change PLL or userspace speed. Performance retains frequency limits;
 * battery mode can lower the existing maximum to a supported frequency.
 * A RAM marker survives a killed player; launcher recovery retries.
 * Cooperating RedAmp instances serialize ownership with a separate lock. */
#define _GNU_SOURCE
#include "cpu_policy.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <ctype.h>
#include <sys/file.h>
#include <sys/stat.h>

static char policy[512],state[512],lockpath[512];
static int configured, previous=-1;
static int paths(void)
{
    if(configured)return configured>0;
#ifdef M2D_HOST
    /* Host builds never touch real sysfs. Test fixtures opt in explicitly. */
    const char *root=getenv("MA_CPU_TEST_ROOT");
    if(!root||root[0]!='/'||strlen(root)>400){configured=-1;return 0;}
    snprintf(policy,sizeof policy,"%s",root);
    snprintf(state,sizeof state,"%s/owner",root);
    snprintf(lockpath,sizeof lockpath,"%s/lock",root);
#else
    const char *p="/sys/devices/system/cpu/cpufreq/policy0";
    if(access("/sys/devices/system/cpu/cpufreq/policy0/scaling_governor",R_OK)!=0)
        p="/sys/devices/system/cpu/cpu0/cpufreq";
    snprintf(policy,sizeof policy,"%s",p);
    snprintf(state,sizeof state,"/tmp/redamp_cpu_state");
    snprintf(lockpath,sizeof lockpath,"/tmp/redamp_cpu_lock");
#endif
    configured=1;return 1;
}
static int read_value(const char *name,char *out,size_t cap)
{
    char path[600];snprintf(path,sizeof path,"%s/%s",policy,name);
    FILE *f=fopen(path,"r");if(!f)return 0;
    int ok=fgets(out,(int)cap,f)!=NULL;fclose(f);
    if(ok){out[strcspn(out,"\r\n")]=0;ok=out[0]!=0;}
    return ok;
}
static int read_policy(char gov[32],unsigned long *max)
{
    char buf[64],*end;
    if(!read_value("scaling_governor",gov,32)||!read_value("scaling_max_freq",buf,sizeof buf))return 0;
    errno=0;*max=strtoul(buf,&end,10);return !errno&&*buf&&!*end&&*max>0;
}
static int dynamic(const char *gov)
{
    return !strcmp(gov,"ondemand")||!strcmp(gov,"conservative")||
           !strcmp(gov,"schedutil")||!strcmp(gov,"interactive");
}
static int write_gov(const char *gov)
{
    char path[600];snprintf(path,sizeof path,"%s/scaling_governor",policy);
    FILE *f=fopen(path,"w");if(!f)return 0;
    int ok=fprintf(f,"%s\n",gov)>0;if(fclose(f)!=0)ok=0;return ok;
}
/* Linux /proc/PID/stat field 22, robust to spaces and parentheses in comm. */
static unsigned long long start_time(int pid)
{
    char path[64],line[2048];snprintf(path,sizeof path,"/proc/%d/stat",pid);
    FILE *f=fopen(path,"r");if(!f)return 0;
    int ok=fgets(line,sizeof line,f)!=NULL;fclose(f);if(!ok)return 0;
    char *p=strrchr(line,')');if(!p)return 0;
    p++;for(int field=3;field<22;field++){
        while(*p==' ')p++;
        while(*p&&*p!=' ')p++;
    }
    while(*p==' ')p++;
    return strtoull(p,NULL,10);
}
static int write_max(unsigned long max){
    char path[600];snprintf(path,sizeof path,"%s/scaling_max_freq",policy);
    FILE *f=fopen(path,"w");if(!f)return 0;
    int ok=fprintf(f,"%lu\n",max)>0;if(fclose(f)!=0)ok=0;return ok;
}
/* Select an advertised step at 75% of the existing limit, never below
 * 600 MHz or scaling_min_freq. Unknown/unsupported policies stay normal. */
static unsigned long battery_limit(unsigned long max){
    char buf[1024],minbuf[64],*end;
    if(!read_value("scaling_min_freq",minbuf,sizeof minbuf)||
       !read_value("scaling_available_frequencies",buf,sizeof buf))return 0;
    unsigned long min=strtoul(minbuf,&end,10);
    if(!min||*end||min>=max)return 0;
    unsigned long floor=min>600000?min:600000, target=max-max/4, best=0;
    if(target<floor)return 0;
    char *p=buf;
    while(*p){
        while(*p==' '||*p=='\t')p++;
        if(!*p)break;
        unsigned long v=strtoul(p,&end,10);
        if(end==p)return 0;
        if(v>=floor&&v<=target&&v>best)best=v;
        p=end;
    }
    return best<max?best:0;
}
typedef struct {int pid;unsigned long long start;char gov[32];unsigned long max,cap;} owner;
static int read_owner(owner *o)
{
    int fd=open(state,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);if(fd<0)return errno==ENOENT?0:-1;
    struct stat st;if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)){close(fd);return -1;}
    FILE *f=fdopen(fd,"r");if(!f){close(fd);return -1;}
    char line[256];o->cap=0;
    int got=fgets(line,sizeof line,f)!=NULL;fclose(f);
    if(!got)return -1;
    int used=0,extra=0;
    int n=sscanf(line,"%d %llu %31s %lu%n",&o->pid,&o->start,o->gov,&o->max,&used);
    if(n!=4)return -1;
    char *rest=line+used;while(isspace((unsigned char)*rest))rest++;
    if(*rest){if(sscanf(rest,"%lu%n",&o->cap,&extra)!=1)return -1;rest+=extra;while(isspace((unsigned char)*rest))rest++;}
    return !*rest&&o->pid>1&&o->start&&o->max&&
        (dynamic(o->gov)||(o->cap&&!strcmp(o->gov,"performance")))&&o->cap<o->max?1:-1;
}
static int own_alive(const owner *o)
{
    unsigned long long s=start_time(o->pid);
    if(s)return s==o->start;
    /* If procfs is temporarily unavailable, do not steal a live owner. */
    return kill(o->pid,0)==0||errno!=ESRCH;
}
static int acquire_lock(void)
{
    int fd=open(lockpath,O_WRONLY|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return -1;
    if(flock(fd,LOCK_EX|LOCK_NB)!=0){close(fd);return -1;}
    return fd;
}
static void restore_locked(int self)
{
    owner o;int r=read_owner(&o);if(r!=1)return;
    if(own_alive(&o)&&!(self&&o.pid==getpid()&&o.start==start_time(getpid())))return;
    char gov[32];unsigned long max;
    if(!read_policy(gov,&max))return;
    if(max!=(o.cap?o.cap:o.max)||(!o.cap&&strcmp(gov,"performance"))){
        fprintf(stderr,"[cpu] policy changed externally or already restored; leaving it alone\n");
        unlink(state);return;
    }
    if((o.cap?write_max(o.max):write_gov(o.gov))&&read_policy(gov,&max)&&(o.cap||!strcmp(gov,o.gov))&&max==o.max){
        fprintf(stderr,"[cpu] restored policy: %s governor, max %lu kHz\n",gov,o.max);unlink(state);
    }else fprintf(stderr,"[cpu] restore failed; recovery marker retained\n");
}
void cpu_policy_recover(void)
{
    if(!paths())return;
    int fd=acquire_lock();if(fd<0)return;
    restore_locked(0);close(fd);
}
void cpu_policy_log(void)
{
    if(!paths())return;
    char gov[32];unsigned long max;
    if(read_policy(gov,&max))fprintf(stderr,"[cpu] governor=%s max_khz=%lu\n",gov,max);
}
void cpu_policy_update(int enabled)
{
    if(enabled<0||enabled>2)enabled=0;
    if(enabled==previous||!paths())return;
    int fd=acquire_lock();if(fd<0)return;
    previous=enabled;
    restore_locked(1);
    if(enabled){
        owner o;char gov[32];unsigned long max;
        if(read_owner(&o)==0&&read_policy(gov,&max)&&
           (dynamic(gov)||(enabled==2&&!strcmp(gov,"performance")))){
            unsigned long cap=enabled==2?battery_limit(max):0;
            if(enabled==2&&!cap){fprintf(stderr,"[cpu] battery cap unavailable; using normal policy\n");close(fd);return;}
            unsigned long long start=start_time(getpid());
            /* Save ownership before changing sysfs. Never execute marker text. */
            char tmp[600];snprintf(tmp,sizeof tmp,"%s.XXXXXX",state);
            int m=start?mkstemp(tmp):-1;
            if(m>=0){
                int ok=dprintf(m,"%d %llu %s %lu %lu\n",getpid(),start,gov,max,cap)>0;
                if(close(m)!=0)ok=0;
                if(ok)ok=rename(tmp,state)==0;
                if(!ok)unlink(tmp);
                else{
                    char check[32];unsigned long limit;
                    if(read_policy(check,&limit)&&limit==max&&!strcmp(check,gov)&&
                       (cap?write_max(cap):write_gov("performance"))&&read_policy(check,&limit)&&
                       !strcmp(check,cap?gov:"performance")&&limit==(cap?cap:max))
                        fprintf(stderr,"[cpu] %s (max %lu kHz)\n",cap?"battery cap":"performance governor",limit);
                    else restore_locked(1);
                }
            }
        }
    }
    close(fd);
}
