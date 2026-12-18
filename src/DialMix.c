#include "runtime.h"
static void setTip(void) {
    SET(tray.tip,brand);ADD(tray.tip,L"  •  ");if(!enabled)ADD(tray.tip,TR(pause));
    if(enabled) {
        if(status.muted){ADD(tray.tip,TR(muted));ADD(tray.tip,L"  •  ");}
        W pct[16];
        if(status.level>=0) {
            number(pct,COUNT(pct),(U)status.level);
            ADD(tray.tip,pct);
            ADD(tray.tip,L"%  •  ");
        }
        W name[260];formatName(target,name);ADD(tray.tip,name);
    }
}
static void addTray(void) {
    tray.size=sizeof(tray);
    tray.hwnd=window;
    tray.id=1;tray.message=ONTRAY;tray.icon=smallIcon;
    tray.flags=1|2|4;
    setTip();
    inTray=Shell_NotifyIconW(0,&tray);
    if(!inTray)inTray=Shell_NotifyIconW(1,&tray);
    if(!inTray) SetTimer(window,RETRY,3000,0);
    else KillTimer(window,RETRY);
}
static void refresh(void) {
    if(!ready)return;
    if(IsWindowVisible(window)){checkMotion();InvalidateRect(window,0,0);}
    if(inTray) {
        W old[128]; SET(old,tray.tip);setTip();
        if(!samePath(old,tray.tip) && !Shell_NotifyIconW(1,&tray))addTray();
    }
}
static void showPopup(void) {
    if(!showOsd || IsWindowVisible(window))return;
    Rect r;
    MonitorInfo mon={sizeof(mon),{0},{0},0};
    if(GetMonitorInfoW(MonitorFromWindow(window,2),&mon))r=mon.work;
    else if(!SystemParametersInfoW(48,0,&r,0))return;
    if(!IsWindowVisible(popup))present(popup);
    int w=popW,h=popH;
    SetWindowPos(popup,(H)(S)-1,r.left+(r.right-r.left-w)/2,r.bottom-h-px(32),w,h,0x50);
    InvalidateRect(popup,0,0);
    SetTimer(popup,DISMISS,1300,0);
}

static void flash(Str text) {
    notice=text;SetTimer(window,NOTICE,2400,0);
    InvalidateRect(window,0,0);
}
static void toggle(int desired) {
    hookError=0;
    if(desired && *target) {
        if(!start())hookError=1;
    } else if(*target && plainPair(links[PAUSE_ID].chord)) {
        if(!hookThread && !start())hookError=1;
        enabled=0;++epoch;
    } else stop();
    if(!hookError && *target)writeNumber(L"Enabled",(U)enabled);
    syncKeys();
    if(!enabled)ShowWindow(popup,0);
    refresh();
    if(hookError)warn(TR(dial_failed));
}
static void openMain(int rescan) {
    ShowWindow(popup,0);
    if(!IsWindowVisible(window))present(window);
    ShowWindow(window,IsIconic(window)?9:5);
    SetForegroundWindow(window);
    SetTimer(window,POLL,300,0);
    if(rescan)status=scan(target,0,0);
    refresh();
}
static void showSettings(void){openMain(1);}
static void toTray(void) {
    if(!inTray)addTray();
    if(!inTray) {
        ask(2,TR(quit_no_tray));
        return;
    }
    go(HOME);
    KillTimer(window,POLL);ShowWindow(window,0);
}
static int fieldId;
static void changeField(void);
static void updateDirty(void) {
    if(typing && fieldId!=EDIT){changeField();return;}
    if(!ready)return;
    GetWindowTextW(entry,selection,PATH_CAP);
    if(typing)changeField();
    InvalidateRect(window,0,0);
}
static void stage(Str path) {
    SetWindowTextW(entry,path);updateDirty();
}
static void activatePath(Str path) {
    if(!isExe(path))return;
    pendingVolume=-1;
    if(!samePath(target,path)){++epoch;remember(path);displayed=-1;}
    stage(target);
    status=scan(target,0,0);
    if(!enabled)toggle(1);
    else refresh();
    if(IsWindowVisible(popup))InvalidateRect(popup,0,0);
}
static void choose(Str path) {
    if(!isExe(path)) {warn(TR(choose_exe));return;}
    U attr=GetFileAttributesW(path);
    if(attr==0xffffffff || (attr&16)) {
        SET(unverified,path);
        ask(3,TR(protected));
        return;
    }
    go(HOME);activatePath(path);flash(TR(app_selected));
}
static void apply(void) {
    GetWindowTextW(entry,input,PATH_CAP);
    W *s=input;
    while(*s==L' ' || *s==L'\t')++s;
    U n=length(s);
    while(n && (s[n-1]==L' ' || s[n-1]==L'\t'))s[--n]=0;
    if(n>1 && s[0]==L'"' && s[n-1]==L'"') {s[n-1]=0;++s;}
    n=ExpandEnvironmentStringsW(s,expanded,PATH_CAP);
    if(!n || n>PATH_CAP || !isExe(expanded) ||
       !((expanded[1]==L':' && (expanded[2]==L'\\' || expanded[2]==L'/')) ||
         (expanded[0]==L'\\' && expanded[1]==L'\\'))) {
        warn(TR(path_help));return;
    }
    n=GetFullPathNameW(expanded,PATH_CAP,chosen,0);
    if(n && n<PATH_CAP)choose(chosen);
    else warn(TR(invalid_path));
}
static int browse(void) {
    OpenFile f={0};
    chosen[0]=0;
    f.size=sizeof(f);f.owner=window;f.instance=instance;
    f.filter=TR(exe_filter);f.filterIndex=1;
    f.file=chosen;f.fileLen=PATH_CAP;f.title=TR(choose_app);
    f.flags=0x1000|0x800|0x8|0x80000|0x4;
    return GetOpenFileNameW(&f);
}

static void menuPath(H menu,U id,Str path,U flags) {
    W label[530],name[260];U n=0;
    formatName(path,name);
    for(U i=0;name[i];++i) {
        if(name[i]==L'&')label[n++]=L'&';
        label[n++]=name[i];
    }
    label[n]=0;
    AppendMenuW(menu,flags,id,label);
}
static U track(H menu,Point p) {
    SetForegroundWindow(window);
    U result=(U)TrackPopupMenu(menu,0x182,p.x,p.y,0,window,0);
    DestroyMenu(menu);
    PostMessageW(window,0,0,0);
    return result;
}
static void trayMenu(void) {
    Point p;
    if(!GetCursorPos(&p))return;
    H menu=CreatePopupMenu();
    if(!menu)return;
    W open[128];SET(open,TR(open));ADD(open,L" ");
    for(U i=0;brand[i];++i) {
        W c[3]={brand[i],brand[i]=='&'?'&':0,0};ADD(open,c);
    }
    AppendMenuW(menu,0,OPEN,open);
    AppendMenuW(menu,0,GEAR,TR(settings));
    if(*target) {
        AppendMenuW(menu,0,PAUSE,enabled?TR(pause_windows):TR(enable_control));
        AppendMenuW(menu,0x800,0,0);
        for(U i=0;i<COUNT(names);++i) if(*history[i])menuPath(menu,RECENT+i,history[i],i?0:8);
    }
    AppendMenuW(menu,0x800,0,0);
    AppendMenuW(menu,0,QUIT,TR(exit));
    U cmd=track(menu,p);
    if(cmd==OPEN || cmd==GEAR){go(cmd==GEAR?PREFS:HOME);showSettings();}
    if(cmd==PAUSE)toggle(!enabled);
    if(cmd==QUIT)DestroyWindow(window);
    if(cmd>=RECENT && cmd<RECENT+COUNT(names)) {
        SET(chosen,history[cmd-RECENT]);
        activatePath(chosen);showPopup();
    }
}
static void adjust(int direction,int fromKey) {
    pendingVolume=-1;
    if(!*target || (fromKey && !enabled))return;
    Change change=collectSteps(direction,fromKey);
    status=scan(target,0,&change);
    refresh();
    if(fromKey)showPopup();
}

#include "order.h"
#include "drawing.h"
#include "images.h"
#include "personal.h"
#include "views.h"
#include "events.h"
#ifndef DM_CONSOLE
static int run(void) {
    loadLanguage();
    instance=GetModuleHandleW(0);
    H singleton=CreateMutexW(0,0,L"Local\\DialMix.Application.3421");
    if(singleton && GetLastError()==183) {
        H prev=FindWindowW(windowClass,0);
        if(prev) {PostMessageW(prev,ONOPEN,0,0);SetForegroundWindow(prev);}
        CloseHandle(singleton);return 0;
    }
    if(CoInitializeEx(0,2)<0) {warn(TR(audio_init));return 1;}
    loadSettings();
    H dc=GetDC(0);
    if(dc) {
        U d=GetDeviceCaps(dc,88);
        if(d>=96 && d<=768)dpi=d;
        ReleaseDC(0,dc);
    }

    GpOptions opt={1,0,0,1};
    if(GdiplusStartup(&gdip,&opt,0)) {warn(TR(gdi_init));return 1;}
    loadKeys();
    dark=readNumber(L"Dark",0)!=0;
    loginOn=startsAtLogin();
    themeState=readStyle();
    icon=LoadImageW(instance,RESOURCE(101),1,px(32),px(32),0x8000);
    smallIcon=LoadImageW(instance,RESOURCE(101),1,px(16),px(16),0x8000);
    WndClass c={sizeof(c),0,proc,0,0,instance,icon,LoadCursorW(0,RESOURCE(32512)),0,0,windowClass,smallIcon};
    if(!RegisterClassExW(&c)) {warn(TR(window_register));return 1;}
    window=CreateWindowExW(0x000c0000,windowClass,title,0x82080000,0,0,1,1,0,0,instance,0);
    c.name=L"DialMix.Overlay.3421";
    if(!RegisterClassExW(&c)) {warn(TR(window_register));return 1;}
    popup=CreateWindowExW(0x080800a8,c.name,L"",0x80000000,0,0,1,1,0,0,instance,0);
    if(!window || !popup) {warn(TR(window_create));return 1;}
    entry=CreateWindowExW(0,L"EDIT",target,0x40010080,0,0,1,1,window,(H)(P)EDIT,instance,0);
    if(!entry) {warn(TR(field_create));return 1;}
    SendMessageW(entry,0xc5,PATH_CAP-1,0);
    SendMessageW(entry,0x1501,0,(S)TR(path_example));
    defaultLarge=icon;defaultSmall=smallIcon;
    reuseAudio=1;loadOrder();initImages();loadLook();updateBrand();
    layout(1);
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    H listener=FindWindowExW(MSG_ONLY,0,serviceClass,0);
    if(!listener)listener=FindWindowExW(MSG_ONLY,0,tuiClass,0);
    if(listener)SendMessageW(listener,ONCONFIG,1,0);
    ready=1;
    updateDirty();
    toggle(*target && readNumber(L"Enabled",1));
    addTray();
    focusHook=SetWinEventHook(3,3,0,foregroundChanged,0,0,2);
    if(!focusHook)SetTimer(window,CHECKFOCUS,450,0);
    trackFocus(GetForegroundWindow());
    pollMixer();
    if(!backgroundArg() || !inTray || !*target || hookError)openMain(0);
    Msg m;
    while(GetMessageW(&m,0,0,0)>0) {
        if(handleKey(&m))continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if(!quitting)DestroyWindow(window);
    finishTransition();closeImages();freeIcons();freeFonts();freeOrder();closeAudio();
    if(editBrush)DeleteObject(editBrush);
    GdiplusShutdown(gdip);
    CoUninitialize();
    if(singleton)CloseHandle(singleton);
    return 0;
}
#ifdef _MSC_VER
int WinMain(H inst,H prev,char *line,int show) {
    (void)inst;(void)prev;(void)line;(void)show;
    return run();
}
#else
void Start(void) {ExitProcess((U)run());}
#endif

#endif
