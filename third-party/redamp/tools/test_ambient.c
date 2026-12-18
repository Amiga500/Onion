#include "ambient.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    assert(ambient_id("ambient:0")==0&&ambient_id("ambient:9")==9);
    assert(ambient_id("ambient:10")==-1&&ambient_id("ambient:00")==-1);
    assert(ambient_id("ambient:1x")==-1&&ambient_id("ambient:100")==-1);
    float a[1024],b[1024];
    for(int p=0;p<AMBIENT_PRESETS;p++){
        int id=ambient_preset_id(p);
        ambient_synth *x=ambient_open_seeded(id,12345),*y=ambient_open_seeded(id,12345);
        assert(x&&y&&ambient_name(id)[0]);
        double energy=0;
        for(int k=0;k<1000;k++){
            assert(ambient_read(x,a,512)==512&&ambient_read(y,b,512)==512);
            assert(!memcmp(a,b,sizeof a));
            for(int j=0;j<1024;j++){assert(isfinite(a[j])&&fabsf(a[j])<1);energy+=a[j]*a[j];}
        }
        /* Presets are level-matched; none should be near-silent or hot. */
        double db=10*log10(energy/(1000.0*1024));
        assert(db>-30&&db<-16);
        ambient_close(x);ambient_close(y);
    }
    /* Public IDs match the alphabetical display order. */
    for(int i=1;i<AMBIENT_PRESETS;i++)
        assert(strcmp(ambient_name(ambient_preset_id(i-1)),ambient_name(ambient_preset_id(i)))<0);
    ambient_synth *first=ambient_open_seeded(0,123),*second=ambient_open_seeded(0,456);
    assert(first&&second);
    ambient_read(first,a,512);ambient_read(second,b,512);
    assert(memcmp(a,b,sizeof a)!=0);
    ambient_close(first);ambient_close(second);
    /* Surf should have a clearly audible rise and fall over a wave cycle. */
    ambient_synth *ocean=ambient_open_seeded(AMBIENT_OCEAN_TIDES,12345);
    assert(ocean);
    double lo=1e9,hi=0;
    for(int sec=0;sec<12;sec++){
        double e=0;
        for(int k=0;k<93;k++){
            assert(ambient_read(ocean,a,512)==512);
            for(int j=0;j<1024;j++)e+=a[j]*a[j];
        }
        if(e<lo)lo=e;
        if(e>hi)hi=e;
    }
    assert(hi>lo*2);
    ambient_close(ocean);
    assert(!ambient_open(-1)&&!ambient_open(AMBIENT_PRESETS)&&!ambient_open(12));
    puts("Ambient synthesis: PASS");
    return 0;
}
