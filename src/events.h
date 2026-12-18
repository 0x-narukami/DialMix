#pragma once
#include "interaction.h"
static int cursorX(S lp){return (short)(lp&65535)*WIN_W/frameW;}
static int cursorY(S lp){return (short)((lp>>16)&65535)*WIN_H/frameH;}
static void clearHover(void) {
    KillTimer(window,TIP);
    hover=pressed=tooltip=focusId=0;
}
static void go(int dest) {
    int wasEdit=typing || page==RECORD;
    if(page!=dest)beginTransition();
    if(typing)endField(0);
    stopDrag(0);flushVolume();
    if(page==LOOK && dest!=LOOK) {
        ShowWindow(popup,0);discardImage();applySizes(0);layout(0);
    }
    if(page==PICTURE && dest!=PICTURE)discardImage();
    if(page==MIXLIST && dest!=MIXLIST) {
        KillTimer(window,MIX_POLL);moving=0;
        for(int i=0;i<MAX_APPS;++i)shiftY[i]=0;
    }
    if(dest==MIXLIST)SetTimer(window,MIX_POLL,1800,0);
    clearHover();notice=0;hitCount=0;page=dest;
    if(IsWindowVisible(window))SetFocus(window);
    if(wasEdit || dest==RECORD)syncKeys();
    InvalidateRect(window,0,0);
}
static void beginRecord(Str path,int index) {
    if(!isExe(path))return;
    if(index<0) {
        for(int i=0;i<MAX_KEYS;++i)if(links[i].chord && samePath(links[i].path,path)) {index=i;break;}
        if(index<0)for(int i=0;i<MAX_KEYS;++i)if(!links[i].chord) {index=i;break;}
    }
    if(index<0) {flash(TR(shortcuts_full));return;}
    editing=index;SET(bindPath,path);
    held=captured=0;captureError=0;
    go(RECORD);
}
static void back(void) {
    if(drag>=0){stopDrag(0);pressed=0;ReleaseCapture();return;}
    if(typing){endField(0);return;}
    if(page==LOOK || page==GENERAL || page==LIBRARY){go(PREFS);return;}
    if(page==PICTURE || page==CONFIRM){go(LIBRARY);return;}
    if(page==HOME){toTray();return;}
    if(page==RECORD || (page==MIXLIST && mixerForKeys))go(SHORTCUTS);
    else if(page==SHORTCUTS)go(fromPage);
    else go(HOME);
}
static void loadMixer(int forKeys) {
    mixerForKeys=forKeys;
    listOffset=0;
    pollMixer();
    go(MIXLIST);refresh();
}
static void scroll(int delta) {
    if(heldRows() || asking)return;
    if(page==LIBRARY)libOffset=clamp(libOffset+delta,0,max2(0,libCount-PER_LIBRARY));
    else if(page==SHORTCUTS)keysOffset=clamp(keysOffset+delta,0,max2(0,(int)linkCount()-PER_KEYS));
    else if(page==MIXLIST)listOffset=clamp(listOffset+delta,0,max2(0,(int)appCount-PER_MIX));
    else return;
    clearHover();hitCount=0;InvalidateRect(window,0,0);
}
static void changeStep(int n) {
    U next=(U)clamp(n,1,10);
    if(next==step)return;
    step=next;
    writeNumber(L"Step",step);
    InvalidateRect(window,0,0);
}
static void dragStep(int x) {changeStep(1+(clamp(x-47,0,374)*9+187)/374);}
static void applyTheme(int flip) {
    if(flip) {dark=!dark;writeNumber(L"Dark",(U)dark);}
    themeState=readStyle();
    copyBase();applySizes(page==LOOK);clearHover();layout(0);
    flash(!themeState?TR(css_missing):
          themeState==2?TR(css_partial):
          flip?(dark?TR(dark_theme):TR(light_theme)):TR(look_updated));
}
static void refreshLanguage(int previous){
    notice=translatedRef(notice,previous);
    question=translatedRef(question,previous);
    captureError=translatedRef(captureError,previous);
    tooltip=hover=0;
    KillTimer(window,TIP);
    if(entry)SendMessageW(entry,0x1501,0,(S)TR(path_example));
    if(popup && IsWindowVisible(popup))InvalidateRect(popup,0,0);
    refresh();
}
static void action(int cmd) {
    if(!ready || !cmd)return;
    tooltip=0;notice=0;
    if(asking) {
        int kind=asking;asking=0;
        if(cmd==APPLY && kind==2){DestroyWindow(window);return;}
        if(cmd==APPLY && kind==3){go(HOME);activatePath(unverified);}
        InvalidateRect(window,0,0);return;
    }
    if(typing && cmd!=BACK && cmd!=PENCIL && cmd!=HIDE) {
        if(!endField(1))return;
    }
    if(page==GENERAL && cmd>=LANGUAGE_FIRST && cmd<LANGUAGE_FIRST+LANG_COUNT){
        int previous=language;
        if(cmd-LANGUAGE_FIRST==previous)return;
        if(!setLanguage(cmd-LANGUAGE_FIRST,1)){flash(TR(language_fail));return;}
        refreshLanguage(previous);
        return;
    }
    if(panelCommand(cmd))return;
    if(cmd>=AUDIO && cmd<AUDIO+(int)appCount && page==MIXLIST) {
        Str path=apps[cmd-AUDIO].path;
        if(mixerForKeys)beginRecord(path,-1);
        else {go(HOME);activatePath(path);}
        return;
    }
    if(cmd>=CHANGE && cmd<CHANGE+MAX_KEYS && page==SHORTCUTS) {
        int idx=cmd-CHANGE;
        if(links[idx].chord)beginRecord(links[idx].path,idx);
        return;
    }
    if(cmd>=REMOVE && cmd<REMOVE+MAX_KEYS && page==SHORTCUTS) {
        U idx=(U)(cmd-REMOVE);
        if(links[idx].chord && storeLink(idx,L"",0)) {
            syncKeys();scroll(0);flash(TR(binding_removed));
        } else flash(TR(binding_remove_failed));
        return;
    }
    switch(cmd) {
    case GEAR:go(PREFS);break;
    case BACK:back();break;
    case PAUSE:if(*target)toggle(dm_toggle(enabled,-1));break;
    case PAUSE_KEY:editing=PAUSE_ID;held=captured=0;bindPath[0]=0;captureError=0;go(RECORD);break;
    case CLEAR_PAUSE:
        if(storeLink(PAUSE_ID,L"",0)){if(!enabled)stop();syncKeys();flash(TR(pause_removed));}
        break;
    case CANCEL_RESET:go(LIBRARY);break;
    case FINISH_PATH:apply();break;
    case MIXER:loadMixer(page==SHORTCUTS);break;
    case REFRESH:retryMissingIcons();pollMixer();refresh();break;
    case BROWSE:
        if(browse()) {
            if(page==LIBRARY){int id=catalogId(chosen,1);filterLibrary();pickPhoto(id);}
            else if(page==SHORTCUTS)beginRecord(chosen,-1);
            else choose(chosen);
        }
        break;
    case PENCIL:
        if(typing){back();break;}
        clearHover();startField(EDIT);
        break;
    case KEYS:fromPage=page;keysOffset=0;go(SHORTCUTS);break;
    case NEWKEY:if(*target)beginRecord(target,-1);break;
    case NEXT:case PREV:scroll((cmd==NEXT?1:-1)*(page==MIXLIST?PER_MIX:page==LIBRARY?PER_LIBRARY:PER_KEYS));break;
    case APPLY:
        if(page==RECORD) {
            if(!captureError && captured && commitKey()) {
                if(editing==PAUSE_ID){
                    go(SHORTCUTS);
                    if(!enabled && *target)toggle(0);
                    flash(TR(pause_saved));break;
                }
                int row=0;
                for(int i=0;i<editing;++i)if(links[i].chord)++row;
                keysOffset=clamp(row,0,max2(0,(int)linkCount()-PER_KEYS));
                go(SHORTCUTS);
                if(!*target)activatePath(bindPath);
                flash(registered[editing]<0?TR(busy):TR(keys_saved));
            }
        } else if(page==HOME && *selection)apply();
        break;
    case LESS:case MORE:adjust(cmd==LESS?-1:1,0);break;
    case OSD:
        showOsd=!showOsd;writeNumber(L"OSD",(U)showOsd);
        if(!showOsd)ShowWindow(popup,0);
        break;
    case LOGIN:
        if(setLogin(!loginOn))loginOn=!loginOn;
        else warn(TR(login_failed));
        break;
    case STYLE:editStyle();break;
    case RELOAD:case STANDARD_STYLE:
        writeNumber(dark?L"StockDark":L"StockLight",cmd==STANDARD_STYLE);applyTheme(0);break;
    case NIGHT:applyTheme(1);break;
    case HIDE:if(page==CONFIRM)go(LIBRARY);else toTray();break;
    }
    InvalidateRect(window,0,0);
}
static void hotkey(int id,U combo) {
    if(asking || (!enabled && id!=PAUSE_ID) || ignoreHotkeys || id<0 || id>=SLOTS || !IsWindowEnabled(window))return;
    U k=links[id].chord;
    if(!k || combo!=k || registered[id]<=0)return;
    if(id==PAUSE_ID){action(PAUSE);return;}
    activatePath(links[id].path);
    if(IsWindowVisible(window)) {
        if(page!=HOME)go(HOME);
        flash(TR(switched));
    } else showPopup();
}
static void keyboardFocus(int delta) {
    if(hitCount<=0)return;
    int i=-1;
    for(int j=0;j<hitCount;++j)if(hits[j].id==focusId)i=j;
    if(i<0)i=delta>0?-1:0;
    focusId=hits[(i+delta+hitCount)%hitCount].id;
    hover=tooltip=0;InvalidateRect(window,0,0);
}
static int handleKey(Msg *m) {
    if(!ready || (m->hwnd!=window && m->hwnd!=entry))return 0;
    int down=m->msg==0x100 || m->msg==0x104;
    if(!down && m->msg!=0x101 && m->msg!=0x105)return 0;
    U k=(U)m->wp;
    int repeat=(int)((m->lp>>30)&1);
    if(asking && down && k==27){action(BACK);return 1;}
    if(k==27 && down) {if(!repeat)back();return 1;}
    if(page==RECORD) {
        recordKey(k,down,repeat);
        return 1;
    }
    if(!down)return 0;
    if(typing) {
        if(k==13 || k==9) {
            int id=fieldId;
            if(endField(1) && id==EDIT && k==13)action(APPLY);
            return 1;
        }
        if((fieldId>=INDEX || (fieldId>=WIDTH && fieldId<=RADIUS)) && !(GetKeyState(17)&0x8000)) {
            if(k!=8 && k!=46 && k!=35 && k!=36 && k!=37 && k!=39 &&
               !((k>=48 && k<=57 && !(GetKeyState(16)&0x8000)) || (k>=96 && k<=105)) && k!=18 && k!=16)return 1;
        }
        InvalidateRect(window,0,0);
        return 0;
    }
    if(k==9) {keyboardFocus(GetKeyState(16)&0x8000?-1:1);return 1;}
    if(k==13 || k==32) {
        if(!repeat)action(focusId?focusId:page==HOME?APPLY:0);
        return 1;
    }
    if(page==GENERAL && focusId>=LANGUAGE_FIRST && focusId<LANGUAGE_FIRST+LANG_COUNT && (k==37 || k==39)){
        int next=(language+(k==39?1:LANG_COUNT-1))%LANG_COUNT;
        focusId=LANGUAGE_FIRST+next;action(focusId);return 1;
    }
    if(page==GENERAL && (k==37 || k==39)) {changeStep((int)step+(k==39?1:-1));return 1;}
    if(page==MIXLIST || page==SHORTCUTS || page==LIBRARY) {
        if(k==33 || k==34){action(k==34?NEXT:PREV);return 1;}
        if(k==38 || k==40){keyboardFocus(k==40?1:-1);return 1;}
    }
    return 0;
}
static void mouseMove(int x,int y) {
    if(!tracking) {
        TrackMouse t={sizeof(t),2,window,0};
        tracking=TrackMouseEvent(&t);
    }
    if(drag>=0){dragRow(y);return;}
    if(pressed==TRACK){dragLevel(x,0);return;}
    if(pressed==SHAPE_SLIDE || pressed==APP_SLIDE){slideShape(pressed,x);return;}
    if(pressed==ARC){dragRadius(x);return;}
    if(pressed==STEP) {dragStep(x);return;}
    int id=hitAt(x,y);
    if(hover!=id || focusId) {
        hover=id;tooltip=focusId=0;KillTimer(window,TIP);
        if(id && !pressed)SetTimer(window,TIP,480,0);
        InvalidateRect(window,0,0);
    }
    if(id)SetCursor(LoadCursorW(0,RESOURCE(32649)));
}
static S proc(H h,U msg,P wp,S lp) {
    if(taskbarCreated && msg==taskbarCreated && h==window && ready) {addTray();return 0;}
    switch(msg) {
    case ONLANGUAGE:
        if(h==window && ready){
            int previous=language;
            loadLanguage();
            if(previous!=language)refreshLanguage(previous);
        }
        return 0;
    case ONCONFIG:
        if(h==window && ready){
            if(typing || drag>=0 || pressed==TRACK || page==RECORD){SetTimer(h,200,350,0);return 0;}
            loadSettings();loadOrder();loadKeys();stage(target);pollMixer();
            if(page==PICTURE && ((U)pictureId>=catalogSize || !*catalog[pictureId])){
                discardImage();go(LIBRARY);
            }
            if(page==LIBRARY || page==PICTURE || page==CONFIRM){
                int previous=libOffset;
                filterLibrary();
                libOffset=clamp(previous,0,max2(0,libCount-PER_LIBRARY));
            }
            toggle(*target && readNumber(L"Enabled",1));refresh();
        }
        return 0;
    case ONFOCUS:if(ready && h==window)trackFocus((H)lp);return 0;
    case ONIMAGE:if(ready && h==window && worker)finishImport((int)wp);return 0;
    case 0x2e0:
        if(ready && h==window && (wp&65535)>=72 && (wp&65535)<=768) {
            dpi=(U)(wp&65535);
            Rect *area=(Rect*)lp;
            if(area)SetWindowPos(h,0,area->left,area->top,0,0,0x15);
            layout(0);updateBrand();
        }
        return 0;
    case 0x84:if(h==popup)return -1;break;
    case 0x14:return 1;
    case 0x0f:
        if(ready){paintWindow(h);return 0;}
        break;
    case 0x133:
        SetBkColor((H)wp,bgr(ui.card));SetTextColor((H)wp,bgr(ui.text));return (S)editBrush;
    case 0x111:
        if(ready && (wp&65535)==EDIT && ((wp>>16)&65535)==0x300)updateDirty();
        return 0;
    case 0x200:
        if(ready && h==window)mouseMove(cursorX(lp),cursorY(lp));
        return 0;
    case 0x2a3:
        if(h==window) {hover=tooltip=tracking=0;KillTimer(h,TIP);InvalidateRect(h,0,0);}
        return 0;
    case 0x201:
        if(h==window && ready) {
            finishTransition();
            int x=cursorX(lp),y=cursorY(lp),id=hitAt(x,y);
            focusId=tooltip=0;KillTimer(h,TIP);
            if(typing && id!=fieldId && (fieldId>=INDEX || (id!=PENCIL && id!=BACK && id!=HIDE))) {
                int previous=fieldId;
                if(!endField(id!=RESET_LOOK && id!=DEFAULT_SIZE))return 0;
                if(previous>=INDEX && (id>=AUDIO || !id))return 0;
                if(previous==EDIT && id!=FINISH_PATH && id!=MIXER && id!=BROWSE){apply();return 0;}
            }
            if(!id && y<70) {
                ReleaseCapture();SendMessageW(h,0xa1,2,0);
                return 0;
            }
            if(id) {
                pressed=id;SetCapture(h);
                if(id==STEP)dragStep(x);
                if(id==TRACK)dragLevel(x,1);
                if(id==SHAPE_SLIDE || id==APP_SLIDE)slideShape(id,x);
                if(id==ARC)dragRadius(x);
                if(id>=GRIP && id<GRIP+(int)appCount && page==MIXLIST && manual) {
                    drag=dropAt=id-GRIP;dragY=y;dragBias=y-79-(drag-listOffset)*53;
                    SetTimer(window,SCROLL_ROWS,125,0);
                }
                InvalidateRect(h,0,0);
            }
        }
        return 0;
    case 0x202:
        if(h==window && ready && pressed) {
            int cmd=pressed;
            int x=cursorX(lp),y=cursorY(lp);
            int wasDrag=drag>=0;
            if(wasDrag){dragRow(y);stopDrag(1);}
            pressed=0;ReleaseCapture();
            if(wasDrag)return 0;
            if(cmd==TRACK)dragLevel(x,1);
            else if(cmd==SHAPE_SLIDE || cmd==APP_SLIDE)slideShape(cmd,x);
            else if(cmd==ARC)dragRadius(x);
            else if(cmd==STEP)dragStep(x);
            else if(hitAt(x,y)==cmd)action(cmd);
            InvalidateRect(h,0,0);
        }
        return 0;
    case 0x215:
        if(h==window){stopDrag(0);pressed=0;InvalidateRect(h,0,0);}
        break;
    case 0x20a:
        if(h==window && ready) {
            int diff=(short)(wp>>16)>0?-1:1;
            Point pos={(short)lp,(short)(lp>>16)};
            int id=ScreenToClient(h,&pos)?hitAt(pos.x*WIN_W/frameW,pos.y*WIN_H/frameH):hover;
            if(id==TRACK && page==HOME && !pressed) {
                wheelPart+=(short)(wp>>16);
                if(wheelPart>=120 || wheelPart<=-120){adjust(wheelPart/120,0);wheelPart%=120;}
            }
            else if(id==STEP && page==GENERAL)changeStep((int)step-diff);
            else scroll(diff);
        }
        return 0;
    case 0x06:
        if(ready && h==window && !(wp&65535)) {
            if(page==RECORD)held=0;
            if(typing && fieldId>=INDEX)endField(1);
            stopDrag(0);clearHover();InvalidateRect(h,0,0);
        }
        break;
    case 0x112:
        if(h==window && (wp&0xfff0)==0xf020) {toTray();return 0;}
        break;
    case 0x10:
        if(h==window && page==CONFIRM){go(LIBRARY);return 0;}
        if(h==window && asking){action(BACK);return 0;}
        if(h==window)toTray();else ShowWindow(h,0);
        return 0;
    case 0x113:
        if(!ready)return 0;
        if(wp==200){KillTimer(h,200);PostMessageW(h,ONCONFIG,0,0);return 0;}
        if(h==window && wp==TRANSIT) {
            if(!IsWindowVisible(window))finishTransition();
            else InvalidateRect(window,0,0);
        } else if(h==window && wp==ANIMATE)animate();
        else if(h==window && wp==SCROLL_ROWS)autoScroll();
        else if(h==window && wp==LIVE)flushVolume();
        else if(h==window && wp==RESIZE) {
            KillTimer(h,RESIZE);if(page==LOOK)previewLook(fieldId!=RADIUS);
        } else if(h==window && wp==CHECKFOCUS)trackFocus(GetForegroundWindow());
        else if(h==window && wp==MIX_POLL && page==MIXLIST && !heldRows()){if(pollMixer())refresh();}
        else if(h==popup && wp==DISMISS) {
            KillTimer(h,DISMISS);ShowWindow(h,0);
        } else if(h==window && wp==POLL && IsWindowVisible(h) && IsWindowEnabled(h) && *target) {
            if((page==HOME || page==GENERAL || page==LOOK) && pressed!=TRACK && pendingVolume<0) {
                static int idle=0;
                Status prev=status;status=scan(target,0,0);
                if(prev.level!=status.level || prev.muted!=status.muted || prev.active!=status.active ||
                   prev.failed!=status.failed || prev.devices!=status.devices){
                    idle=0;SetTimer(window,POLL,300,0);refresh();
                } else if(idle<5 && ++idle==5)SetTimer(window,POLL,700,0);
            }
        } else if(h==window && wp==TIP) {
            KillTimer(h,TIP);tooltip=1;InvalidateRect(h,0,0);
        } else if(h==window && wp==NOTICE) {
            KillTimer(h,NOTICE);notice=0;InvalidateRect(h,0,0);
        } else if(h==window && wp==RETRY && !inTray)addTray();
        return 0;
    case 0x312:
        if(ready && h==window && wp>=KEY_BASE && wp<KEY_BASE+SLOTS) {
            int idx=(int)wp-KEY_BASE;
            U key=links[idx].chord;
            if(registered[idx]==1 && (key&255)==(U)((lp>>16)&65535) && modifier(key>>8)==(U)(lp&15))
                hotkey(idx,key);
        }
        return 0;
    case ONPAIR:
        if(ready && h==window && wp<SLOTS && registered[wp]==2)hotkey((int)wp,(U)lp);
        return 0;
    case ONOPEN:
        if(ready && h==window)showSettings();
        return 0;
    case ONTURN:
        if(h==window && ready && wp==epoch)adjust(lp>0?1:-1,1);
        return 0;
    case ONTRAY:
        if(h==window && ready && IsWindowEnabled(h)) {
            if(lp==0x202)showSettings();
            if(lp==0x205)trayMenu();
        }
        return 0;
    case 0x02:
        if(h==window && !quitting) {
            quitting=1;ready=0;
            if(focusHook)UnhookWinEvent(focusHook);
            suspendKeys();stop();
            if(inTray)Shell_NotifyIconW(2,&tray);
            if(popup)DestroyWindow(popup);
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
