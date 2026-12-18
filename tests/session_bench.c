/* CPU cost of the Windows adapter with fixed in-memory endpoint fixtures. */
#include <stdio.h>
#include <time.h>
#define main original_main
#include "tests.c"
#undef main
int main(void){
    enum { RUNS=100000 };
    volatile unsigned checksum=0;
    init();
#ifdef DM_WORKSPACE
    reuseAudio=1;
#endif
    clock_t start=clock();
    for(int j=0;j<RUNS;++j){
        Status s=scan(PLAYER,1,0);
        if(s.matched!=3 || !s.active || appCount!=3)return 1;
        checksum+=s.level+appCount;
    }
    clock_t mid=clock();
    for(int j=0;j<RUNS;++j){
#ifdef DM_WORKSPACE
        Status s=sessionsFor(PLAYER,0,0,-2);
#else
        Status old=scan(PLAYER,0,0);
        Status s=sessionsFor(PLAYER,0,0,!old.muted);
#endif
        if(s.matched!=3 || s.muted!=(1-(j&1)) || s.failed)return 2;
        checksum+=s.muted;
    }
    clock_t end=clock();
#ifdef DM_WORKSPACE
    closeAudio();
#endif
    if(refs || handles || failed)return 3;
    printf("%.4f %.4f %u\n",1e6*(mid-start)/CLOCKS_PER_SEC/RUNS,
           1e6*(end-mid)/CLOCKS_PER_SEC/RUNS,checksum);
}
