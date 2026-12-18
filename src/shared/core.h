#pragma once
/* No system headers. Both desktop adapters and the two terminals use these rules. */
#ifdef DM_BUILD
#define DM_API __attribute__((visibility("default")))
#else
#define DM_API static inline
#endif
DM_API int dm_bound(int n,int a,int b){return n<a?a:n>b?b:n;}
DM_API int dm_volume(int current,int amount,int relative){
    return dm_bound((relative?current:0)+amount,0,100);
}
DM_API int dm_toggle(int current,int force){return force<0?!current:!!force;}
DM_API int dm_move(int *ids,int count,int from,int to){
    if(from==to || from<0 || to<0 || from>=count || to>=count)return 0;
    int id=ids[from],dir=to>from?1:-1;
    for(int p=from;p!=to;p+=dir)ids[p]=ids[p+dir];
    ids[to]=id;return 1;
}
DM_API int dm_focus(unsigned *order,int count,unsigned item){
    int i=0;
    while(i<count && order[i]!=item)++i;
    if(!i || i==count)return 0;
    for(;i>0;--i)order[i]=order[i-1];
    order[0]=item;return 1;
}
/* Active IDs are unique. The caller owns count integers, reused by both passes. */
#define DM_WORKSPACE 1
DM_API void dm_index(int count,const int *active,int n,int *index) {
    for(int i=0;i<count;++i)index[i]=-1;
    for(int j=0;j<n;++j)if((unsigned)active[j]<(unsigned)count)index[active[j]]=j;
}
DM_API void dm_sort(const unsigned *rank,int count,const int *active,int n,int *rows,int *index){
    int pos=0;
    dm_index(count,active,n,index);
    for(int i=0;i<count;++i){
        int row=index[rank[i]];
        if(row>=0)rows[pos++]=row;
    }
    for(int j=0;j<n;++j)if((unsigned)active[j]>=(unsigned)count)rows[pos++]=j;
}
/* Only write the slots occupied by live apps. Hidden sessions retain their ranks. */
DM_API void dm_store(unsigned *rank,int count,const int *active,int n,const int *rows,int *index){
    int k=0;
    dm_index(count,active,n,index);
    for(int i=0;i<count;++i)if(index[rank[i]]>=0){
        while(k<n && (unsigned)active[rows[k]]>=(unsigned)count)++k;
        if(k<n)rank[i]=(unsigned)active[rows[k++]];
    }
}
enum {DM_UP=1,DM_DOWN,DM_PAGE_UP,DM_PAGE_DOWN,DM_LEFT,DM_RIGHT,DM_ENTER};
DM_API int dm_cursor(int current,int count,int pageSize,int key){
    int delta=key==DM_UP?-1:key==DM_DOWN?1:key==DM_PAGE_UP?-pageSize:key==DM_PAGE_DOWN?pageSize:0;
    return count>0?dm_bound(current+delta,0,count-1):0;
}
DM_API int dm_position(int old,int value,int count){return value>=1 && value<=count?value-1:old;}
