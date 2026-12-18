/* A tiny virtual filesystem to test the installer without writing a Windows profile. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/setup.c"
static int fs[3*PARTS],denyWrite,denyMove;
static int id(Str path) {
    for(int i=0;i<PARTS;i++){
        if(path==parts[i].dest)return i;
        if(path==parts[i].temp)return i+PARTS;
        if(path==parts[i].backup)return i+2*PARTS;
    }
    assert(0);return -1;
}
U GetFileAttributesW(Str p){return fs[id(p)]?128:~0u;}
H CreateFileW(Str f,U access,U share,H attr,U disposition,U flags,H tm) {
    int i=id(f);
    assert(i>=PARTS && i<2*PARTS && disposition==1);
    if(fs[i])return (H)(S)-1;
    fs[i]=-1;return (H)(P)i;
}
int WriteFile(H f,const void *ptr,U n,U *written,H ov){
    int i=(int)(P)f;assert((P)ptr==200-PARTS+(P)i && n==128);
    if(i==denyWrite)return 0;
    fs[i]=42;*written=n;return 1;
}
int CloseHandle(H f){return 1;}
int DeleteFileW(Str p){fs[id(p)]=0;return 1;}
int MoveFileExW(Str srcp,Str dst,U flags) {
    int a=id(srcp),b=id(dst);
    if(a==denyMove || fs[b] || !fs[a])return 0;
    fs[b]=fs[a];fs[a]=0;return 1;
}
H FindResourceW(H m,Str name,Str type){assert((P)type==10);return (H)name;}
U SizeofResource(H m,H ref){return 128;}
H LoadResource(H m,H ref){return ref;}
H LockResource(H ref){return ref;}
static void profile(int mask){
    memset(fs,0,sizeof(fs));memset(parts,0,sizeof(parts));
    for(int i=0;i<PARTS;i++)if(mask&(1<<i))fs[i]=41;
    denyWrite=denyMove=-1;
}
int main(void){
    SET(destDir,L"C:\\Programs\\DialMix");
    for(int mask=0;mask<(1<<PARTS);mask++){
        profile(mask);assert(installAll());
        for(int i=0;i<PARTS;i++)assert(fs[i]==((i==2 || i==3) && (mask&(1<<i))?41:42));
        for(int i=PARTS;i<3*PARTS;i++)assert(!fs[i]);
        for(int fail=0;fail<3*PARTS;fail++){
            profile(mask);
            if(fail<PARTS)denyWrite=PARTS+fail;
            else denyMove=fail<2*PARTS?fail:fail-2*PARTS;
            int before[3*PARTS];memcpy(before,fs,sizeof(fs));
            if(!installAll())assert(!memcmp(before,fs,sizeof(fs)));
        }
    }
    profile(15);fs[PARTS]=99;assert(!installAll() && fs[PARTS]==99);
    profile(3);fs[2*PARTS+1]=99;assert(!installAll() && fs[2*PARTS+1]==99 && fs[0]==41 && fs[1]==41);
    puts("Windows setup staging, rollback, custom themes and collisions OK");
    return 0;
}
