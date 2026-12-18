#pragma once
#include "volume.h"
static int max2(int a,int b){return a>b?a:b;}


enum { WIN_W=468, WIN_H=464, POP_W=256, POP_H=70 };
enum { HOME, PREFS, MIXLIST, SHORTCUTS, RECORD, GENERAL, LOOK, LIBRARY, PICTURE, CONFIRM };
enum { EDIT=100, MIXER, BROWSE, STEP, LESS, MORE, OSD, LOGIN, PAUSE, APPLY, HIDE, OPEN, QUIT,
       GEAR, BACK, PENCIL, STYLE, RELOAD, NIGHT, KEYS, NEWKEY, PREV, NEXT, REFRESH,
       GENERAL_PAGE, LOOK_PAGE, LIB_PAGE, PAUSE_KEY, TRACK, SILENCE, CLEAR_PAUSE,
       AUTO_MODE, HAND_MODE, RESET_ORDER, SEARCH, RESET_ICONS, REPLACE, RESTORE,
       CAPTION, RESET_CAPTION, MAIN_SIZE, POP_SIZE, WIDTH, HEIGHT, RADIUS, ARC,
       RESET_LOOK, DEFAULT_SIZE, TAB_THEME, TAB_WINDOWS, APP_SLIDE, SHAPE_SLIDE, FINISH_PATH, CANCEL_RESET, APP_OPT=160, SHAPE_OPT=165, STANDARD_STYLE=174, CORNER=180, LANGUAGE_FIRST=190, RECENT=300, AUDIO=500, CHANGE=600, REMOVE=700, GRIP=800, INDEX=900, PICK=1000 };
enum { ONTRAY=0x8001, ONTURN, ONOPEN, ONPAIR, ONFOCUS, ONIMAGE, ONCONFIG, ONLANGUAGE, POLL=1, DISMISS, RETRY, TIP, NOTICE, ANIMATE, SCROLL_ROWS, CHECKFOCUS, RESIZE, LIVE, MIX_POLL, TRANSIT };
#define HKCU ((H)(S)-2147483647)
#define RESOURCE(n) ((Str)(P)(n))
#define SET(a,b) copyText((a),(U)COUNT(a),(b))
#define ADD(a,b) appendText((a),(U)COUNT(a),(b))

static const W title[]=L"DialMix";
#define MSG_ONLY ((H)(S)-3)
static const W tuiClass[]=L"DialMix.ConsoleTui.40";
static const W serviceClass[]=L"DialMix.ConsoleListener.40";
static const W windowClass[]=L"DialMix.Settings.3421";
static const W settings[]=L"Software\\DialMix";
static const W startup[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const W *const names[]={L"Target",L"Recent1",L"Recent2",L"Recent3",L"Recent4"};

static H instance,window,popup,icon,smallIcon,entry,editBrush;
static H normal,medium,bold,heading,big,small,popName,popValue,popSmall;
static P gdip;
static U dpi=96,taskbarCreated,step=2;
#ifdef _MSC_VER
static volatile int enabled;
static volatile U epoch;
#else
static _Atomic int enabled;
static _Atomic U epoch;
#endif
static int showOsd=1,inTray,ready,quitting,loginOn;
static int hookError,page,typing,listOffset,keysOffset,mixerForKeys;
static int hover,pressed,focusId,tooltip,tracking,frameW,frameH,popW,popH;
static int wheelPart;
static Path history[COUNT(names)],input,expanded,chosen,runCommand,oldRun,selection;
#define target history[0]
static Status status={-1,0,0,0,0,0};
static Tray tray;
static H hookThread,hookReady;
static U hookId;
static int installed;
static Str notice,question;
static int asking;
static Path unverified;
static void ask(int kind,Str text) {
    asking=kind;question=text;
    tooltip=hover=focusId=pressed=0;
    InvalidateRect(window,0,0);
}
static W brand[49]=L"DialMix";
static H defaultLarge,defaultSmall,brandPhoto;
static int displayed=-1,pendingVolume=-1;
static void checkMotion(void);
static void updateBrand(void);
static void showSample(void);
static void present(H h);
static void go(int dest);
static void refresh(void);
static void action(int cmd);
static void formatName(Str path,W *dest) {
    Str name=namePart(path);
    copyText(dest,260,name);
    if(isExe(name) && length(name)<260)dest[length(name)-4]=0;
    if(*dest)CharUpperBuffW(dest,1);
}
static int px(int v) { return (int)((v*(int)dpi+48)/96); }
static void number(W *s,U size,U value) {
    W tmp[16]; U n=0,k=0;
    do {tmp[n++]=(W)(L'0'+value%10); value/=10;} while(value);
    while(n && k+1<size) s[k++]=tmp[--n];
    s[k]=0;
}
static void warn(Str msg) {
#ifdef DM_CONSOLE
    (void)msg;
#else
    if(ready && IsWindowVisible(window))ask(1,msg);
    else MessageBoxW(window,msg,brand,0x30);
#endif
}
static int readText(Str key,Str name,Path buf) {
    U size=PATH_CAP*sizeof(W);
    if(RegGetValueW(HKCU,key,name,2,0,buf,&size)!=0 || size<2 || size%2) {
        buf[0]=0;return 0;
    }
    buf[PATH_CAP-1]=0;
    return 1;
}
static U readNumber(Str name,U fallback) {
    U v=0,size=sizeof(v);
    return RegGetValueW(HKCU,settings,name,16,0,&v,&size)==0 && size==sizeof(v)?v:fallback;
}
static int writeText(Str key,Str name,Str s) {
    return RegSetKeyValueW(HKCU,key,name,1,s,(length(s)+1)*2)==0;
}
static int writeNumber(Str name,U v) {
    return readNumber(name,~v)==v || RegSetKeyValueW(HKCU,settings,name,4,&v,sizeof(v))==0;
}
#include "language.h"
#ifndef DM_SETUP
static void loadSettings(void) {
    static Path oldTarget;
    SET(oldTarget,target);
    for(U i=0;i<COUNT(names);++i) {
        if(!readText(settings,names[i],history[i]) || !isExe(history[i]))history[i][0]=0;
    }
    if(!samePath(oldTarget,target)){
        ++epoch;
        pendingVolume=displayed=-1;
    }
    step=readNumber(L"Step",2);
    if(!step || step>10)step=2;
#if !defined(DM_CONSOLE) || defined(CLI_TEST)
    showOsd=readNumber(L"OSD",1)!=0;
    U n=GetModuleFileNameW(0,input,PATH_CAP);
    if(n && n+10<PATH_CAP) {
        SET(runCommand,L"\"");
        ADD(runCommand,input);
        ADD(runCommand,L"\" /tray");
    }
#endif
}
static void remember(Str path) {
    U i=0;
    while(i+1<COUNT(names) && !samePath(path,history[i]))++i;
    if(!i)return;
    int ok=1;
    while(i) {
        if(!samePath(history[i],history[i-1])){
            SET(history[i],history[i-1]);ok&=writeText(settings,names[i],history[i]);
        }
        --i;
    }
    SET(target,path);
    ok&=writeText(settings,names[0],target);
    if(!ok)warn(TR(save_target_failed));
}
static int startsAtLogin(void) {
    return *runCommand && readText(startup,title,oldRun) && samePath(runCommand,oldRun);
}
static int setLogin(int yes) {
    if(yes) {
        if(!*runCommand || length(runCommand)>259)return 0;
        return writeText(startup,title,runCommand);
    }
    if(!startsAtLogin())return 1;
    H key=0;
    if(RegOpenKeyExW(HKCU,startup,0,2,&key)!=0)return 0;
    int ok=RegDeleteValueW(key,title)==0;
    RegCloseKey(key);
    return ok;
}
static int backgroundArg(void) {
    Str s=GetCommandLineW();
    int quote=0;
    while(*s && (quote || (*s!=L' ' && *s!=L'\t'))) { if(*s==L'"')quote=!quote; ++s; }
    while(*s==L' ' || *s==L'\t')++s;
    return samePath(s,L"/tray");
}

#if !defined(DM_CONSOLE) || defined(CLI_TEST)
#include "theme.h"
#endif
#include "keys.h"
static S onVolume(int code,P message,S data) {
    if(code==0 && data) {
        int action=keyAction(*(const U *)data,message);
        if(action && enabled) {
            if(action!=2) PostMessageW(window,ONTURN,epoch,action);
            return 1;
        }
        if(pairEvent(*(const U*)data,message))return 1;
    }
    return CallNextHookEx(0,code,message,data);
}
static U listen(H unused) {
    (void)unused;
    Msg msg;
    for(U i=0;i<256;++i)eaten[i]=0;
    PeekMessageW(&msg,0,0,0,0);
    H hook=SetWindowsHookExW(13,onVolume,instance,0);
    installed=hook!=0;
    SetEvent(hookReady);
    if(!hook)return 1;
    while(GetMessageW(&msg,0,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    UnhookWindowsHookEx(hook);
    return 0;
}
static void stop(void) {
    enabled=0;
    if(hookThread) {
        PostThreadMessageW(hookId,0x12,0,0);
        WaitForSingleObject(hookThread,0xffffffff);
        CloseHandle(hookThread);
        hookThread=0;
    }
    ++epoch;
}
static int start(void) {
    if(hookThread){enabled=1;return 1;}
    installed=0;
    hookReady=CreateEventW(0,1,0,0);
    if(!hookReady)return 0;
    hookThread=CreateThread(0,0,listen,0,0,&hookId);
    if(hookThread)WaitForSingleObject(hookReady,0xffffffff);
    CloseHandle(hookReady);
    if(!installed) {stop();return 0;}
    enabled=1;
    return 1;
}
static Change collectSteps(int direction,int fromKey){
    Change change={0,0,100};
    addStep(&change,direction*(int)step);
    if(fromKey) {
        Msg next;
        for(int i=0;i<256 && PeekMessageW(&next,window,ONTURN,ONTURN,1);++i) {
            if(next.wp==epoch)addStep(&change,next.lp>0?(int)step:-(int)step);
        }
    }
    return change;
}
static int positive(Str str,int lo,int hi) {
    if(!*str || (str[0]=='0' && str[1]))return -1;
    int v=0;
    for(;*str;++str) {
        if(*str<'0' || *str>'9')return -1;
        v=v*10+(*str-'0');if(v>hi)return -1;
    }
    return v>=lo?v:-1;
}
#endif
