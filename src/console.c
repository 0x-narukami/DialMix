#define DM_CONSOLE
#ifdef CLI_TEST
#include "DialMix.c"
#else
#include "runtime.h"
#include "order.h"
#endif
static H out,in;
static volatile int done;
static int service,owner,watch,selected,offset,mode,cols,rows,viewRows;
static W screen[32768],last[32768];
static W editText[64];
static Path editTarget;
static int editMode,visibleTop;
static void printTo(H handle,Str s) {
    U n=length(s),written=0,m;
    if(!n)return;
    if(GetConsoleMode(handle,&m)){WriteConsoleW(handle,s,n,&written,0);return;}
    static char bytes[131072];
    int total=WideCharToMultiByte(65001,0,s,(int)n,bytes,sizeof(bytes),0,0);
    if(total>0)WriteFile(handle,bytes,(U)total,&written,0);
}
static int error(int code,Str reason){
    if(watch)notice=reason;
    else {printTo(GetStdHandle((U)-12),reason);printTo(GetStdHandle((U)-12),L"\r\n");}
    return code;
}
static U screenLen;
static void emit(Str s){
    while(*s && screenLen+1<COUNT(screen))screen[screenLen++]=*s++;
    screen[screenLen]=0;
}
static void value(U n){W tmp[16];number(tmp,16,n);emit(tmp);}
static void endLine(void){emit(L"\r\n");}
static void flush(void){printTo(out,screen);screen[0]=0;screenLen=0;}
static int eq(Str a,Str b){return samePath(a,b);}
static H daemonWindow(void){return FindWindowExW(MSG_ONLY,0,serviceClass,0);}
static H listener(void){
    H h=daemonWindow();
    return h?h:FindWindowExW(MSG_ONLY,0,tuiClass,0);
}
static int paused(void){return !readNumber(L"Enabled",1);}
static void reloadConsole(void){
    loadSettings();loadKeys();loadOrder();
    if(owner){
        if(!*target || paused()){
            if(*target && plainPair(links[PAUSE_ID].chord)){start();enabled=0;++epoch;}
            else stop();
        }else if(!start())notice=TR(dial_unavailable);
        syncKeys();
    }
}
static void changed(void){
    H gui=FindWindowW(windowClass,0);
    if(gui)PostMessageW(gui,ONCONFIG,0,0);
    if(owner)reloadConsole();
    else {H h=listener();if(h)PostMessageW(h,ONCONFIG,0,0);}
}
static int selectPath(Str file){
    if(!eq(file,target)){++epoch;remember(file);}
    writeNumber(L"Enabled",1);changed();status=scan(target,0,0);return 0;
}
static int volumeOp(Str cmd,Str arg){
    if(!*target)return error(3,TR(choose_first));
    if(eq(cmd,L"volume")){
        int relative=*arg=='+' || *arg=='-',sign=*arg=='-'?-1:1;
        int n=positive(arg+relative,0,100);
        if(n<0)return error(2,TR(invalid_volume));
        Change c={0,0,100};
        if(relative)addStep(&c,sign*n);else c.low=c.high=n;
        status=scan(target,0,&c);
    }else{
        int next=eq(cmd,L"toggle-mute")?-2:eq(cmd,L"mute");
        status=sessionsFor(target,0,0,next);
    }
    if(!status.devices || status.failed)return error(4,TR(audio_error));
    return status.matched?0:error(3,TR(no_session));
}
static int matchRow(Str query) {
    int result=-1;
    if(*query=='@'){
        int id=positive(query+1,1,CAPACITY);
        if(id<=0)return -1;
        for(U i=0;i<appCount;++i)if(rowId[mixIds[i]]==id-1)return (int)i;
        return -1;
    }
    for(U i=0;i<appCount;++i){
        Str p=apps[mixIds[i]].path;
        W name[260];formatName(p,name);
        if(eq(p,query) || eq(namePart(p),query) || eq(name,query)){
            if(result!=-1)return -2;
            result=(int)i;
        }
    }
    return result;
}
static U vkCode(Str s){
    if(eq(s,L"Ctrl"))return 17;
    if(eq(s,L"Alt"))return 18;
    if(eq(s,L"Shift"))return 16;
    if(eq(s,L"Win"))return 91;
    if(eq(s,L"Space"))return 32;
    if(eq(s,L"Pause"))return 19;
    if(eq(s,L"Tab"))return 9;
    if(*s=='F'||*s=='f'){int f=positive(s+1,1,24);if(f>0)return 111+f;}
    if(*s=='#'){int v=positive(s+1,8,254);if(v>=0)return (U)v;}
    if(length(s)==1){W c=s[0];CharUpperBuffW(&c,1);if((c>='0'&&c<='9')||(c>='A'&&c<='Z'))return c;}
    return 0;
}
static int assign(Str path,Str combo,int remove){
    int id=eq(path,L"pause")?PAUSE_ID:-1;
    U chord=0;
    if(!remove) {
        W text[90];SET(text,combo);W *q=text;
        while(*q && *q!='+')++q;
        U b=0;
        if(*q){*q++=0;b=vkCode(q);if(!b)return error(2,TR(invalid_combo));}
        chord=chordFor(vkCode(text),b);
        if(!chord)return error(2,TR(combo_example));
    }
    if(id<0){
        int empty=-1;
        for(int i=0;i<MAX_KEYS;++i){
            if(!links[i].chord && empty<0)empty=i;
            if(links[i].chord && eq(links[i].path,path))id=i;
        }
        if(id<0 && !remove)id=empty;
    }
    if(id<0)return error(3,TR(no_slot));
    if(chord)for(int i=0;i<SLOTS;++i)if(i!=id && links[i].chord && conflicts(chord,links[i].chord))return error(5,TR(key_taken));
    if(!storeLink(id,remove?L"":path,chord))return error(4,TR(settings_write));
    changed();return 0;
}
static int human;
static void helpLine(Str command,Str detail){
    emit(L"  ");emit(command);emit(L"   ·   ");emit(detail);endLine();
}
static void showHelp(void){
    emit(L"DialMix 4.2   ·   ");emit(TR(cli_usage));emit(L"   dialmix [--lang ru|en] [command]");endLine();
    emit(TR(cli_help));endLine();
    helpLine(L"list / refresh / status",TR(cli_list));
    helpLine(L"select @ID",TR(cli_select));
    helpLine(L"volume 0..100 / +N / -N",TR(cli_volume));
    helpLine(L"mute / unmute / toggle-mute",TR(cli_mute));
    helpLine(L"pause",TR(cli_pause));
    helpLine(L"order auto|manual|reset",TR(cli_order));
    helpLine(L"move @ID N / step 1..10",TR(cli_move));
    helpLine(L"keys / bind @ID Ctrl+P / unbind @ID",TR(cli_keys));
    helpLine(L"listen / start / stop",TR(cli_listen));
    helpLine(L"reset",TR(cli_reset));
    helpLine(L"language [ru|en]",TR(cli_language));
    helpLine(L"--lang ru|en",TR(cli_temp));
    helpLine(L"--human",TR(cli_readable));
    helpLine(L"help / version",TR(cli_info));
    flush();
}
static int languageCommand(int argc,W **argv){
    if(argc>3)return error(2,TR(language_bad));
    if(argc==3){
        int n=languageIndex(argv[2]);
        if(n<0)return error(2,TR(language_bad));
        if(!setLanguage(n,1))return error(4,TR(language_fail));
    }
    emit(langCodes[language]);endLine();flush();return 0;
}
static void describe(void) {
    W name[260];formatName(target,name);
    if(human){
        emit(TR(application));emit(L"   ");emit(*name?name:L"—");endLine();
        emit(TR(volume));emit(L"   ");
        if(status.level<0)emit(L"—");else {value(status.level);emit(L"%  ·  ");emit(status.muted?TR(muted):TR(sound));}
        emit(L"  ·  ");emit(paused()?TR(paused):TR(enabled));endLine();
        emit(TR(step));emit(L"   ");value(step);emit(L"%   ·   ");emit(TR(app_order));emit(L"   ");
        emit(manual?TR(manual):TR(automatic));endLine();return;
    }
    emit(L"app=");emit(*name?name:L"-");emit(L"  volume=");
    if(status.level<0)emit(L"-");else value(status.level);
    emit(L"  muted=");value(status.muted);emit(L"  paused=");value(paused());
    emit(L"  step=");value(step);emit(manual?L"  order=manual":L"  order=auto");endLine();
}
static int dispatch(int argc,W **argv){
    Str cmd=argv[1],arg=argc>2?argv[2]:L"",extra=argc>3?argv[3]:L"";
    int code=0;
    if(eq(cmd,L"language"))return languageCommand(argc,argv);
    int required=eq(cmd,L"bind") || eq(cmd,L"move")?4:
        eq(cmd,L"volume") || eq(cmd,L"order") || eq(cmd,L"step") || eq(cmd,L"select") || eq(cmd,L"unbind")?3:2;
    if(argc!=required)return error(2,TR(args_error));
    if(eq(cmd,L"help")||eq(cmd,L"--help")){showHelp();return 0;}
    if(eq(cmd,L"version")||eq(cmd,L"--version")){printTo(out,L"DialMix 4.2 Windows x64\r\n");return 0;}
    int list=eq(cmd,L"list")||eq(cmd,L"refresh")||eq(cmd,L"move")||eq(cmd,L"select")||
        ((eq(cmd,L"bind")||eq(cmd,L"unbind")) && !eq(arg,L"pause"));
    if(list)pollMixer();
    else if(eq(cmd,L"status"))status=scan(target,!*target,0);
    if(!status.devices && (eq(cmd,L"status") || eq(cmd,L"list") || eq(cmd,L"refresh") || eq(cmd,L"select") || eq(cmd,L"move")))
        return error(4,TR(win_audio_missing));
    if(eq(cmd,L"list")||eq(cmd,L"refresh")){
        if(human){W count[96];formatCount(count,COUNT(count),appCount);emit(count);endLine();flush();}
        for(U i=0;i<appCount;++i){
            int index=mixIds[i];W name[260];formatName(apps[index].path,name);
            value(i+1);emit(L"\t@");value(rowId[index]+1);emit(L"\t");emit(name);
            emit(L"\t");emit(apps[index].path);endLine();flush();
        }
        return 0;
    }
    if(eq(cmd,L"keys")){
        int foundKey=0;
        for(int i=0;i<SLOTS;++i)if(links[i].chord){
            W key[88];chordName(links[i].chord,key);
            foundKey=1;emit(i==PAUSE_ID?(human?TR(pause):L"pause"):links[i].path);emit(L"\t");emit(key);endLine();flush();
        }
        if(human && !foundKey){emit(TR(hotkey_empty));endLine();flush();}
        return 0;
    }
    if(eq(cmd,L"select")||eq(cmd,L"move")||eq(cmd,L"bind")||eq(cmd,L"unbind")){
        int slot=matchRow(arg);
        Str file=slot>=0?apps[mixIds[slot]].path:0;
        if(eq(cmd,L"bind")||eq(cmd,L"unbind")){
            if(eq(arg,L"pause"))file=L"pause";
            else if(isExe(arg) && length(arg)>3 && arg[1]==':')file=arg;
            if(file)return assign(file,extra,eq(cmd,L"unbind"));
        }
        if(!file)return error(3,slot==-2?TR(ambiguous):TR(app_missing));
        if(eq(cmd,L"select"))code=selectPath(file);
        else if(eq(cmd,L"move")){
            int dest=positive(extra,1,(int)appCount);
            if(dest<1)return error(2,TR(invalid_number));
            if(!manual)return error(2,TR(use_manual));
            moveRow(slot,dest-1,0);changed();
        }
    }else if(eq(cmd,L"volume")||eq(cmd,L"mute")||eq(cmd,L"unmute")||eq(cmd,L"toggle-mute"))code=volumeOp(cmd,arg);
    else if(eq(cmd,L"pause")){writeNumber(L"Enabled",paused());changed();}
    else if(eq(cmd,L"step")){
        int n=positive(arg,1,10);if(n<1)return error(2,TR(step_range));
        writeNumber(L"Step",n);changed();
    }else if(eq(cmd,L"order")||eq(cmd,L"reset")){
        if(eq(cmd,L"reset")){
            writeNumber(L"Step",2);writeNumber(L"Manual",0);writeNumber(L"Enabled",1);
            for(int i=0;i<SLOTS;++i)storeLink(i,L"",0);
        }else if(eq(arg,L"auto")||eq(arg,L"manual"))writeNumber(L"Manual",eq(arg,L"manual"));
        else if(!eq(arg,L"reset"))return error(2,TR(invalid_order));
        if(eq(arg,L"reset")||eq(cmd,L"reset")){
            for(U i=0;i<catalogSize;++i)userOrder[i]=i;
            saveRanks(userOrder);
        }
        changed();
    }else if(!eq(cmd,L"status"))return error(2,TR(unknown_command));
    if(!code && !watch){
        if(!list && !eq(cmd,L"status") && !eq(cmd,L"volume") && !eq(cmd,L"mute") &&
           !eq(cmd,L"unmute") && !eq(cmd,L"toggle-mute")){
            step=readNumber(L"Step",2);
            manual=readNumber(L"Manual",0)==1;
            status=scan(target,0,0);
        }
        describe();flush();
    }
    return code;
}
static void yieldControls(void){
    if(owner){suspendKeys();stop();owner=0;}
}
static void pollOwner(void){
    H other=listener();
    if(FindWindowW(windowClass,0) || (other && other!=window))yieldControls();
    else if(!owner){owner=1;reloadConsole();}
}
static S receiver(H h,U msg,P wp,S lp){
    if(msg==ONLANGUAGE){
        if(!temporaryLanguage){int old=language;loadLanguage();notice=translatedRef(notice,old);}
        return 0;
    }
    if(msg==ONCONFIG){if(wp)yieldControls();else reloadConsole();return 0;}
    if(msg==0x10){if(service)done=1;return 0;}
    if(!owner)return DefWindowProcW(h,msg,wp,lp);
    if(msg==ONTURN && wp==epoch && enabled){
        Change c=collectSteps(lp>0?1:-1,1);
        status=scan(target,0,&c);return 0;
    }
    int id=msg==ONPAIR?(int)wp:msg==0x312?(int)wp-KEY_BASE:-1;
    if(id>=0 && id<SLOTS && registered[id]>0){
        if(id==PAUSE_ID){writeNumber(L"Enabled",paused());changed();}
        else if(enabled)selectPath(links[id].path);
        return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static int quitConsole(U reason){(void)reason;done=1;return 1;}
static int startDaemon(void){
    if(listener() || FindWindowW(windowClass,0))return error(5,TR(listener_running));
    static Path file,cmd;
    if(!GetModuleFileNameW(0,file,PATH_CAP))return error(4,TR(startup_failed));
    SET(cmd,L"\"");ADD(cmd,file);ADD(cmd,L"\" listen");
    StartInfo si={0};ProcessInfo pi={0};si.size=sizeof(si);
    if(!CreateProcessW(file,cmd,0,0,0,0x8000000,0,0,&si,&pi))return error(4,TR(startup_failed));
    CloseHandle(pi.process);CloseHandle(pi.thread);
    for(int i=0;i<60;++i){Sleep(50);if(listener())return 0;}
    return error(4,TR(listener_timeout));
}
static void line(Str text){
    emit(L"\033[2K");int len=0;
    W tmp[512];
    while(text[len] && len<cols-1 && len<510){tmp[len]=text[len];++len;}
    tmp[len]=0;emit(tmp);endLine();
}
static void drawTui(void){
    ConsoleInfo ci;
    if(!GetConsoleScreenBufferInfo(out,&ci))return;
    visibleTop=ci.top;rows=ci.bottom-ci.top+1;cols=ci.right-ci.left+1;
    viewRows=clamp(rows-8,1,MAX_APPS);
    screen[0]=0;screenLen=0;emit(L"\033[H\033[96m");
    line(L"  DialMix   /   4.2");emit(L"\033[0m");
    if(cols<30 || rows<10)line(TR(larger_terminal));
    else if(editMode){
        W text[144];
        line(editMode==1?TR(tui_position):editMode==2?TR(tui_pause_hotkey):editMode==3?TR(tui_app_hotkey):TR(tui_reset_prompt));
        if(editMode==2 || editMode==3)line(TR(tui_combo));
        SET(text,L"  > ");ADD(text,editText);ADD(text,L"▏");line(text);
        line(TR(tui_apply));
    }
    else if(mode==2){line(TR(help));line(TR(tui_choose));line(TR(tui_volume));line(TR(tui_audio));line(TR(tui_pages));line(TR(tui_move));line(TR(tui_help_footer));}
    else if(mode==1){
        W s[128];SET(s,TR(tui_order));ADD(s,L"   ");ADD(s,manual?TR(manual_short):TR(auto_short));line(s);
        W num[16];number(num,16,step);SET(s,TR(tui_step));ADD(s,L"   ");ADD(s,num);ADD(s,L"%");line(s);
        W combo[88];
        if(links[PAUSE_ID].chord)chordName(links[PAUSE_ID].chord,combo);
        SET(s,TR(tui_pause));ADD(s,L"   ");ADD(s,links[PAUSE_ID].chord?combo:L"—");line(s);
        line(TR(tui_bind));
        SET(s,TR(language_key));ADD(s,L"   ");ADD(s,langNames[language]);line(s);
        line(TR(tui_reset));line(TR(tui_back));
        if(notice)line(notice);
    }else{
        W name[260],txt[360],num[16];formatName(target,name);
        SET(txt,L"  ");ADD(txt,*name?name:TR(choose_app));ADD(txt,L"   ·   ");ADD(txt,paused()?TR(pause):TR(active));line(txt);
        SET(txt,L"  ");int level=status.level;
        int bars=clamp(cols-23,8,50);
        for(int i=0;i<bars;++i)ADD(txt,level*bars>100*i?L"━":L"·");
        ADD(txt,L"  ");if(level>=0){number(num,16,level);ADD(txt,num);ADD(txt,L"%");}else ADD(txt,L"—");
        ADD(txt,L"  ");ADD(txt,status.muted?TR(muted):TR(sound));line(txt);
        selected=dm_cursor(selected,appCount,viewRows,0);
        offset=clamp(offset,max2(0,selected-viewRows+1),selected);
        SET(txt,manual?TR(manual):TR(activity));number(num,16,step);ADD(txt,L"    ");ADD(txt,TR(step_short));ADD(txt,L" ");ADD(txt,num);ADD(txt,L"%");line(txt);
        for(int i=offset;i<(int)appCount && i<offset+viewRows;++i){
            int index=mixIds[i];formatName(apps[index].path,name);
            SET(txt,eq(target,apps[index].path)?L" • ":L"   ");number(num,16,i+1);ADD(txt,num);ADD(txt,L"   ");ADD(txt,name);
            ADD(txt,L"   @");number(num,16,rowId[index]+1);ADD(txt,num);
            if(i==selected)emit(L"\033[30;106m");
            line(txt);emit(L"\033[0m");
        }
        line(notice?notice:TR(tui_pick));
        line(TR(tui_actions));
    }
    emit(L"\033[J");
    int i=0;while(screen[i] && screen[i]==last[i])++i;
    if(screen[i]!=last[i]){SET(last,screen);flush();}
    screen[0]=0;screenLen=0;
}
static void inputEvent(InputEvent ev) {
    U key=0;W ch=0;
    if(editMode && ev.type!=1)return;
    if(ev.type==1 && ev.key.down){key=ev.key.vk;ch=ev.key.ch;CharUpperBuffW(&ch,1);}
    else if(ev.type==2 && !mode){
        if(ev.mouse.flags==4)key=(short)(ev.mouse.buttons>>16)>0?38:40;
        else if(!ev.mouse.flags && (ev.mouse.buttons&1)){
            int index=offset+ev.mouse.pos.y-visibleTop-4;
            if(index<offset || index>=(int)appCount)return;
            selected=index;key=13;
        }
    }
    notice=0;
    if(editMode){
        U n=length(editText);
        if(key==27){editMode=0;return;}
        if(key==8 && n){editText[n-1]=0;return;}
        if(key==13) {
            int m=editMode;editMode=0;
            if(m==1) {
                int from=matchRow(editTarget),to=positive(editText,1,(int)appCount);
                if(to>0 && from>=0){moveRow(from,to-1,0);selected=to-1;changed();}
                else notice=TR(invalid_number);
            } else if(m==4){
                if(eq(editText,L"yes")){
                    W *argv[]={L"dialmix",L"reset"};dispatch(2,argv);notice=TR(reset_done);
                }
            } else if(!assign(m==2?L"pause":editTarget,editText,!n))notice=TR(saved);
            return;
        }
        if(ch>=32 && n+1<COUNT(editText)){editText[n]=ch;editText[n+1]=0;}
        return;
    }
    if(ch=='Q'||ch==3 || (key==27 && !mode)){done=1;return;}
    if(ch=='S'||ch=='H'||key==27){int m=ch=='S'?1:ch=='H'?2:0;mode=mode==m?0:m;return;}
    if((mode==1 && (ch=='B'||ch=='D'||(ch=='K' && appCount))) || (!mode && manual && appCount && ch=='N')){
        editMode=ch=='B'?2:ch=='K'?3:ch=='D'?4:1;editText[0]=0;
        if(appCount)SET(editTarget,apps[mixIds[selected]].path);
        return;
    }
    if(mode==1){
        if(ch=='L' && !setLanguage((language+1)%LANG_COUNT,!temporaryLanguage))notice=TR(language_fail);
        if(ch=='A'){writeNumber(L"Manual",!manual);changed();}
        if(ch=='-'||ch=='+'){writeNumber(L"Step",clamp((int)step+(ch=='+'?1:-1),1,10));changed();}
        return;
    }
    if(mode)return;
    selected=dm_cursor(selected,appCount,viewRows,key==38?DM_UP:key==40?DM_DOWN:key==33?DM_PAGE_UP:key==34?DM_PAGE_DOWN:0);
    if(key==13 && appCount)selectPath(apps[mixIds[selected]].path);
    if(key==37 || key==39){W s[16];s[0]=key==39?'+':'-';number(s+1,15,step);volumeOp(L"volume",s);}
    if(ch=='M')volumeOp(L"toggle-mute",L"");
    if(ch=='P'){writeNumber(L"Enabled",paused());changed();}
    if(ch=='R')pollMixer();
    if(manual && appCount && (ch=='['||ch==']')){
        int next=clamp(selected+(ch=='['?-1:1),0,(int)appCount-1);
        moveRow(selected,next,0);selected=next;changed();
    }
}
static int interactive(void){
    U inputMode=0,outputMode=0;
    if(!service && (!GetConsoleMode(in,&inputMode)||!GetConsoleMode(out,&outputMode)))return error(2,TR(terminal_required));
    if((service && listener()) || (!service && FindWindowExW(MSG_ONLY,0,tuiClass,0)))return error(5,TR(already_open));
    WndClass cls={sizeof(cls),0,receiver,0,0,instance,0,0,0,0,service?serviceClass:tuiClass,0};
    if(!RegisterClassExW(&cls))return error(4,TR(window_register));
    window=CreateWindowExW(0,cls.name,L"",0,0,0,0,0,MSG_ONLY,0,instance,0);
    if(!window)return error(4,TR(window_create));
    watch=1;
    SetConsoleCtrlHandler(quitConsole,1);
    if(!service){
        SetConsoleMode(out,outputMode|5);SetConsoleMode(in,(inputMode|0x98)&~0x47u);
        printTo(out,L"\033[?1049h\033[?25l\033[2J");
    }
    U next=0;int redraw=1;reuseAudio=1;
    while(!done){
        Msg m;while(PeekMessageW(&m,0,0,0,1)){redraw=1;TranslateMessage(&m);DispatchMessageW(&m);}
        U now=GetTickCount();
        if(!next || (int)(now-next)>=0){
            pollOwner();
            if(!owner){
                U catalogNow=readNumber(L"CatalogSize",0);
                if(catalogNow!=catalogSize)loadOrder();
                loadSettings();manual=readNumber(L"Manual",0)==1;
                readRanks(userOrder,L"ManualOrder");readRanks(recentOrder,L"FocusOrder");
                if(mode==1)loadKeys();
            }
            if(owner)trackFocus(GetForegroundWindow());
            if(!service && !editMode)pollMixer();
            next=now+(service?900:600);
            redraw=1;
        }
        if(!service && redraw){drawTui();redraw=0;}
        U wait=MsgWaitForMultipleObjectsEx(service?0:1,service?0:&in,service?900:600,0x04ff,4);
        if(wait==0xffffffff){error(4,TR(input_error));break;}
        if(!service && wait==0){
            InputEvent ev;U n=0;if(!ReadConsoleInputW(in,&ev,1,&n))break;
            if(n){inputEvent(ev);redraw=1;}
        }
    }
    yieldControls();DestroyWindow(window);
    if(!service){
        printTo(out,L"\033[0m\033[?25h\033[?1049l");
        SetConsoleMode(in,inputMode);SetConsoleMode(out,outputMode);
    }
    return 0;
}
static int runCli(int argc,W **argv){
    instance=GetModuleHandleW(0);in=GetStdHandle((U)-10);out=GetStdHandle((U)-11);
    U consoleMode=0;human=GetConsoleMode(out,&consoleMode);
    int kept=1,selectedLanguage=-1;
    for(int i=1;i<argc;++i){
        if(eq(argv[i],L"--lang")){
            if(++i>=argc || selectedLanguage>=0 || (selectedLanguage=languageIndex(argv[i]))<0){
                loadLanguage();return error(2,TR(language_bad));
            }
        }else if(eq(argv[i],L"--human"))human=1;
        else argv[kept++]=argv[i];
    }
    argc=kept;
    temporaryLanguage=0;
    loadLanguage();
    if(selectedLanguage>=0){temporaryLanguage=1;useLanguage(selectedLanguage);}
    if(argc>1 && eq(argv[1],L"language"))return dispatch(argc,argv);
    if(argc==2 && (eq(argv[1],L"help")||eq(argv[1],L"--help")||eq(argv[1],L"version")||eq(argv[1],L"--version")))
        return dispatch(argc,argv);
    if(CoInitializeEx(0,2)<0)return error(4,TR(audio_init));
    if(argc>1 && !eq(argv[1],L"start") && !eq(argv[1],L"stop") && !eq(argv[1],L"listen")){
        loadSettings();
        manual=readNumber(L"Manual",0)==1;
        if(eq(argv[1],L"keys")||eq(argv[1],L"bind")||eq(argv[1],L"unbind")||eq(argv[1],L"reset"))loadKeys();
        if(eq(argv[1],L"list")||eq(argv[1],L"refresh")||eq(argv[1],L"move")||eq(argv[1],L"select")||
           eq(argv[1],L"order")||eq(argv[1],L"reset")||eq(argv[1],L"bind")||eq(argv[1],L"unbind")||
           (eq(argv[1],L"status") && !*target))loadOrder();
    }
    service=argc>1 && eq(argv[1],L"listen");
    int rc;
    if(argc>2 && (service || eq(argv[1],L"stop") || eq(argv[1],L"start")))rc=error(2,TR(extra_args));
    else if(argc<=1 || service)rc=interactive();
    else if(eq(argv[1],L"start"))rc=startDaemon();
    else if(eq(argv[1],L"stop")){
        H h=daemonWindow();rc=h && PostMessageW(h,0x10,0,0)?0:error(3,TR(no_listener));
    }else rc=dispatch(argc,argv);
    freeOrder();closeAudio();CoUninitialize();return rc;
}
#ifdef _MSC_VER
int wmain(int argc,W **argv){return runCli(argc,argv);}
#else
void Start(void){int n=0;W **a=CommandLineToArgvW(GetCommandLineW(),&n);ExitProcess(a?runCli(n,a):2);}
#endif
