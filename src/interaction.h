#pragma once
static void checkMotion(void) {
    if(displayed<0 || status.level<0 || !IsWindowVisible(window) || page!=HOME)displayed=status.level;
    if(displayed!=status.level)SetTimer(window,ANIMATE,16,0);
}
static void flushVolume(void) {
    KillTimer(window,LIVE);
    int val=pendingVolume;
    pendingVolume=-1;
    if(val<0 || !*target)return;
    Change change={0,val,val};
    status=scan(target,0,&change);
    refresh();
}
static void dragLevel(int x,int now) {
    if(status.level<0)return;
    int val=(clamp(x-72,0,324)*100+162)/324;
    if(val!=status.level || pendingVolume>=0) {
        if(pendingVolume<0)SetTimer(window,LIVE,16,0);
        pendingVolume=val;
    }
    if(!now)displayed=val;
    if(now)flushVolume();
    InvalidateRect(window,0,0);
}
static void animate(void) {
    moving=0;
    for(int i=0;i<MAX_APPS;++i)if(shiftY[i]) {
        shiftY[i]=shiftY[i]*2/3;if(shiftY[i])moving=1;
    }
    if(pendingVolume<0 && displayed!=status.level) {
        int d=status.level-displayed;
        displayed+=d>0?(d+2)/3:(d-2)/3;
    }
    if(!moving && displayed==status.level)KillTimer(window,ANIMATE);
    InvalidateRect(window,0,0);
}
static void dragRadius(int x) {
    int i=fieldSlot(RADIUS);
    draftDims[i]=(clamp(x-130,0,207)*limits[i][1]+103)/207;
    previewLook(0);
}
static void dragRow(int y) {
    if(drag<0)return;
    dragY=y;
    int dest=clamp(listOffset+(clamp(y-dragBias+26,79,396)-79)/53,0,(int)appCount-1);
    while(dropAt!=dest) {
        int dir=dropAt<dest?1:-1;
        int idx=dir>0?(dropAt<drag?dropAt:dropAt+1):(dropAt>drag?dropAt:dropAt-1);
        if(idx>=0 && idx<(int)appCount)shiftY[mixIds[idx]]=53*dir;
        dropAt+=dir;moving=1;SetTimer(window,ANIMATE,16,0);
    }
    InvalidateRect(window,0,0);
}
static void stopDrag(int commit) {
    KillTimer(window,SCROLL_ROWS);
    if(drag<0)return;
    int old=drag;drag=-1;
    if(commit)moveRow(old,dropAt,0);
    else for(int i=0;i<MAX_APPS;++i)shiftY[i]=0;
    InvalidateRect(window,0,0);
}
static void autoScroll(void) {
    if(drag<0)return;
    int d=dragY<100?-1:dragY>376?1:0;
    int off=clamp(listOffset+d,0,max2(0,(int)appCount-PER_MIX));
    if(off!=listOffset){listOffset=off;dragRow(dragY);}
}
static void pickPhoto(int id) {
    if(id<0 || id>=(int)catalogSize){flash(TR(list_full));return;}
    pictureId=id;draftShape=getShape(id);go(PICTURE);
}
static void resetPictures(void) {
    static Path file;
    int ok=1;
    if(*iconsDir)for(U i=0;i<catalogSize;++i) {
        photoFile((int)i,file);
        if(pathExists(file) && !DeleteFileW(file))ok=0;
    }
    putShape(-1,0);for(U j=0;j<catalogSize;++j)if(getShape(j)!=-1)putShape(j,-1);
    freeIcons();go(LIBRARY);flash(ok?TR(restored_icons):TR(remove_icons_failed));
}
static void savePhoto(int reset) {
    if(converting || pictureId<0 || pictureId>=(int)catalogSize)return;
    static Path file;photoFile(pictureId,file);
    if(reset){discardImage();photoChange=-1;}
    if(!commitImage(file)){flash(TR(save_icon_failed));return;}
    int saved=putShape(pictureId,reset?-1:draftShape);
    discardImage();forgetIcon(catalog[pictureId]);go(LIBRARY);
    if(!saved)flash(TR(save_shape_failed));
    flash(reset?TR(icon_restored):TR(icon_saved));
}
static int panelCommand(int cmd) {
    if((cmd>=SHAPE_OPT && cmd<SHAPE_OPT+4) || (cmd>=APP_OPT && cmd<APP_OPT+3)){
        int app=cmd<SHAPE_OPT,pos=cmd-(app?APP_OPT:SHAPE_OPT);
        int *value=app?&draftApps:&draftShape;
        *value=pos==3?-1:pos==2?100+shapeRadius(*value):pos;
        InvalidateRect(window,0,0);return 1;
    }
    if(cmd>=PICK && cmd<PICK+CAPACITY && page==LIBRARY){pickPhoto(cmd-PICK);return 1;}
    if(cmd>=INDEX && cmd<INDEX+(int)appCount && page==MIXLIST && manual) {
        startField(cmd);return 1;
    }
    if(cmd>=CORNER && cmd<=CORNER+4 && page==LOOK) {
        int i=cmd-CORNER;customRadius[popupTab]=i==4;
        if(i<4)draftDims[fieldSlot(RADIUS)]=(popupTab?popCorners:mainCorners)[i];
        previewLook(0);return 1;
    }
    switch(cmd) {
    case TAB_THEME:case TAB_WINDOWS:themeTab=cmd==TAB_WINDOWS;break;
    case GENERAL_PAGE:go(GENERAL);break;

    case LOOK_PAGE:startLook();break;
    case LIB_PAGE:openLibrary();break;
    case HAND_MODE:case AUTO_MODE:
        manual=cmd==HAND_MODE;writeNumber(L"Manual",manual);orderRows();break;
    case RESET_ORDER:
        for(U i=0;i<catalogSize;++i)userOrder[i]=i;
        saveRanks(userOrder);orderRows();flash(TR(order_reset));break;

    case SEARCH:case WIDTH:case HEIGHT:case CAPTION:case RADIUS:startField(cmd);break;
    case RESET_CAPTION:SET(draftName,title);showSample();break;
    case MAIN_SIZE:case POP_SIZE:popupTab=cmd==POP_SIZE;if(popupTab)showSample();else ShowWindow(popup,0);break;
    case DEFAULT_SIZE:draftDims[fieldSlot(WIDTH)]=draftDims[fieldSlot(HEIGHT)]=-1;previewLook(1);break;
    case RESET_LOOK:
        if(!converting) {
            SET(draftName,title);discardImage();photoChange=-1;draftShape=draftApps=0;
            for(int i=0;i<6;++i)draftDims[i]=-1;
            customRadius[0]=customRadius[1]=0;previewLook(1);
        }
        break;
    case RESTORE:
        if(converting)break;
        if(page==LOOK){discardImage();photoChange=-1;draftShape=0;showSample();}
        else if(page==PICTURE)savePhoto(1);
        break;
    case REPLACE:importImage();break;
    case RESET_ICONS:go(CONFIRM);break;
    case SILENCE:
        if(status.level>=0) {
            flushVolume();status=sessionsFor(target,0,0,-2);refresh();
        }
        break;
    case APPLY:
        if(page==LOOK)saveLook();
        else if(page==PICTURE)savePhoto(0);
        else if(page==CONFIRM)resetPictures();
        else return 0;
        break;
    default:return 0;
    }
    InvalidateRect(window,0,0);return 1;
}
