#include "volume.h"

#define CHECK(expr) do { if(!(expr))return __LINE__; } while(0)
typedef struct Obj { H table; U id; } Obj;
typedef struct Row { Str path; int state,isSystem,level,writes,fail; } Row;
#define PLAYER L"C:\\Music\\player.exe"
#define OTHER L"D:\\other\\player.exe"
#define BROWSER L"C:\\Браузер\\browser.exe"
static Row data[]={
    {PLAYER,0,0,24,0,0},
    {PLAYER,2,0,62,0,0},
    {PLAYER,1,1,21,0,0},
    {OTHER,1,0,50,0,0},
    {PLAYER,1,0,99,0,0},
    {BROWSER,1,0,90,0,0},
    {PLAYER,1,0,0,0,0},
    {0,1,0,54,0,0}
};
static Obj enumerator,endpoints,devices[2],managers[2],sessions[2],controls[8],volumes[8];
static U refs,handles,failed,offline,creates;
static int get(H *out,Obj *x) {++refs; *out=x; return 0;}
static U drop(H x) {if(!x)++failed;return --refs;}
static U id(H x) {return ((Obj*)x)->id;}
static int query(H s,const Guid *which,H *out) {
    if(which->a==0xbfb7ff88)return get(out,controls+id(s));
    if(which->a==0x87ce5498)return get(out,volumes+id(s));
    ++failed;return -1;
}
static int getState(H s,int *out) {*out=data[id(s)].state;return 0;}
static int getPid(H s,U *out) {*out=id(s)+101;return id(s)==4?0x889000d:0;}
static int isSystem(H s) {return !data[id(s)].isSystem;}
static int getVol(H s,float *out) {*out=data[id(s)].level/100.f;return 0;}
static int muted[8]={0,0,0,0,0,1,0,0};
static int getMute(H s,int *out) {*out=muted[id(s)];return 0;}
static int setMute(H s,int on,const Guid *context) {
    if(context)++failed;
    muted[id(s)]=on;return 0;
}
static int setVol(H s,float val,const Guid *context) {
    Row *row=&data[id(s)];
    if(context || val<0 || val>1)++failed;
    if(row->fail)return -1;
    row->level=(int)(val*100+.5f);++row->writes;return 0;
}
static int enumOutputs(H s,int flow,U mask,H *out) {
    if(s!=&enumerator || flow!=0 || mask!=1)++failed;
    return get(out,&endpoints);
}
static int collectionCount(H s,U *out) {*out=s==&endpoints?2:4;return 0;}
static int item(H s,U i,H *out) {
    return get(out,s==&endpoints?devices+i:controls+4*id(s)+i);
}
static int activate(H x,const Guid *iid,U flags,H arg,H *out) {
    if(iid->a!=0x77aa99a0 || arg || flags!=23)++failed;
    return get(out,managers+id(x));
}
static int sessionList(H x,H *out) {return get(out,sessions+id(x));}
int CoCreateInstance(const Guid *cls,H parent,U mode,const Guid *iid,H *out) {
    if(cls->a!=0xbcde0395 || iid->a!=0xa95664d2 || parent || mode!=1)++failed;
    ++creates;return offline?-1:get(out,&enumerator);
}
H OpenProcess(U mask,int inherit,U pid) {
    if(mask!=0x1000 || inherit || pid<101 || pid>108)++failed;
    if(pid==108)return 0;
    ++handles;return controls+(pid-101);
}
int QueryFullProcessImageNameW(H h,U flags,W *buf,U *n) {
    if(flags)++failed;
    copyText(buf,*n,data[id(h)].path); *n=length(buf);
    return 1;
}
int CloseHandle(H h) {if(!h)++failed;--handles;return 1;}
static W lower(W c){return c>=L'A' && c<=L'Z'?(W)(c+32):c;}
int CompareStringOrdinal(Str a,int al,Str b,int bl,int fold) {
    if(al>=0 && al==bl) {
        for(int i=0;i<al;++i)if(lower(a[i])!=lower(b[i]))return 1;
        return 2;
    }
    if(al!=-1 || bl!=-1 || !fold)++failed;
    while(*a && lower(*a)==lower(*b)){++a;++b;}
    return !*a && !*b ? 2 : 1;
}
static void init(void) {
    static EnumeratorV e={{0,0,drop},enumOutputs};
    static CollectionV c={{0,0,drop},collectionCount,item};
    static DeviceV d={{0,0,drop},activate};
    static ManagerV m={{0,0,drop},0,0,sessionList};
    static ControlV a={{query,0,drop},getState,{0},getPid,isSystem};
    static VolumeV v={{0,0,drop},setVol,getVol,setMute,getMute};
    enumerator.table=&e; endpoints.table=&c;
    for(U i=0;i<2;++i) {
        devices[i].table=&d;managers[i].table=&m;sessions[i].table=&c;
        devices[i].id=managers[i].id=sessions[i].id=i;
    }
    for(U i=0;i<COUNT(data);++i) {
        controls[i].table=&a;volumes[i].table=&v;
        controls[i].id=volumes[i].id=i;
    }
}
int tests(void) {
    init();
    W sample[48];copyText(sample,COUNT(sample),L"C:\\Music\\");
    appendText(sample,COUNT(sample),L"PLAYER.EXE");
    CHECK(samePath(namePart(sample),L"player.exe"));
    CHECK(samePath(sample,PLAYER) && !samePath(sample,OTHER));
    CHECK(isExe(sample) && !isExe(L"player.exe.bak") && !isExe(L""));
    CHECK(keyAction(0xae,0x100)==-1 && keyAction(0xaf,0x104)==1);
    CHECK(keyAction(0xae,0x101)==2 && keyAction(0xaf,0x105)==2);
    for(U k=0;k<256;++k)
        if(k!=0xae && k!=0xaf)CHECK(!keyAction(k,0x100) && !keyAction(k,0x101));
    for(int step=1;step<=10;++step)
        for(int initial=0;initial<=100;++initial)
            for(int pattern=0;pattern<256;++pattern) {
                Change c={0,0,100};int seq=initial;
                for(int bit=0;bit<8;++bit) {
                    int n=(pattern&(1<<bit))?step:-step;
                    addStep(&c,n);seq=clamp(seq+n,0,100);
                    CHECK(applyChange(c,initial)==seq);
                }
            }
    Change up={0,0,100};addStep(&up,2);
    Change down={0,0,100};addStep(&down,-10);
    Status s=scan(sample,1,0);
    CHECK(s.matched==3 && !s.failed && s.active && s.level==99 && s.devices==2 && !s.muted);
    CHECK(appCount==3 && apps[0].active==1 && samePath(apps[2].path,BROWSER));
    for(U i=0;i<COUNT(data);++i)CHECK(!data[i].writes);
    s=scan(sample,0,&up);
    CHECK(s.level==100 && s.matched==3);
    CHECK(data[0].level==26 && data[4].level==100 && data[6].level==2);
    CHECK(!data[1].writes && !data[2].writes && !data[3].writes && !data[5].writes && !data[7].writes);
    s=scan(PLAYER,0,&down);
    CHECK(s.level==90 && data[0].level==16 && data[6].level==0);
    s=scan(BROWSER,0,&down);
    CHECK(s.level==80 && s.muted && data[4].level==90);
    s=sessionsFor(PLAYER,0,0,1);
    CHECK(s.muted && s.level==90 && muted[0] && muted[4] && muted[6] && !muted[3]);
    s=sessionsFor(PLAYER,0,0,0);
    CHECK(!s.muted && s.level==90 && !muted[4] && muted[5]);
    Change half={0,50,50};
    s=scan(PLAYER,0,&half);
    CHECK(s.level==50 && data[0].level==50 && data[4].level==50 && data[6].level==50 && data[5].level==80);
    s=scan(L"C:\\NoFile.exe",0,&down);
    CHECK(!s.matched && s.level==-1 && data[3].level==50);
    data[3].fail=1;
    s=scan(OTHER,0,&down);
    CHECK(s.failed==1 && s.level==50 && !data[3].writes);
    data[3].fail=0;data[3].path=PLAYER;
    s=scan(PLAYER,0,&up);
    CHECK(s.matched==4 && data[3].level==52);
    CHECK(!refs && !handles);
    U before=creates;reuseAudio=1;
    for(int i=0;i<1000;++i){
        s=scan(PLAYER,0,0);
        CHECK(s.matched==4 && refs==1 && !handles);
    }
    CHECK(creates==before+1);
    s=sessionsFor(PLAYER,0,0,-2);CHECK(s.muted && muted[3] && muted[6]);
    s=sessionsFor(PLAYER,0,0,-2);CHECK(!s.muted && !muted[3] && !muted[6]);
    closeAudio();reuseAudio=0;
    offline=1;s=scan(PLAYER,0,&up);
    CHECK(!s.devices && !s.matched && data[3].level==52);
    CHECK(!refs && !handles && !failed);
    return 0;
}
#ifndef MS_ABI_TEST
int main(void) {return tests();}
#endif
