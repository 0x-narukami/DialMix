#pragma once
typedef struct {int id,x,y,w,h;Str tip;} Hit;
static Hit hits[40];
static int hitCount;

static void region(int id,int x,int y,int w,int h,Str tip) {
    if(hitCount>=(int)COUNT(hits))return;
    Hit *z=hits+hitCount++;
    z->id=id;z->x=x;z->y=y;z->w=w;z->h=h;z->tip=tip;
}
static int hitAt(int x,int y) {
    for(int i=hitCount-1;i>=0;--i) {
        Hit *z=hits+i;
        if(x>=z->x && x<z->x+z->w && y>=z->y && y<z->y+z->h)return z->id;
    }
    return 0;
}
static int face(int id,int bg) {
    return pressed==id?ui.press:(hover==id || focusId==id)?ui.hover:bg;
}
static void button(int id,int type,int x,int y,int n,Str tip,int on,int inner) {
    int bg=inner?blend(ui.card,ui.accent,8):ui.btn;
    if(on)region(id,x,y,n,n,tip);
    box(x,y,n,n,ui.br,on?face(id,bg):bg);
    int color=on?ui.ink:blend(ui.secondary,bg,55);
    if(type==I_DELETE)color=ui.danger;
    symbol(type,x+n/2,y+n/2,min2(n-10,ui.iconSize),color);
}
static void applyButton(int x,int y,int w,int on) {
    int bg=pressed==APPLY?ui.primaryPress:hover==APPLY||focusId==APPLY?ui.primaryHover:ui.primary;
    if(on)region(APPLY,x,y,w,54,0);
    box(x,y,w,54,ui.primaryR,on?bg:blend(ui.bg,ui.primary,27));
    label(x,y,w,54,bold,on?ui.primaryInk:blend(ui.text,ui.bg,40),TR(apply),1);
}
static void card(int x,int y,int w,int h) {box(x,y,w,h,ui.cr,ui.card);}
static void nav(Str text) {
    if(page==HOME) {
        brandMark(40,36,36,0);
        button(KEYS,I_KEYS,308,16,40,TR(hotkeys),1,0);
        button(GEAR,I_GEAR,358,16,40,TR(settings),1,0);
    } else button(BACK,I_BACK,20,16,40,TR(back),1,0);
    if(page==PREFS)brandMark(375,36,33,0);
    label(72,10,page==LIBRARY?230:page==HOME?225:277,50,page==LIBRARY?bold:heading,ui.text,text,0);
    button(HIDE,I_CLOSE,408,16,40,TR(minimize_tray),1,0);
}
static Str stateText(void) {
    if(hookError)return TR(connection_error);
    if(!*target)return TR(choose_app);
    if(!enabled)return TR(pause);
    if(status.failed)return TR(partial_audio);
    if(!status.devices)return TR(no_output);
    if(!status.matched)return TR(waiting_audio);
    if(status.muted)return TR(sound_off);
    if(!status.active)return TR(waiting_playback);
    return TR(playing);
}
static void percent(W *out) {
    if(status.level<0)copyText(out,16,L"—");
    else {number(out,16,(U)status.level);appendText(out,16,L"%");}
}
static void paintPopup(void) {
    W value[16],name[260];percent(value);formatName(target,name);
    solid(rect(0,0,POP_W,POP_H),ui.pbg);
    brandMark(24,16,13,page==LOOK);
    label(36,5,183,21,popSmall,ui.ptext,shownName(),0);
    if(*target)avatar(target,28,37,19,ui.ptext);
    else symbol(I_AUDIO,28,37,18,ui.ptext);
    label(46,23,126,28,popName,ui.ptext,*name?name:TR(dial),0);
    label(174,22,63,29,popValue,ui.ptext,value,2);
    meter(19,55,218,clamp(ui.trackH-2,4,13),1);
}
static void homeView(void) {
    nav(brand);
    W name[260],value[16];formatName(target,name);percent(value);
    card(20,74,428,144);
    box(40,95,58,58,17,blend(ui.card,ui.accent,8));
    if(*target)avatar(target,69,124,36,ui.accent);
    else symbol(I_AUDIO,69,124,31,ui.accent);
    label(113,94,202,33,heading,ui.text,*name?name:TR(dial),0);
    int active=enabled && status.active && !status.muted;
    dot(118,141,8,active?ui.success:enabled?ui.accent:ui.secondary);
    label(130,127,204,27,small,ui.secondary,stateText(),0);
    label(310,92,118,63,big,ui.text,value,2);
    if(status.level>=0) {
        region(TRACK,66,163,336,42,TR(change_volume));
        region(SILENCE,23,162,43,44,status.muted?TR(unmute):TR(mute));
    }
    symbol(status.muted?I_MUTE:I_AUDIO,45,184,22,status.muted?ui.danger:ui.ink);
    meter(72,184,324,ui.trackH,0);
    symbol(I_PLUS,422,184,17,ui.secondary);
    if(status.level>=0)region(MORE,404,163,37,42,TR(louder));
    label(24,227,420,34,medium,ui.text,TR(application),0);
    if(typing) {
        textBox(EDIT,20,265,255,56,selection,L"",0);
        button(FINISH_PATH,I_TICK,284,265,54,TR(select_app),1,0);
        button(PENCIL,I_CLOSE,350,265,56,TR(cancel_edit),1,0);
        button(MIXER,I_MIX,412,275,36,TR(mixer),1,0);
    } else {
        region(MIXER,20,265,304,56,TR(mixer));
        box(20,265,304,56,ui.br,face(MIXER,ui.card));
        if(*selection && isExe(selection)) {
            formatName(selection,name);
            avatar(selection,49,293,25,ui.ink);
            label(73,265,202,56,medium,ui.text,name,0);
        } else {
            symbol(I_MIX,49,293,22,ui.ink);
            label(73,265,202,56,normal,ui.secondary,TR(mixer),0);
        }
        symbol(I_CHEVRON,296,293,18,ui.ink);
        button(BROWSE,I_FOLDER,332,265,54,TR(choose_file),1,0);
        button(PENCIL,I_PEN,394,265,54,TR(enter_path),1,0);
    }
    card(20,345,428,96);
    button(PAUSE,enabled?I_PAUSE:I_PLAY,36,365,54,enabled?TR(pause):TR(enable),!!*target,1);
    label(106,355,326,36,medium,ui.text,typing?TR(full_path):enabled?TR(enabled):*target?TR(paused):TR(getting_started),0);
    label(106,389,328,34,small,ui.secondary,typing?TR(enter_hint):!*target?TR(select_mixer):enabled?TR(app_dial):TR(windows_dial),0);
}
static void switchItem(int id,int y,Str name,int on) {
    region(id,29,y-21,410,42,0);
    label(38,y-17,331,34,normal,ui.text,name,0);
    int bg=on?ui.accent:blend(ui.card,ui.secondary,35);
    if(hover==id || pressed==id || focusId==id)bg=blend(bg,ui.text,16);
    box(378,y-14,50,28,14,bg);
    dot(on?414:392,y,22,0xffffff);
}
static void segment(int,int,int,int,Str,int,Str);
static void generalView(void) {
    nav(TR(general));
    card(20,72,428,94);
    label(39,81,270,33,medium,ui.text,TR(step),0);
    W value[16];number(value,16,step);ADD(value,L"%");
    label(321,81,106,33,bold,ui.accent,value,2);
    region(STEP,28,113,412,46,0);
    int a=47,b=421,y=135,h=ui.trackH,x=a+((int)step-1)*(b-a)/9;
    int pad=h/2+2;
    box(a-pad,y-h/2,b-a+pad*2,h,ui.trackR,ui.track);
    int filled=max2(h,x-a+2*pad);
    shape(rect(a-pad,y-h/2,filled,h),unit(ui.trackR),ui.start,ui.end);
    for(int i=0;i<10;++i)dot(a+i*(b-a)/9,y,clamp(h-4,3,7),ui.marks);
    int sz=ui.thumbD;
    if(pressed==STEP || focusId==STEP)dot(x,y,sz+8,blend(ui.card,ui.accent,24));
    dot(x,y,sz,ui.end);dot(x,y,sz-6,ui.thumb);
    card(20,174,428,182);
    switchItem(OSD,197,TR(show_osd),showOsd);
    box(39,219,390,1,0,ui.line);
    switchItem(LOGIN,241,TR(win_login),loginOn);
    box(39,263,390,1,0,ui.line);
    label(39,264,103,39,normal,ui.text,TR(test),0);
    W app[260],text[280];formatName(target,app);percent(value);
    SET(text,*target?app:TR(no_choice));
    if(*target){if(length(text)>14){text[13]=0;ADD(text,L"…");}ADD(text,L"  ·  ");ADD(text,value);}
    label(142,264,185,39,small,ui.secondary,text,2);
    button(LESS,I_MINUS,341,266,36,TR(quieter),!!*target,1);
    button(MORE,I_PLUS,391,266,36,TR(louder),!!*target,1);
    box(39,305,390,1,0,ui.line);
    label(39,309,178,40,normal,ui.text,TR(language),0);
    int segmentWidth=215/LANG_COUNT;
    for(int i=0;i<LANG_COUNT;++i)
        segment(LANGUAGE_FIRST+i,216+i*segmentWidth,312,segmentWidth-4,langNames[i],language==i,langNames[i]);
    card(20,365,428,85);
    label(37,367,334,36,medium,ui.text,TR(app_order),0);
    button(RESET_ORDER,I_RESET,391,368,34,TR(reset_order),1,1);
    segment(AUTO_MODE,36,406,193,TR(automatic),!manual,TR(foreground_order));
    segment(HAND_MODE,237,406,193,TR(manual),manual,TR(manual_hint));
}
static void pager(int total,int first,int limit,int y) {
    W range[48],num[16];
    number(range,48,(U)(first+1));ADD(range,L"–");
    number(num,16,(U)min2(total,first+limit));ADD(range,num);ADD(range,L"  /  ");
    number(num,16,(U)total);ADD(range,num);
    if(total>limit)label(27,y,135,36,small,ui.secondary,range,0);
    if(total>limit) {
        button(PREV,I_LEFT,358,y,36,TR(previous),first>0,0);
        button(NEXT,I_RIGHT,412,y,36,TR(next),first+limit<total,0);
    }
}
#include "panels.h"
static void mixerRow(int pos,int y,int floating) {
    int index=mixIds[pos],id=AUDIO+index;
    Str path=apps[index].path;
    W name[260];formatName(path,name);
    int selected=samePath(path,mixerForKeys?target:selection);
    int lead=manual?43:0;
    int bg=floating?blend(ui.card,ui.accent,18):face(id,selected?blend(ui.card,ui.accent,9):ui.card);
    if(!floating)region(id,25,y,418,52,0);
    if(bg!=ui.card)box(25,y,418,52,ui.br,bg);
    if(lead)numberBox(INDEX+pos,34,y+15,34,22,pos+1);
    avatar(path,55+lead,y+26,29,ui.ink);
    label(84+lead,y,305-lead-(manual?43:0),52,medium,ui.text,name,0);
    if(selected)symbol(I_TICK,manual?365:411,y+26,20,ui.accent);
    if(manual) {
        region(GRIP+pos,389,y,54,52,TR(drag));
        symbol(I_GRIP,414,y+26,23,floating || hover==GRIP+pos?ui.accent:ui.secondary);
    }
}
static void mixerView(void) {
    nav(TR(mixer));
    button(REFRESH,I_REFRESH,358,16,40,TR(refresh_list),1,0);
    if(!appCount) {
        card(20,75,428,317);
        symbol(I_AUDIO,234,184,42,ui.secondary);
        label(36,220,396,35,bold,ui.text,TR(empty),1);
        label(30,257,408,30,small,ui.secondary,TR(play_refresh),1);
        return;
    }
    int rows=min2((int)appCount-listOffset,PER_MIX);
    card(20,74,428,rows*53+10);
    int saved=SaveDC(canvas);
    IntersectClipRect(canvas,sx(20),sy(74),sx(448),sy(74+rows*53+10));
    for(int i=0;i<rows;++i) {
        int pos=listOffset+i,row=pos;
        if(drag>=0) {
            if(pos==dropAt)continue;
            if(pos>=drag && pos<dropAt)++row;
            if(pos<=drag && pos>dropAt)--row;
        }
        int y=79+i*53+shiftY[mixIds[row]];
        mixerRow(row,y,0);
        if(i+1<rows && !moving && drag<0)box(83,y+52,336,1,0,ui.line);
    }
    if(drag>=0) {
        int top=79+53*(dropAt-listOffset);
        box(26,top,416,51,14,blend(ui.card,ui.accent,8));
        mixerRow(drag,clamp(dragY-dragBias,79,79+(rows-1)*53),1);
        box(25,top+(drag<dropAt?51:-2),418,3,2,ui.accent);
    }
    RestoreDC(canvas,saved);
    pager((int)appCount,listOffset,PER_MIX,411);
}
static void keysView(void) {
    nav(TR(hotkeys));
    button(NEWKEY,I_PLUS,358,16,40,TR(bind_selected),!!*target,0);
    U total=linkCount();
    card(20,74,428,62);
    label(39,83,247,43,normal,ui.text,TR(add_app),0);
    button(MIXER,I_MIX,339,85,40,TR(mixer),1,1);
    button(BROWSE,I_FOLDER,389,85,40,TR(choose_file),1,1);
    card(20,146,428,52);
    W pauseName[88];
    if(links[PAUSE_ID].chord)chordName(links[PAUSE_ID].chord,pauseName);else SET(pauseName,TR(assign));
    region(PAUSE_KEY,25,148,356,48,TR(pause_toggle));
    symbol(I_PAUSE,51,172,20,ui.ink);
    label(77,148,151,48,medium,ui.text,TR(pause),0);
    box(236,156,143,32,12,face(PAUSE_KEY,blend(ui.card,ui.accent,9)));
    label(242,148,131,48,small,registered[PAUSE_ID]<0?ui.danger:ui.accent,pauseName,1);
    if(links[PAUSE_ID].chord)button(CLEAR_PAUSE,I_DELETE,392,154,36,TR(delete_pause),1,1);
    if(!total) {
        symbol(I_KEYS,234,241,46,ui.secondary);
        label(20,269,428,30,bold,ui.text,TR(choose_keys),1);
        label(22,305,424,24,small,ui.secondary,TR(plus_help),1);
        label(22,330,424,24,small,ui.secondary,TR(others_help),1);
        return;
    }
    int row=0,skip=keysOffset;
    int rows=min2((int)total-keysOffset,PER_KEYS);
    card(20,207,428,rows*48+9);
    for(int i=0;i<MAX_KEYS && row<rows;++i) {
        if(!links[i].chord)continue;
        if(skip){--skip;continue;}
        int y=211+row*48;
        W name[260],key[88];formatName(links[i].path,name);chordName(links[i].chord,key);
        region(CHANGE+i,25,y,358,48,TR(edit_key));
        if(face(CHANGE+i,ui.card)!=ui.card)box(25,y,358,48,ui.br,face(CHANGE+i,ui.card));
        avatar(links[i].path,51,y+24,25,ui.ink);
        label(77,y,156,48,medium,ui.text,name,0);
        int conflict=registered[i]<0;
        box(236,y+8,143,32,12,blend(ui.card,conflict?ui.danger:ui.accent,9));
        label(242,y,131,48,small,conflict?ui.danger:ui.accent,key,1);
        button(REMOVE+i,I_DELETE,392,y+6,36,TR(delete_key),1,1);
        if(++row<rows)box(77,y+48,351,1,0,ui.line);
    }
    pager((int)total,keysOffset,PER_KEYS,411);
    int busy=0;for(int i=0;i<MAX_KEYS;++i)if(registered[i]<0)busy=1;
    label(126,412,223,35,small,busy?ui.danger:ui.secondary,
          busy?TR(conflict):!enabled?TR(selection_paused):L"",1);
}
static void recordView(void) {
    nav(TR(binding));
    card(20,74,428,278);
    W name[260],combo[88];formatName(bindPath,name);
    if(editing==PAUSE_ID){SET(name,TR(pause));symbol(I_PAUSE,234,122,42,ui.ink);}
    else avatar(bindPath,234,122,42,ui.ink);
    label(35,151,398,36,heading,ui.text,name,1);
    if(captured || held)chordName(captured?captured:held,combo);
    else SET(combo,TR(press_keys));
    box(55,207,358,66,17,blend(ui.card,ui.accent,9));
    label(62,207,344,66,bold,ui.accent,combo,1);
    label(25,286,418,24,small,captureError?ui.danger:ui.secondary,
          captureError?captureError:TR(two_keys),1);
    label(28,312,412,24,small,ui.secondary,TR(examples),1);
    applyButton(20,386,428,!!captured && !captureError);
}
static void overlays(void) {
    Str text=notice;
    int x=234,y=8,limit=442;
    if(!text && (tooltip || focusId))for(int i=0;i<hitCount;++i) {
        Hit *a=hits+i;
        if((tooltip?hover:focusId)!=a->id || !a->tip)continue;
        text=a->tip;x=a->x+a->w/2;y=a->y<46?a->y+a->h+6:a->y-38;break;
    }
    if(!text)return;
    Rect measure={0,0,0,0};
    H old=SelectObject(canvas,small);
    DrawTextW(canvas,text,-1,&measure,0x20|0x400|0x800);
    SelectObject(canvas,old);
    int width=clamp(measure.right*WIN_W/frameW+32,85,limit);
    int left=clamp(x-width/2,10,WIN_W-width-10);
    box(left,y,width,32,12,ui.text);
    label(left+6,y,width-12,32,small,ui.bg,text,1);
}
static void questionView(void) {
    hitCount=0;
    solid(rect(0,0,WIN_W,WIN_H),ui.bg);
    brandMark(234,84,66,0);
    label(45,133,378,44,heading,ui.text,brand,1);
    card(24,184,420,150);
    Rect area=rect(46,209,376,110);
    H old=SelectObject(canvas,normal);
    SetBkMode(canvas,1);SetTextColor(canvas,bgr(ui.text));
    DrawTextW(canvas,question,-1,&area,0x10|0x800|1);SelectObject(canvas,old);
    button(BACK,I_CLOSE,asking==1?207:165,365,54,TR(close),1,0);
    if(asking!=1)button(APPLY,I_TICK,249,365,54,asking==2?TR(quit):TR(save_path),1,0);
}
static void paintMain(void) {
    hitCount=0;
    solid(rect(0,0,WIN_W,WIN_H),ui.bg);
    if(asking){questionView();overlays();return;}
    switch(page) {
        case PREFS:settingsView();break;
        case GENERAL:generalView();break;
        case LOOK:lookView();break;

        case LIBRARY:libraryView();break;
        case PICTURE:pictureView();break;
        case CONFIRM:confirmView();break;
        case MIXLIST:mixerView();break;
        case SHORTCUTS:keysView();break;
        case RECORD:recordView();break;
        default:homeView();break;
    }
    overlays();
}
static void present(H h) {
    int isPop=h==popup;
    setBasis(isPop);
    Surface *s=surfaces+isPop;
    if(makeSurface(s,canvasW,canvasH)) {
        canvas=s->dc;
        if(isPop)paintPopup();else paintMain();
        GdiFlush();
        smoothEdges(s->bits,canvasW,canvasH,px(isPop?ui.pr:ui.r));
        if(!isPop)crossfade(s);
        Point zero={0,0},size={canvasW,canvasH};
        Blend mode={0,0,(BYTE)(((isPop?ui.po:ui.opacity)*255+50)/100),1};
        UpdateLayeredWindow(h,0,0,&size,canvas,&zero,0,&mode,2);
    }
    setBasis(0);
}
static void paintWindow(H h) {
    Paint ps;BeginPaint(h,&ps);
    present(h);EndPaint(h,&ps);
}
