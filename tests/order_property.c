#include <stdio.h>
#include <stdlib.h>
#include "shared/core.h"
int main(void) {
    enum {CAP=512, LIVE=64};
    unsigned rank[CAP],ref[CAP];
    int ids[LIVE],row[LIVE],expected[LIVE],index[CAP];
    srand(917);
    for(int round=0;round<5000;round++){
        int n=rand()%(CAP+1),count=0;
        for(int i=0;i<n;++i){
            int p=rand()%(i+1);
            if(p!=i)rank[i]=rank[p];
            rank[p]=i;
            if(count<LIVE && rand()%5==0)ids[count++]=i;
        }
        while(count<LIVE && rand()%3==0)ids[count++]=-1;
        for(int i=0;i<count;++i){
            int p=rand()%count,t=ids[p];ids[p]=ids[i];ids[i]=t;
        }
        int j=0;
        for(int i=0;i<n;++i){
            ref[i]=rank[i];
            for(int k=0;k<count;++k)if(ids[k]==(int)rank[i])expected[j++]=k;
        }
        for(int i=0;i<count;++i)if(ids[i]<0)expected[j++]=i;
        dm_sort(rank,n,ids,count,row,index);
        if(j!=count)return 1;
        for(int i=0;i<count;++i)if(row[i]!=expected[i])return 2;
        if(count>1)dm_move(row,count,rand()%count,rand()%count);
        dm_store(rank,n,ids,count,row,index);
        j=0;
        for(int i=0;i<n;++i){
            for(int k=0;k<count;++k)if(ids[k]==(int)ref[i]){
                while(j<count && ids[row[j]]<0)++j;
                if(j==count)return 3;
                ref[i]=ids[row[j++]];
                break;
            }
            if(ref[i]!=rank[i])return 4;
        }
    }
    puts("5000 randomized order and inactive-slot comparisons OK");
}
