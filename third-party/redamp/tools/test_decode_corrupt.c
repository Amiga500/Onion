// Damaged or mislabelled files must fail to open without touching freed memory.
#include <stdio.h>
#include <string.h>
#include "decode.h"
int main(int argc,char **argv){
    int failed=0;
    for(int i=1;i<argc;i++){
        int want=strstr(argv[i],"good")!=NULL;
        for(int pass=0;pass<4;pass++){
            dec_info info;
            decoder *d=pass&1?dec_open_transition(argv[i],&info):dec_open(argv[i],&info);
            if((d!=NULL)!=want){fprintf(stderr,"FAIL %s: opened=%d\n",argv[i],d!=NULL);failed=1;}
            if(d){static float out[4096*2];dec_read(d,out,4096);dec_close(d);}
        }
    }
    if(!failed)puts("Damaged tracks fail to open cleanly: PASS");
    return failed;
}
