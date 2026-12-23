/* Only successful changed snapshots trigger an atomic settings write. */
#define _DEFAULT_SOURCE
#include "core.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(void){
    char root[]="/tmp/redamp-settings-XXXXXX";assert(mkdtemp(root));
    snprintf(data_dir,sizeof data_dir,"%s",root);settings_load();
    assert(S.ram_cache==1&&!S.battery_cpu&&!S.auto_screen_off&&S.auto_update_library&&!S.track_pause_ms&&!S.scrobble_logging);
    settings_save();assert(settings_write_count()==1);
    settings_save();assert(settings_write_count()==1);
    S.battery_cpu=1;S.ram_cache=0;S.auto_update_library=0;S.auto_screen_off=180;S.track_pause_ms=3000;settings_save();assert(settings_write_count()==2);
    settings_save();assert(settings_write_count()==2);
    S.cur_pos_ms=6000;settings_save();assert(settings_write_count()==3);
    settings_load();assert(S.battery_cpu&&!S.ram_cache&&S.auto_screen_off==180&&S.cur_pos_ms==6000&&!S.auto_update_library&&S.track_pause_ms==3000);
    char path[1024];snprintf(path,sizeof path,"%s/settings.ini",root);
    const int legacy[]={0,1,2,3,5,10};
    for(unsigned i=0;i<sizeof legacy/sizeof legacy[0];i++){
        FILE *f=fopen(path,"w");assert(f);fprintf(f,"track_pause=%d\n",legacy[i]);assert(!fclose(f));
        settings_load();assert(S.track_pause_ms==legacy[i]*1000);
    }
    for(int i=0;i<TRACK_PAUSE_COUNT;i++){
        S.track_pause_ms=track_pause_steps[i];settings_save();settings_load();assert(S.track_pause_ms==track_pause_steps[i]);
    }
    FILE *f=fopen(path,"w");assert(f);fputs("track_pause_ms=500\ntrack_pause=10\n",f);assert(!fclose(f));
    settings_load();assert(S.track_pause_ms==500);
    f=fopen(path,"w");assert(f);fputs("track_pause_ms=214748364999\n",f);assert(!fclose(f));
    settings_load();assert(!S.track_pause_ms);
    S.scrobble_logging=1;settings_save();settings_load();assert(S.scrobble_logging);
    assert(!unlink(path));assert(!rmdir(root));
    puts("Power settings persistence and unchanged-write suppression: PASS");return 0;
}
