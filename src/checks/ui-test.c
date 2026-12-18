#ifdef CLI_TEST
#define DM_CONSOLE
#endif
#define MS_ABI_TEST
#include "../tests.c"
#ifdef CLI_TEST
#include "../console.c"
#else
#include "../DialMix.c"
#endif
extern __attribute__((sysv_abi)) H malloc(P);
extern __attribute__((sysv_abi)) void free(H);
static int allocations;
H HeapAlloc(H heap,U flags,P bytes){H p=malloc(bytes);if(p)++allocations;return p;}
int HeapFree(H heap,U flags,H ptr){if(ptr)--allocations;free(ptr);return 1;}
static Binding records[MAX_KEYS];
static Path field;
static int oldVersion,iconCount,iconReads,usingTestCSS;
static Str styleFile=L"C:\\Music\\style.css";
static Str darkFile=L"C:\\Music\\dark.css";
static const char goodTheme[]=".window { width: 608px; color:#FEDCBA; } .popup { opacity:0.72 }";
static const char brokenTheme[]=".window{ width: 664px;";
U GetModuleFileNameW(H h,W *out,U n) {
    copyText(out,n,L"C:\\Music\\DialMix.exe");return length(out);
}
H CreateFileW(Str f,U access,U share,H attr,U disposition,U flags,H tm) {
    if(!samePath(f,dark?darkFile:styleFile))++failed;
    if(!usingTestCSS)return (H)(S)-1;
    ++handles;return (H)99;
}
int ReadFile(H f,H buf,U cap,U *n,H overlapped) {
    if(f!=(H)99)++failed;
    const char *s=usingTestCSS==1?goodTheme:brokenTheme;
    *n=0;
    for(;*s && *n<cap;++*n) ((char*)buf)[*n]=*s++;
    return 1;
}
U ExtractIconExW(Str path,int idx,H *out,H *sm,U num) {
    if(!usingTestCSS)return 0;
    ++iconReads;
    if(!samePath(path,PLAYER))return 0;
    ++iconCount;*out=(H)123;return 1;
}
int DestroyIcon(H h) {if(h==(H)3)return 1;if(h!=(H)123)++failed;--iconCount;return 1;}

static Msg queue[40];
static int count,hooks,visible=1;
static U saved=0;
int GetWindowTextW(H h,W *buf,int n) {if(h!=entry)++failed;copyText(buf,n,field);return length(buf);}
int SetWindowTextW(H h,Str text) {if(h==entry) {SET(field,text);updateDirty();}return 1;}
static int nwin,painted,iconMode;
static Path virtualFiles[10];
static int fileIndex(Str f) {
    for(int i=0;i<10;++i)if(*virtualFiles[i] && samePath(virtualFiles[i],f))return i;
    return -1;
}
static void putFile(Str f) {
    if(fileIndex(f)>=0)return;
    for(int i=0;i<10;++i)if(!*virtualFiles[i]){SET(virtualFiles[i],f);return;}
    ++failed;
}
int DeleteFileW(Str f) {
    int pos=fileIndex(f);if(pos<0)return 0;
    virtualFiles[pos][0]=0;return 1;
}
int MoveFileExW(Str srcp,Str dst,U flags) {
    if(!DeleteFileW(srcp))return 0;
    putFile(dst);return 1;
}
int GdipLoadImageFromFile(Str file,H *out) {
    if(!iconMode || fileIndex(file)<0 || extension(file,L".bad"))return 1;
    *out=(H)444;return 0;
}
int GdipCreateBitmapFromScan0(int w,int h,int stride,int fmt,BYTE *src,H *out){
    if(!iconMode)return 1;
    *out=(H)445;return 0;
}
int GdipGetImageGraphicsContext(H image,H *out){*out=(H)447;return 0;}
int GdipGetImageWidth(H image,U *v){*v=image==(H)444?120:512;return 0;}
int GdipGetImageHeight(H image,U *v){*v=image==(H)444?60:512;return 0;}
int GdipDrawImageRectI(H g,H image,int x,int y,int w,int h) {
    if(image==(H)444 && (w!=h*2 || x || y!=w/4))++failed;
    return 0;
}
int GdipSaveImageToFile(H image,Str file,const Guid *guid,H args) {
    if(image!=(H)445 || !guid || guid->a!=pngEncoder.a)++failed;
    putFile(file);return 0;
}
int GdipCreateHICONFromBitmap(H image,H *out){*out=(H)3;return 0;}
int GetOpenFileNameW(OpenFile *f){
    if(!iconMode)return 0;
    copyText(f->file,f->fileLen,iconMode==2?L"C:\\src.bad":L"C:\\src.png");
    putFile(f->file);return 1;
}
WORD RegisterClassExW(const WndClass *c){return c->proc==proc;}
H CreateMutexW(H a,int b,Str c){++handles;return (H)15;}
H CreateWindowExW(U ex,Str cls,Str name,U style,int x,int y,int w,int h,H parent,H menu,H app,H param) {
    if(nwin<2 && !(ex&0x80000))++failed;
    if(nwin==2)SET(field,name);
    return (H)(P)++nwin;
}
int DestroyWindow(H h){if(h==window)proc(h,2,0,0);return 1;}
H GetForegroundWindow(void){return 0;}
static U bitmapData[3][1100*1100];
H CreateDIBSection(H dc,const DIB *info,U flags,H *ptr,H sec,U off) {
    if(!nwin || info->h>=0 || info->w>1100 || info->h< -1100)return 0;
    *ptr=bitmapData[info->w==256?1:0];return (H)33;
}
int UpdateLayeredWindow(H win,H hd,const Point *pt,const Point *size,H dc,const Point *origin,U key,const Blend *mode,U flags) {
    if(flags!=2 || mode->format!=1 || !dc || size->x<1 || size->y<1)++failed;
    if(win==window)painted|=1;
    if(win==popup)painted|=2;
    return 1;
}
int GetMessageW(Msg *m,H h,U first,U last){
    if(!ready || !enabled || !inTray || window==popup || !visible || !entry || !samePath(target,PLAYER))++failed;
    proc(window,15,0,0);proc(popup,15,0,0);
    Rect area={0,0,720,720};
    proc(window,0x2e0,144,(S)&area);
    if(frameW!=702 || frameH!=696 || popW!=384 || popH!=105)++failed;
    proc(window,15,0,0);proc(popup,15,0,0);
    proc(window,0x10,0,0);
    if(visible || !enabled)++failed;
    proc(window,ONTRAY,0,0x202);
    if(!visible)++failed;
    return 0;
}
#ifndef CLI_TEST
int boot_test(void){
    init();oldVersion=1;visible=0;
    CHECK(run()==0 && nwin==3 && painted==3);
    CHECK(!enabled && !ready && !hooks && !handles && !refs && !failed);
    return 0;
}
#endif
U GetFileAttributesW(Str p){return isExe(p) || fileIndex(p)>=0?0x80:0xffffffff;}
U GetFullPathNameW(Str p,U n,W *out,W **unused){copyText(out,n,p);return length(out);}
U ExpandEnvironmentStringsW(Str p,W *out,U n) {copyText(out,n,p);return length(out)+1;}
static struct {W name[48];U type,bytes;BYTE data[8192];} regdb[1024];
static int totalReg;
U GetWindowThreadProcessId(H win,U *pid){*pid=(U)(P)win;return 1;}
int RegSetKeyValueW(H k,Str path,Str name,U type,const void *arg,U size) {
    int index=0;
    while(index<totalReg && !samePath(regdb[index].name,name))++index;
    if(index>=1024 || size>8192)return 1;
    if(index==totalReg)++totalReg;
    SET(regdb[index].name,name);
    regdb[index].type=type;regdb[index].bytes=size;
    for(U j=0;j<size;++j)regdb[index].data[j]=((const BYTE*)arg)[j];
    if(k!=HKCU || !samePath(settings,path))++failed;
    if(samePath(name,L"Target"))++saved;
    if(type==3) {
        W buf[32];
        for(U i=0;i<MAX_KEYS;++i) {
            slotName(i,buf);
            if(samePath(buf,name))records[i]=*(Binding*)arg;
        }
    }
    return 0;
}
int PostMessageW(H h,U msg,P wp,S lp) {
    if((msg==ONTURN || msg==ONPAIR) && count<40) {queue[count++]=(Msg){h,msg,wp,lp};}
    return 1;
}
int PeekMessageW(Msg *m,H h,U lo,U hi,U action) {
    if(!action || !count)return 0;
    *m=queue[0];
    for(int i=1;i<count;i++)queue[i-1]=queue[i];
    --count;return 1;
}
S CallNextHookEx(H h,int code,P wp,S lp) {return 5678;}
H CreateThread(H a,P b,U (*fn)(H),H arg,U flags,U* tid) {
    ++hooks;++handles;installed=1;*tid=123;
    return (H)(P)20;
}
H CreateEventW(H a,int b,int c,Str s) {++handles;return (H)(P)11;}
int PostThreadMessageW(U tid,U message,P wp,S lp) {
    if(tid!=123 || message!=0x12)++failed;
    --hooks;return 1;
}
int ShowWindow(H hwnd,int visibleCode){if(hwnd==window)visible=!!visibleCode;return 1;}
int IsWindowVisible(H h){return visible;}
int MessageBoxW(H h,Str text,Str cap,U mode){++failed;return 0;}

static unsigned keyDown;
static U currently[SLOTS+1];
static int cliBusy;
short GetAsyncKeyState(int k){return k==(int)keyDown?(short)0x8000:0;}
int RegisterHotKey(H h,int id,U flags,U key){
    if(id<KEY_BASE || id>KEY_BASE+SLOTS || currently[id-KEY_BASE] || !(flags&0x4000))++failed;
    if(cliBusy)return 0;
    currently[id-KEY_BASE]=key | ((flags&15)<<16);
    return 1;
}
int UnregisterHotKey(H h,int id) {
    if(!currently[id-KEY_BASE])++failed;
    currently[id-KEY_BASE]=0;return 1;
}
U CharUpperBuffW(W *name,U n) {
    for(U i=0;i<n;++i)if(name[i]>='a' && name[i]<='z')name[i]-=32;
    return n;
}
WORD GetUserDefaultUILanguage(void){return 0x409;}
WORD SetThreadUILanguage(WORD n){return n;}
int RegOpenKeyExW(H k,Str key,U flags,U mask,H *out){
    if(oldVersion && samePath(key,settings)){*out=(H)(P)1;return 0;}
    return 2;
}
int RegGetValueW(H h,Str key,Str name,U type,U *ty,H out,U *n){
    if(oldVersion) {
        if(samePath(name,L"Target")){copyText(out,*n/2,PLAYER);*n=(length(PLAYER)+1)*2;return 0;}
        if(samePath(name,L"Step")){*(U*)out=7;return 0;}
        if(samePath(name,L"OSD")){*(U*)out=0;return 0;}
    }
    for(int i=0;i<totalReg;++i)if(samePath(name,regdb[i].name)) {
        if(*n<regdb[i].bytes)return 1;
        *n=regdb[i].bytes;
        for(U j=0;j<*n;++j)((BYTE*)out)[j]=regdb[i].data[j];
        return 0;
    }
    if(type==8) {
        for(U i=0;i<MAX_KEYS;++i) {
            W buf[32];slotName(i,buf);
            if(samePath(buf,name) && records[i].chord) {
                Binding *b=out;*b=records[i];*n=4+(length(b->path)+1)*2;return 0;
            }
        }
    }
    return 2;
}
static int inspectMenu,menuMask;
int GetCursorPos(Point *pos){pos->x=60;pos->y=15;return inspectMenu;}
int AppendMenuW(H h,U flags,P id,Str text){
    if(inspectMenu && text){
        if(id==GEAR && samePath(text,language==LANG_EN?L"Settings":L"Настройки"))menuMask|=1;
        if(id==QUIT && samePath(text,TR(exit)))menuMask|=2;
        if(id==PAUSE && samePath(text,enabled?TR(pause_windows):TR(enable_control)))menuMask|=4;
    }
    return 1;
}
#ifdef CLI_TEST
int GetConsoleScreenBufferInfo(H h,ConsoleInfo *info){
    *info=(ConsoleInfo){0};info->bottom=24;info->right=99;return 1;
}
static int containsText(Str s,Str sub){
    for(;*s;++s){
        int i=0;
        while(sub[i] && sub[i]==s[i])++i;
        if(!sub[i])return 1;
    }
    return 0;
}
#define CMD(n,...) dispatch(n,(W*[]){L"dialmix",__VA_ARGS__})
int boot_test(void){return 0;}
int ui_test(void) {
    init();reloadConsole();
    CHECK(defaultLanguage(0x419,0)==LANG_RU && defaultLanguage(0x407,0)==LANG_EN && defaultLanguage(0x409,1)==LANG_RU);
    oldVersion=1;loadLanguage();CHECK(language==LANG_RU);oldVersion=0;
    loadLanguage();CHECK(language==LANG_EN);
    CHECK(CMD(3,L"language",L"ru")==0 && language==LANG_RU);
    CHECK(CMD(3,L"language",L"fr")==2 && language==LANG_RU);
    W n[64];formatCount(n,COUNT(n),22);CHECK(samePath(n,L"22 приложения"));
    CHECK(countForm(12)==2 && countForm(1)==0 && countForm(21)==0 && countForm(114)==2);
    W *tmp[]={L"dialmix",L"--lang",L"en",L"language"};
    CHECK(runCli(4,tmp)==0 && language==LANG_EN && temporaryLanguage);
    formatCount(n,COUNT(n),2);CHECK(samePath(n,L"2 apps"));
    temporaryLanguage=0;loadLanguage();CHECK(language==LANG_RU);
    CHECK(CMD(2,L"list")==0 && appCount==3);
    CHECK(CMD(3,L"select",L"player")==3);
    CHECK(CMD(3,L"select",PLAYER)==0 && samePath(target,PLAYER));
    CHECK(CMD(3,L"volume",L"50")==0 && data[4].level==50 && data[6].level==50);
    CHECK(CMD(3,L"volume",L"+5")==0 && data[0].level==55 && data[3].level==50);
    CHECK(CMD(3,L"volume",L"-5")==0 && data[4].level==50);
    CHECK(CMD(3,L"volume",L"101")==2);
    CHECK(CMD(2,L"mute")==0 && muted[0] && muted[4] && !muted[3]);
    CHECK(CMD(2,L"toggle-mute")==0 && !muted[4]);
    CHECK(CMD(2,L"unmute")==0 && !muted[6]);
    CHECK(CMD(2,L"pause")==0 && paused());
    CHECK(CMD(2,L"pause")==0 && !paused());
    CHECK(CMD(3,L"step",L"6")==0 && step==6);
    CHECK(CMD(3,L"order",L"manual")==0 && manual);
    CHECK(CMD(4,L"move",L"Browser",L"1")==0);
    pollMixer();CHECK(matchRow(L"Browser")==0);
    CHECK(CMD(4,L"bind",L"pause",L"Ctrl+P")==0);reloadConsole();
    CHECK(links[PAUSE_ID].chord!=0 && CMD(4,L"bind",L"Browser",L"Ctrl+P")==5);
    CHECK(CMD(3,L"unbind",L"pause")==0);
    CHECK(CMD(3,L"select",L"@1")==0);
    CHECK(CMD(2,L"reset")==0 && step==2 && !manual && !links[PAUSE_ID].chord);
    CHECK(CMD(2,L"unknown")==2);
    offline=1;CHECK(CMD(2,L"status")==4);offline=0;pollMixer();
    CHECK(CMD(4,L"volume",L"30",L"bad")==2);
    InputEvent ev={0};ev.type=1;ev.key.down=1;viewRows=2;watch=1;owner=1;
    ev.key.ch='S';inputEvent(ev);CHECK(mode==1);
    drawTui();CHECK(containsText(last,L"Язык"));
    ev.key.ch='L';inputEvent(ev);CHECK(language==LANG_EN);drawTui();
    CHECK(containsText(last,L"Language") && !containsText(last,L"Язык"));
    inputEvent(ev);CHECK(language==LANG_RU);viewRows=2;
    ev.key.ch='A';inputEvent(ev);CHECK(manual);
    ev.key.ch='B';inputEvent(ev);CHECK(editMode==2);
    ev.key.ch='F';inputEvent(ev);ev.key.ch='8';inputEvent(ev);
    ev.key.vk=13;ev.key.ch=13;inputEvent(ev);CHECK(!editMode && links[PAUSE_ID].chord==0x77);
    ev.key.vk=0;ev.key.ch='S';inputEvent(ev);CHECK(!mode);
    ev.key.ch='N';inputEvent(ev);CHECK(editMode==1);
    ev.key.ch='3';inputEvent(ev);ev.key.vk=13;ev.key.ch=13;inputEvent(ev);CHECK(selected==2);
    ev.key.vk=0;ev.key.ch='P';inputEvent(ev);CHECK(paused());
    inputEvent(ev);CHECK(!paused());
    yieldControls();CHECK(!hooks);
    freeOrder();CHECK(!allocations && !refs && !handles && !failed);
    return 0;
}
#else
int ui_test(void) {
    init();window=(H)1;popup=(H)2;entry=(H)3;resetStyle();frameW=WIN_W;frameH=WIN_H;popW=POP_W;popH=POP_H;ready=1;inTray=1;
    SetWindowTextW(entry,L"  \"C:\\Music\\player.exe\" ");
    CHECK(!samePath(selection,target) && !enabled && !hooks);
    action(APPLY);
    CHECK(enabled && hooks==1 && saved==1 && samePath(target,PLAYER) && status.level==99 && samePath(selection,target));
    for(U k=0;k<256;++k)
        if(k!=0xae && k!=0xaf) CHECK(onVolume(0,0x100,(S)&k)==5678);
    U down=0xae,up=0xaf;
    CHECK(onVolume(-1,0x100,(S)&down)==5678);
    CHECK(onVolume(0,0x100,(S)&down)==1 && onVolume(0,0x101,(S)&down)==1);
    CHECK(onVolume(0,0x104,(S)&down)==1 && onVolume(0,0x105,(S)&down)==1);
    CHECK(count==2);
    Msg first;
    PeekMessageW(&first,window,ONTURN,ONTURN,1);
    proc(window,first.msg,first.wp,first.lp);
    CHECK(status.level==95 && count==0 && data[3].writes==0);
    action(PAUSE);
    CHECK(!enabled && !hooks);
    proc(window,first.msg,first.wp,first.lp);
    CHECK(status.level==95);
    action(PAUSE);
    CHECK(enabled && hooks==1);
    choose(BROWSER);
    CHECK(status.level==90 && samePath(history[1],PLAYER) && saved==2 && hooks==1);
    action(LESS);
    CHECK(status.level==88 && data[4].level==95);
    proc(window,0x10,0,0);CHECK(!visible && hooks==1);
    onVolume(0,0x100,(S)&up);
    PeekMessageW(&first,window,ONTURN,ONTURN,1);
    proc(window,first.msg,first.wp,first.lp);
    CHECK(status.level==90 && !visible);
    choose(L"D:\\Audio\\Closed.exe");
    CHECK(status.level==-1 && !status.matched);
    CHECK(onVolume(0,0x100,(S)&down)==1);
    PeekMessageW(&first,window,ONTURN,ONTURN,1);
    proc(window,first.msg,first.wp,first.lp);
    CHECK(status.level==-1 && data[4].level==95 && data[5].level==90);
    choose(PLAYER);CHECK(samePath(history[2],BROWSER) && saved==4);
    W name[260];formatName(PLAYER,name);CHECK(*name=='P' && length(name)==6);
    CHECK(chordFor(0x77,0)==0x77 && chordFor(0x11,49)==0x1131 && chordFor(49,17)==0x1131);
    CHECK(!chordFor(0x7b,0) && !chordFor(18,17) && !chordFor(27,65) && !chordFor(0xaf,0));
    CHECK(conflicts(0x4142,0x41) && conflicts(0x42,0x4142) && !conflicts(0x1131,0x31));
    showSettings();action(GEAR);CHECK(page==PREFS);
    dragStep(0);CHECK(step==1);
    for(int i=1;i<=10;++i) {dragStep(47+374*(i-1)/9);CHECK(step==(U)i);}
    action(KEYS);CHECK(page==SHORTCUTS);
    action(NEWKEY);CHECK(page==RECORD && editing==0 && !captured);
    recordKey(0x77,1,0);recordKey(0x77,0,0);
    CHECK(captured==0x77);action(APPLY);
    CHECK(registered[0]==1 && currently[0]==0x77 && samePath(links[0].path,PLAYER));
    beginRecord(BROWSER,-1);recordKey(17,1,0);recordKey('1',1,0);recordKey('1',0,0);recordKey(17,0,0);
    CHECK(captured==0x1131);action(APPLY);
    CHECK(registered[1]==1 && currently[1]==0x20031);
    beginRecord(OTHER,-1);recordKey(0x77,1,0);recordKey(0x77,0,0);action(APPLY);
    CHECK(page==RECORD && captureError && linkCount()==2);
    cliBusy=1;recordKey(0x75,1,0);recordKey(0x75,0,0);action(APPLY);
    CHECK(page==RECORD && captureError && linkCount()==2);cliBusy=0;
    recordKey('A',1,0);recordKey('B',1,0);recordKey('A',0,0);recordKey('B',0,0);
    CHECK(captured==0x4142);action(APPLY);CHECK(registered[2]==2);
    CHECK(linkCount()==3 && !ignoreHotkeys);
    proc(window,0x312,KEY_BASE+1,0x310002);CHECK(samePath(target,BROWSER));
    proc(window,0x312,KEY_BASE,0x770000);CHECK(samePath(target,PLAYER));
    keyDown='A';U k='B';
    CHECK(onVolume(0,0x100,(S)&k)==1 && onVolume(0,0x100,(S)&k)==1 && count==1);
    CHECK(onVolume(0,0x101,(S)&k)==1);
    PeekMessageW(&first,window,ONPAIR,ONPAIR,1);proc(window,first.msg,first.wp,first.lp);
    CHECK(samePath(target,OTHER));
    keyDown=0;
    action(PAUSE);CHECK(!enabled && !currently[0] && !currently[1] && !readPair(2));
    proc(window,0x312,KEY_BASE+1,0x310002);CHECK(samePath(target,OTHER));
    action(PAUSE);action(PENCIL);CHECK(typing && !currently[0]);back();CHECK(!typing && currently[0]);
    action(KEYS);action(REMOVE+2);CHECK(!readPair(2) && linkCount()==2);
    links[0].chord=0;links[1].chord=0;loadKeys();CHECK(links[0].chord==0x77 && links[1].chord==0x1131 && linkCount()==2);
    action(MIXER);CHECK(page==MIXLIST && appCount==3);
    action(AUDIO+2);CHECK(page==RECORD && samePath(bindPath,BROWSER));
    back();back();CHECK(page==HOME);
    action(MIXER);action(AUDIO+2);CHECK(page==HOME && samePath(selection,BROWSER));
    CHECK(samePath(target,BROWSER));
    char custom[]="/* themes */.window {width: 550px; height: 375px;opacity:.65;color:#abc;}.popup {width:333px; opacity:75%;border-radius:8px;}.button:hover{background-color:#112233}.slider{--thumb-size:33px;--end:#123;}";
    resetStyle();CHECK(parseStyle(custom)==1 && ui.w==550 && ui.h==375 && ui.opacity==65 && ui.text==0xaabbcc);
    CHECK(ui.pw==333 && ui.po==75 && ui.pr==8 && ui.hover==0x112233 && ui.thumbD==33 && ui.end==0x112233);
    char weird[]=".window{width:0px;opacity:0;height:9999px;bogus:none;}";
    CHECK(parseStyle(weird)==2 && ui.w==352 && ui.opacity==40 && ui.h==920);
    char bad[]=".window{width:600px;/*err";
    CHECK(parseStyle(bad)==0);
    resetStyle();CHECK(ui.w==468 && ui.h==464 && ui.pw==256 && ui.ph==70 && ui.po==88);
    setBasis(0);paintMain();CHECK(hitAt(373,30)==GEAR && hitAt(328,34)==KEYS && hitAt(167,405)!=APPLY && hitAt(403,281)==PENCIL);
    proc(window,0x201,0,373+30*65536);proc(window,0x202,0,373+30*65536);CHECK(page==PREFS);
    paintMain();CHECK(hitAt(56,100)==GENERAL_PAGE && hitAt(405,185)==LOOK_PAGE && hitAt(401,422)==KEYS);
    action(GENERAL_PAGE);paintMain();CHECK(hitAt(56,130)==STEP && hitAt(405,201)==OSD);
    CHECK(hitAt(363,324)==LANGUAGE_FIRST+LANG_EN);
    inspectMenu=1;
    for(int lang=0;lang<LANG_COUNT;++lang){
        useLanguage(lang);menuMask=0;trayMenu();CHECK(menuMask==7);
        for(int scale=96;scale<=192;scale+=48){
            dpi=(U)scale;
            int ww[]={352,468,800},hh[]={348,464,680};
            for(int j=0;j<3;++j){
                frameW=px(ww[j]);frameH=px(hh[j]);setBasis(0);paintMain();
                CHECK(hitAt(254,324)==LANGUAGE_FIRST && hitAt(363,324)==LANGUAGE_FIRST+LANG_EN);
                CHECK(hitAt(56,130)==STEP && hitAt(405,201)==OSD && hitAt(327,420)==HAND_MODE);
                for(int i=0;i<hitCount;++i){
                    Hit *r=hits+i;
                    CHECK(sx(r->x)>=0 && sy(r->y)>=0 && sx(r->x+r->w)<=frameW && sy(r->y+r->h)<=frameH);
                }
            }
        }
    }
    useLanguage(LANG_RU);inspectMenu=0;dpi=96;frameW=WIN_W;frameH=WIN_H;setBasis(0);paintMain();
    int priorStep=step;W priorTarget[COUNT(target)];SET(priorTarget,target);
    action(LANGUAGE_FIRST+LANG_EN);paintMain();
    CHECK(language==LANG_EN && samePath(TR(general),L"General") && step==priorStep && samePath(priorTarget,target));
    useLanguage(LANG_RU);question=TR(settings);proc(window,ONLANGUAGE,0,0);
    CHECK(language==LANG_EN && question==TR(settings));question=0;
    action(LANGUAGE_FIRST+LANG_RU);paintMain();
    CHECK(samePath(TR(general),L"Основные") && step==priorStep && samePath(priorTarget,target));
    proc(window,0x201,0,47+135*65536);CHECK(step==1);
    proc(window,0x200,0,421+135*65536);CHECK(step==10);
    proc(window,0x202,0,421+135*65536);CHECK(!pressed);
    action(BACK);CHECK(page==PREFS);action(BACK);paintMain();CHECK(page==HOME);
    action(MIXER);paintMain();CHECK(hitAt(103,97)>=AUDIO);
    action(BACK);action(KEYS);paintMain();CHECK(hitAt(361,99)==MIXER && hitAt(407,230)==REMOVE);
    action(NEWKEY);paintMain();CHECK(page==RECORD);
    Msg keyMsg={window,0x100,0x77,0};
    CHECK(handleKey(&keyMsg) && held==0x77);
    keyMsg.msg=0x101;CHECK(handleKey(&keyMsg) && captured==0x77);
    keyMsg.msg=0x100;keyMsg.wp=27;CHECK(handleKey(&keyMsg) && page==SHORTCUTS && !ignoreHotkeys);
    action(BACK);paintMain();setBasis(1);paintPopup();setBasis(0);
    action(KEYS);action(PAUSE_KEY);recordKey(0x77,1,0);recordKey(0x77,0,0);action(APPLY);
    CHECK(page==RECORD && captureError);
    recordKey(0x76,1,0);recordKey(0x76,0,0);action(APPLY);
    CHECK(page==SHORTCUTS && links[PAUSE_ID].chord==0x76);
    proc(window,0x312,KEY_BASE+PAUSE_ID,0x760000);CHECK(!enabled && registered[PAUSE_ID]==1);
    proc(window,0x312,KEY_BASE+PAUSE_ID,0x760000);CHECK(enabled);
    loadKeys();CHECK(links[PAUSE_ID].chord==0x76);
    action(CLEAR_PAUSE);CHECK(!links[PAUSE_ID].chord);back();
    openLibrary();paintMain();CHECK(hitAt(318,34)==RESET_ICONS);
    action(RESET_ICONS);paintMain();CHECK(hitAt(38,33)==0 && hitAt(421,30)==CANCEL_RESET);
    action(CANCEL_RESET);CHECK(page==LIBRARY);back();back();
    CHECK(!failed);
    choose(PLAYER);CHECK(page==HOME && !typing && samePath(target,PLAYER));
    setBasis(0);paintMain();
    int otherVol=data[3].level,browserVol=data[5].level;
    proc(window,0x201,0,234+184*65536);CHECK(status.level==50 && pressed==TRACK);
    proc(window,0x200,0,396+184*65536);proc(window,0x113,LIVE,0);
    CHECK(status.level==100 && data[4].level==100);
    proc(window,0x202,0,72+184*65536);
    CHECK(status.level==0 && !pressed && pendingVolume<0);
    dragLevel(234,1);
    action(SILENCE);CHECK(status.muted && status.level==50 && muted[0] && muted[4] && muted[6]);
    action(SILENCE);CHECK(!status.muted && status.level==50 && !muted[0] && !muted[4] && !muted[6]);
    hover=TRACK;proc(window,0x20a,120u<<16,0);CHECK(status.level==60);
    data[4].level=22;proc(window,0x113,POLL,0);
    CHECK(status.level==22 && otherVol==data[3].level && browserVol==data[5].level);
    for(int i=0;i<30;++i)animate();
    CHECK(displayed==22);
    action(GEAR);action(GENERAL_PAGE);CHECK(page==GENERAL);
    action(AUTO_MODE);pollMixer();
    CHECK(appCount==3 && !manual && samePath(target,PLAYER));
    trackFocus((H)106);CHECK(mixIds[0]==2);
    trackFocus(window);CHECK(mixIds[0]==2);
    trackFocus((H)104);CHECK(mixIds[0]==1 && mixIds[1]==2);
    trackFocus((H)101);CHECK(mixIds[0]==0 && mixIds[1]==1 && mixIds[2]==2);
    trackFocus((H)106);CHECK(mixIds[0]==2 && mixIds[1]==0 && mixIds[2]==1);
    CHECK(!rememberFocus(L"C:\\not-in-list.exe") && mixIds[0]==2);
    action(HAND_MODE);CHECK(manual && mixIds[0]==0 && mixIds[1]==1);
    back();back();action(MIXER);paintMain();
    CHECK(hitAt(320,25)==0 && hitAt(409,99)==GRIP);
    paintMain();CHECK(hitAt(48,102)==INDEX);
    proc(window,0x201,0,410+105*65536);CHECK(drag==0);
    proc(window,0x200,0,410+212*65536);CHECK(dropAt==2);
    proc(window,0x202,0,410+212*65536);CHECK(mixIds[2]==0 && mixIds[0]==1 && drag==-1);
    for(int i=0;i<30;++i)animate();
    action(INDEX+2);CHECK(typing && fieldText[0]=='3');
    Msg fieldMsg={entry,0x100,13,0};
    SetWindowTextW(entry,L"0");handleKey(&fieldMsg);CHECK(!typing && mixIds[2]==0);action(INDEX+2);
    SetWindowTextW(entry,L"4");handleKey(&fieldMsg);CHECK(!typing && mixIds[2]==0);action(INDEX+2);
    SetWindowTextW(entry,L"1.2");handleKey(&fieldMsg);CHECK(!typing && mixIds[2]==0);action(INDEX+2);
    SetWindowTextW(entry,L"-1");handleKey(&fieldMsg);CHECK(!typing && mixIds[2]==0);action(INDEX+2);
    SetWindowTextW(entry,L"1");back();CHECK(!typing && mixIds[2]==0);
    action(INDEX+2);SetWindowTextW(entry,L"1");proc(window,0x201,0,13+300*65536);
    CHECK(!typing && mixIds[0]==0 && mixIds[1]==1);
    for(int i=0;i<30;++i)animate();
    moveRow(2,0,0);CHECK(mixIds[0]==2 && mixIds[1]==0);
    trackFocus((H)104);CHECK(mixIds[0]==2 && recentOrder[0]==(U)rowId[1]);
    data[4].state=data[0].state=data[6].state=2;pollMixer();
    CHECK(appCount==2 && samePath(apps[mixIds[0]].path,BROWSER));
    data[0].state=0;data[4].state=data[6].state=1;pollMixer();
    CHECK(appCount==3 && mixIds[1]==0 && samePath(target,PLAYER));
    back();action(GEAR);action(GENERAL_PAGE);action(AUTO_MODE);
    CHECK(mixIds[0]==1);
    action(HAND_MODE);CHECK(mixIds[0]==2 && mixIds[1]==0 && mixIds[2]==1);
    manual=0;catalogSize=0;loadOrder();orderRows();CHECK(manual && mixIds[0]==2 && recentOrder[0]==(U)rowId[1]);
    action(RESET_ORDER);CHECK(mixIds[0]==0);
    back();action(LIB_PAGE);paintMain();CHECK(libCount>=3 && page==LIBRARY);
    action(SEARCH);SetWindowTextW(entry,L"Brows");CHECK(libCount==1);
    endField(1);action(PICK+libIds[0]);paintMain();CHECK(page==PICTURE && samePath(catalog[pictureId],BROWSER));
    back();action(RESET_ICONS);CHECK(page==CONFIRM);back();back();
    resetStyle();loadLook();action(LOOK_PAGE);paintMain();CHECK(page==LOOK && ui.w==468);
    CHECK(hitAt(355,144)==RELOAD && hitAt(60,283)==SHAPE_OPT && hitAt(60,348)==APP_OPT);
    action(APP_OPT+2);slideShape(APP_SLIDE,325);CHECK(draftApps==130 && draftShape==0);
    action(SHAPE_OPT+1);CHECK(draftShape==1 && draftApps==130);
    action(CAPTION);SetWindowTextW(entry,L"My volume");endField(1);
    CHECK(samePath(draftName,L"My volume") && samePath(brand,title));
    action(WIDTH);SetWindowTextW(entry,L"600");endField(1);CHECK(ui.w==600);
    action(HEIGHT);SetWindowTextW(entry,L"999");CHECK(!endField(1));back();CHECK(ui.h==464);
    action(CORNER+4);dragRadius(337);CHECK(ui.r==50 && ui.pr==22);
    action(POP_SIZE);action(CORNER);CHECK(ui.pr==0 && ui.r==50);
    action(HEIGHT);SetWindowTextW(entry,L"98");endField(1);CHECK(ui.ph==98);
    action(APPLY);CHECK(samePath(brand,L"My volume") && getShape(-1)==130 && getShape(-2)==1);
    resetStyle();SET(brand,title);loadLook();
    CHECK(samePath(brand,L"My volume") && ui.r==50 && ui.w==600 && ui.ph==98 && ui.pr==0);
    action(RESET_LOOK);CHECK(ui.r==26 && ui.w==468 && ui.ph==70 && ui.pr==22);
    back();CHECK(ui.r==50 && ui.w==600 && ui.ph==98 && ui.pr==0);
    action(LOOK_PAGE);action(MAIN_SIZE);action(DEFAULT_SIZE);action(RESET_CAPTION);
    action(APPLY);CHECK(samePath(brand,title) && ui.w==468 && ui.r==50);
    back();back();
    static U pixels[4096];
    for(int j=0;j<4096;++j)pixels[j]=0xffffff;
    smoothEdges(pixels,64,64,0);CHECK(pixels[0]==0xffffffff);
    smoothEdges(pixels,64,64,20);CHECK(!pixels[0] && pixels[30]==0xffffffff);
    int partial=0;
    for(int i=0;i<4096;++i) {
        CHECK(pixels[i]==pixels[4095-i]);
        if(pixels[i] && pixels[i]!=0xffffffff)++partial;
    }
    CHECK(partial>40);
    for(int i=0;i<15;++i){W tmp[32];number(tmp,32,i);ADD(tmp,L".exe");addApp(tmp,1);}
    orderRows();go(MIXLIST);paintMain();
    drag=dropAt=0;dragBias=26;dragRow(407);
    for(int i=0;i<8;++i)autoScroll();
    CHECK(listOffset==8 && dropAt==13);stopDrag(1);CHECK(mixIds[13]==0);
    for(U i=0;i<appCount;++i)for(U j=0;j<i;++j)CHECK(mixIds[i]!=mixIds[j]);
    for(int j=0;j<20;++j)animate();
    action(INDEX+13);SetWindowTextW(entry,L"1");CHECK(mixIds[13]==0);
    SetWindowTextW(entry,L"12");CHECK(mixIds[13]==0);
    proc(window,6,0,0);CHECK(mixIds[11]==0 && !typing);
    go(HOME);
    CHECK(!failed);
    SET(iconsDir,L"C:\\Icons\\");
    joinIcon(newFile,L"candidate.png");joinIcon(pendingFile,L"draft.png");joinIcon(logoFile,L"DialMix.png");
    iconMode=1;freeIcons();
    openLibrary();pickPhoto(catalogId(PLAYER,0));action(REPLACE);
    CHECK(preview && photoChange==1 && fileIndex(pendingFile)>=0);
    DeleteFileW(L"C:\\src.png");
    action(APPLY);CHECK(page==LIBRARY && getIcon(PLAYER)->custom && !getIcon(OTHER)->custom);
    freeIcons();loadOrder();CHECK(getIcon(PLAYER)->custom);
    pickPhoto(catalogId(PLAYER,0));iconMode=2;action(REPLACE);
    CHECK(!preview && getIcon(PLAYER)->custom);
    action(RESTORE);CHECK(!getIcon(PLAYER)->custom);
    iconMode=1;pickPhoto(catalogId(PLAYER,0));action(REPLACE);action(APPLY);
    pickPhoto(catalogId(OTHER,0));action(REPLACE);action(APPLY);
    CHECK(getIcon(PLAYER)->custom && getIcon(OTHER)->custom);
    action(RESET_ICONS);action(APPLY);
    CHECK(!getIcon(PLAYER)->custom && !getIcon(OTHER)->custom);
    back();action(LOOK_PAGE);action(REPLACE);action(APPLY);
    CHECK(brandPhoto && fileIndex(logoFile)>=0);
    action(RESET_LOOK);action(APPLY);CHECK(!brandPhoto && fileIndex(logoFile)<0);
    iconMode=0;go(HOME);freeIcons();CHECK(!failed);
    oldVersion=1;loadSettings();CHECK(step==7 && !showOsd && samePath(target,PLAYER));oldVersion=0;
    CHECK(!readStyle() && ui.w==468);
    writeNumber(L"StockLight",1);dark=0;CHECK(readStyle()==3 && ui.w==468);
    writeNumber(L"StockLight",0);
    usingTestCSS=1;CHECK(readStyle()==1 && ui.w==608 && ui.text==0xfedcba && ui.po==72);
    freeIcons();CHECK(getIcon(PLAYER)->raw==(H)123 && getIcon(PLAYER)->raw==(H)123 && iconReads==1);
    CHECK(!getIcon(BROWSER)->raw && !getIcon(BROWSER)->raw && iconReads==2);
    freeIcons();CHECK(!iconCount);
    usingTestCSS=2;dark=1;CHECK(!readStyle() && ui.w==468 && ui.po==88);
    proc(window,2,0,0);
    freeOrder();CHECK(!allocations && !hooks && !handles && !refs && !failed && !enabled && !ready);
    return 0;
}
#endif
#include "stubs.h"
