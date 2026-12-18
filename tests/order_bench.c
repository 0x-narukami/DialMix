#include <stdio.h>
#include <time.h>
#include "shared/core.h"
int main(void){
    enum{N=512,K=64,LOOPS=5000};
    unsigned order[N]; int active[K],rows[K];
    volatile int sum=0;
    for(int i=0;i<N;i++)order[i]=i;
    for(int i=0;i<K;i++)active[i]=i*7;
#ifdef DM_WORKSPACE
    int scratch[N];
#define SCRATCH ,scratch
#else
#define SCRATCH
#endif
    clock_t start=clock();
    for(int j=0;j<LOOPS;j++){
        dm_sort(order,N,active,K,rows SCRATCH);
        sum+=rows[j%K];
        dm_move(rows,K,1,44);
        dm_store(order,N,active,K,rows SCRATCH);
    }
    printf("%.4f microseconds, checksum %d\n",1e6*(clock()-start)/CLOCKS_PER_SEC/LOOPS,sum);
}
