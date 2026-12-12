#define _DEFAULT_SOURCE
#include "cpu_policy.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
static char root[]="/tmp/redamp-cpu-XXXXXX";
static void put(const char *name,const char *s){char path[256];snprintf(path,sizeof path,"%s/%s",root,name);FILE *f=fopen(path,"w");assert(f);assert(fprintf(f,"%s\n",s)>0);assert(!fclose(f));}
static void expect(const char *name,const char *s){char path[256],b[64];snprintf(path,sizeof path,"%s/%s",root,name);FILE *f=fopen(path,"r");assert(f);assert(fgets(b,sizeof b,f));fclose(f);b[strcspn(b,"\n")]=0;assert(!strcmp(b,s));}
int main(void){
    assert(mkdtemp(root));setenv("MA_CPU_TEST_ROOT",root,1);
    put("scaling_governor","ondemand");put("scaling_max_freq","1200000");
    cpu_policy_update(1);expect("scaling_governor","performance");expect("scaling_max_freq","1200000");
    cpu_policy_update(0);expect("scaling_governor","ondemand");
    cpu_policy_update(1);put("scaling_governor","userspace");cpu_policy_update(0);expect("scaling_governor","userspace");
    cpu_policy_update(1);expect("scaling_governor","userspace");cpu_policy_update(0);
    put("scaling_governor","ondemand");cpu_policy_update(1);put("scaling_max_freq","1000000");cpu_policy_update(0);expect("scaling_governor","performance");expect("scaling_max_freq","1000000");
    put("scaling_governor","ondemand");
    int pipefd[2];assert(!pipe(pipefd));pid_t child=fork();assert(child>=0);
    if(!child){close(pipefd[0]);cpu_policy_update(1);assert(write(pipefd[1],"1",1)==1);pause();_exit(0);}
    close(pipefd[1]);char b;assert(read(pipefd[0],&b,1)==1);close(pipefd[0]);expect("scaling_governor","performance");
    cpu_policy_recover();expect("scaling_governor","performance"); /* live owner untouched */
    assert(!kill(child,SIGKILL));assert(waitpid(child,NULL,0)==child);
    cpu_policy_recover();expect("scaling_governor","ondemand");expect("scaling_max_freq","1000000");
    put("scaling_max_freq","1200000");put("scaling_min_freq","200000");
    put("scaling_available_frequencies","200000 600000 800000 1000000 1200000");
    cpu_policy_update(2);expect("scaling_max_freq","800000");expect("scaling_governor","ondemand");
    cpu_policy_update(0);expect("scaling_max_freq","1200000");
    cpu_policy_update(2);put("scaling_governor","performance");cpu_policy_update(0);
    expect("scaling_governor","performance");expect("scaling_max_freq","1200000");
    cpu_policy_update(2);expect("scaling_max_freq","800000");put("scaling_max_freq","1000000");
    cpu_policy_update(0);expect("scaling_max_freq","1000000");
    put("scaling_max_freq","1200000");put("scaling_governor","userspace");
    cpu_policy_update(2);expect("scaling_max_freq","1200000");cpu_policy_update(0);
    put("scaling_governor","ondemand");put("scaling_min_freq","1000000");
    cpu_policy_update(2);expect("scaling_max_freq","1200000");cpu_policy_update(0);
    put("scaling_min_freq","200000");
    assert(!pipe(pipefd));child=fork();assert(child>=0);
    if(!child){close(pipefd[0]);cpu_policy_update(2);assert(write(pipefd[1],"1",1)==1);pause();_exit(0);}
    close(pipefd[1]);assert(read(pipefd[0],&b,1)==1);close(pipefd[0]);expect("scaling_max_freq","800000");
    cpu_policy_recover();expect("scaling_max_freq","800000");
    assert(!kill(child,SIGKILL));assert(waitpid(child,NULL,0)==child);
    cpu_policy_recover();expect("scaling_max_freq","1200000");expect("scaling_governor","ondemand");
    char path[256];const char *files[]={"scaling_governor","scaling_max_freq","owner","lock","scaling_min_freq","scaling_available_frequencies"};
    for(int i=0;i<6;i++){snprintf(path,sizeof path,"%s/%s",root,files[i]);unlink(path);}assert(!rmdir(root));
    puts("Governor and battery cap ownership, limits, external changes, unsupported policy and crash recovery: PASS");return 0;
}
