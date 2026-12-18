#pragma once
#include "platform.h"
#include "shared/core.h"

#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define PATH_CAP 4096
#define MAX_APPS 64
#define MAX_SESSIONS 256
typedef W Path[PATH_CAP];
static U length(Str v) { U n=0; while(v[n]) ++n; return n; }
static void copyText(W *dest,U cap,Str src) {
    U i=0;
    while(i+1<cap && src[i]) {dest[i]=src[i]; ++i;}
    dest[i]=0;
}
static void appendText(W *dest,U cap,Str tail) {
    U n=length(dest);
    if(n<cap) copyText(dest+n,cap-n,tail);
}
static int samePath(Str a,Str b) { return CompareStringOrdinal(a,-1,b,-1,1)==2; }
static Str namePart(Str s) {
    Str part=s;
    for(;*s;++s) if(*s==L'\\' || *s==L'/')part=s+1;
    return part;
}
static int isExe(Str path) {
    U n=length(path);
    return n>4 && samePath(path+n-4,L".exe");
}
static int clamp(int x,int a,int b) {return dm_bound(x,a,b);}
typedef struct {int offset,low,high;} Change;
static void addStep(Change *c,int delta) {
    c->low=dm_volume(c->low,delta,1);
    c->high=dm_volume(c->high,delta,1);
    c->offset=(c->low==c->high)?0:c->offset+delta;
}
static int applyChange(Change c,int v) {return clamp(v+c.offset,c.low,c.high);}
static int keyAction(U key,P msg) {
    if(key!=0xae && key!=0xaf) return 0;
    if(msg==0x100 || msg==0x104) return key==0xaf?1:-1;
    if(msg==0x101 || msg==0x105) return 2;
    return 0;
}

static const Guid clsEnumerator={0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
static const Guid iidEnumerator={0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
static const Guid iidManager={0x77aa99a0,0x1bd6,0x484f,{0x8b,0xc7,0x2c,0x65,0x4c,0x9a,0x9b,0x6f}};
static const Guid iidControl={0xbfb7ff88,0x7239,0x4fc9,{0x8f,0xa2,0x07,0xc9,0x50,0xbe,0x9c,0x6d}};
static const Guid iidVolume={0x87ce5498,0x68d6,0x44e5,{0x92,0x15,0x6d,0xa4,0x7e,0xf8,0x83,0xd8}};

typedef struct { int (*query)(H,const Guid*,H*); H addRef; U (*release)(H); } UnknownV;
typedef struct { UnknownV base; int (*enumEndpoints)(H,int,U,H*); } EnumeratorV;
typedef struct { UnknownV base; int (*count)(H,U*); int (*item)(H,U,H*); } CollectionV;
typedef struct { UnknownV base; int (*activate)(H,const Guid*,U,H,H*); } DeviceV;
typedef struct { UnknownV base; H session,volume; int (*getEnumerator)(H,H*); } ManagerV;
typedef struct { UnknownV base; int (*state)(H,int*); H slot[10]; int (*pid)(H,U*); int (*isSystem)(H); } ControlV;
typedef struct { UnknownV base; int (*set)(H,float,const Guid*); int (*get)(H,float*); int (*setMute)(H,int,const Guid*); int (*mute)(H,int*); } VolumeV;
_Static_assert(offsetof(ControlV,pid)==14*sizeof(H) && offsetof(VolumeV,set)==3*sizeof(H),"Core Audio ABI");
#define VT(obj,type) (*(type **)(obj))
static void release(H obj) { if(obj) VT(obj,UnknownV)->release(obj); }
typedef struct { H control; int level,active,muted; } Session;
typedef struct { int level,active,muted,matched,failed,devices; } Status;
typedef struct { Path path; int active; } AudioApp;
static AudioApp apps[MAX_APPS];
static Session found[MAX_SESSIONS];
static U appCount,foundCount;
static Path processPath;

static int addApp(Str path,int active) {
    U i=0;
    while(i<appCount && !samePath(path,apps[i].path))++i;
    if(i==MAX_APPS)return -1;
    if(i==appCount) {
        copyText(apps[i].path,PATH_CAP,path);
        apps[i].active=0;
        ++appCount;
    }
    apps[i].active|=active;
    return (int)i;
}
/* The PID cache lives for one enumeration only. PIDs and session IDs are reusable. */
typedef struct {U pid;int index,match;} ProcessHit;
static ProcessHit processes[64];
static int matches(U pid,Str file,int list,int active){
    ProcessHit *hit=processes+(pid%COUNT(processes));
    if(hit->pid==pid){
        if(hit->index>=0)apps[hit->index].active|=active;
        return hit->match;
    }
    U n=PATH_CAP;
    H handle=OpenProcess(0x1000,0,pid);
    if(!handle)return 0;
    int ok=QueryFullProcessImageNameW(handle,0,processPath,&n);
    CloseHandle(handle);
    if(!ok || n>=PATH_CAP)return 0;
    processPath[n]=0;
    hit->pid=pid;
    hit->index=list && isExe(processPath)?addApp(processPath,active):-1;
    hit->match=*file && samePath(file,processPath);
    return hit->match;
}
static void inspectSession(H session,Str target,int list,Status *status) {
    H ctrl=0,vol=0;
    U pid=0;
    int state=2,mute=0;
    float level=0;
    if(VT(session,UnknownV)->query(session,&iidControl,&ctrl)<0 || !ctrl)return;
    ControlV *api=VT(ctrl,ControlV);
    if(api->state(ctrl,&state)<0 || state==2 || api->isSystem(ctrl)!=1 ||
       api->pid(ctrl,&pid)<0 || !pid)goto done;
    if(!matches(pid,target,list,state==1))goto done;
    if(foundCount==MAX_SESSIONS || VT(session,UnknownV)->query(session,&iidVolume,&vol)<0 ||
       !vol || VT(vol,VolumeV)->get(vol,&level)<0 || !(level>=0 && level<=1)) {
        ++status->failed;
        goto done;
    }
    VT(vol,VolumeV)->mute(vol,&mute);
    Session *r=found+foundCount++;
    r->control=vol; vol=0;
    r->level=(int)(level*100.0f+0.5f); r->active=state==1; r->muted=mute;
done:
    release(vol); release(ctrl);
}
static void inspectDevice(H device,Str path,int list,Status *status) {
    H mgr=0,sessions=0;
    U count=0;
    if(VT(device,DeviceV)->activate(device,&iidManager,23,0,&mgr)<0 || !mgr)goto done;
    if(VT(mgr,ManagerV)->getEnumerator(mgr,&sessions)<0 || !sessions)goto done;
    CollectionV *items=VT(sessions,CollectionV);
    if(items->count(sessions,&count)<0)goto done;
    ++status->devices;
    for(U i=0;i<count;++i) {
        H session=0;
        if(items->item(sessions,i,&session)>=0 && session)inspectSession(session,path,list,status);
        release(session);
    }
done:
    release(sessions);release(mgr);
}
static H deviceSource;
static int reuseAudio;
static void closeAudio(void){
    release(deviceSource);
    deviceSource=0;
}
static Status sessionsFor(Str path,int list,const Change *change,int mute) {
    Status result={-1,0,0,0,0,0};
    H devices=0;
    U count=0;
    foundCount=0;
    if(list)appCount=0;
    if(!list && !*path) return result;
    for(U i=0;i<COUNT(processes);++i)processes[i].pid=0;
    if(!deviceSource && (CoCreateInstance(&clsEnumerator,0,1,&iidEnumerator,&deviceSource)<0 || !deviceSource))goto done;
    if(VT(deviceSource,EnumeratorV)->enumEndpoints(deviceSource,0,1,&devices)<0 || !devices)goto done;
    CollectionV *items=VT(devices,CollectionV);
    if(items->count(devices,&count)<0)goto done;
    for(U i=0;i<count;++i) {
        H device=0;
        if(items->item(devices,i,&device)>=0 && device)inspectDevice(device,path,list,&result);
        release(device);
    }
    if(mute==-2 && foundCount){
        U i=0;
        while(i<foundCount && !found[i].active)++i;
        mute=!found[i<foundCount?i:0].muted;
    }
    for(U i=0;i<foundCount;++i) {
        Session *s=found+i;
        int level=s->level;
        if(mute>=0 && mute!=s->muted) {
            if(VT(s->control,VolumeV)->setMute(s->control,mute,0)<0)++result.failed;
            else s->muted=mute;
        }
        if(change) {
            int next=applyChange(*change,level);
            if(level!=next && VT(s->control,VolumeV)->set(s->control,next/100.0f,0)<0) ++result.failed;
            else level=next;
        }
        if(!result.matched || (s->active && !result.active)) {
            result.level=level; result.active=s->active; result.muted=s->muted;
        }
        ++result.matched;
        release(s->control);
        s->control=0;
    }
done:
    release(devices);if(!reuseAudio || !result.devices)closeAudio();
    return result;
}
static Status scan(Str path,int list,const Change *change) {
    return sessionsFor(path,list,change,-1);
}
