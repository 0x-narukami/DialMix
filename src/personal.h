#pragma once
static int face(int id,int bg);
static int originalOverride;
static int popupTab,customRadius[2],libOffset,libCount,libIds[CAPACITY];
static W draftName[49],searchText[80];
static Path fieldText,originalText;
static int limits[6][2]={{352,950},{348,920},{0,50},{170,700},{48,210},{0,70}};
static const Str prefs[]={L"Width",L"Height",L"Radius",L"ToastWidth",L"ToastHeight",L"ToastRadius"};
static int baseDims[6],overrides[6],draftDims[6];
static int mainCorners[]={0,10,26,44},popCorners[]={0,8,16,30};
static int *dimensionsUi[]={&ui.w,&ui.h,&ui.r,&ui.pw,&ui.ph,&ui.pr};
static int fieldSlot(int id){return (popupTab?3:0)+id-WIDTH;}
static int chosenDim(int i){return draftDims[i]<0?baseDims[i]:draftDims[i];}
static Str shownName(void){return page==LOOK?(*draftName?draftName:title):brand;}
static void copyBase(void) {
    for(int i=0;i<6;++i)baseDims[i]=*dimensionsUi[i];
}
static void applySizes(int draft) {
    for(int i=0;i<6;++i) {
        int n=(draft?draftDims:overrides)[i];
        *dimensionsUi[i]=n<0?baseDims[i]:n;
    }
}
static void loadLook(void) {
    copyBase();
    if(readText(settings,L"DisplayTitle",input) && *input && length(input)<COUNT(brand))SET(brand,input);
    for(int i=0;i<6;++i) {
        int v=(int)readNumber(prefs[i],0xffffffff);
        overrides[i]=v>=limits[i][0] && v<=limits[i][1]?v:-1;
    }
    applySizes(0);
}
static void showSample(void) {
    if(page!=LOOK || !ready || !IsWindowVisible(window))return;
    Rect r;
    if(!GetWindowRect(window,&r))return;
    MonitorInfo m={sizeof(m),{0},{0},0};
    if(!GetMonitorInfoW(MonitorFromWindow(window,2),&m))return;
    int x=clamp((r.left+r.right-popW)/2,m.work.left,m.work.right-popW);
    int y=r.bottom+px(10);
    if(y+popH>m.work.bottom)y=r.top-popH-px(10);
    if(y<m.work.top){y=m.work.bottom-popH;x=r.right+popW<m.work.right?r.right:m.work.left;}
    if(!IsWindowVisible(popup))present(popup);
    SetWindowPos(popup,(H)(S)-1,x,y,popW,popH,0x50);
    InvalidateRect(popup,0,0);
    SetTimer(popup,DISMISS,2100,0);
}
static void previewLook(int resize) {
    applySizes(1);
    if(resize)layout(0);
    if(popupTab || photoChange || fieldId==CAPTION)showSample();
    InvalidateRect(window,0,0);
}
static int cornerMode(void) {
    if(!customRadius[popupTab])for(int i=0;i<4;++i)
        if(chosenDim(fieldSlot(RADIUS))==(popupTab?popCorners:mainCorners)[i])return i;
    return 4;
}
static void startLook(void) {
    SET(draftName,brand);popupTab=themeTab=0;draftShape=mainShape;draftApps=allShape;
    for(int i=0;i<6;++i)draftDims[i]=overrides[i];
    for(int i=0;i<2;++i)customRadius[i]=readNumber(i?L"CustomToast":L"CustomMain",0)==1;
    go(LOOK);
}
static void saveLook(void) {
    if(converting)return;
    if(!commitImage(logoFile)){flash(TR(save_icon_failed));return;}
    W *s=draftName;
    while(*s==' ')++s;
    U n=length(s);while(n && s[n-1]==' ')s[--n]=0;
    Str text=*s?s:title;
    U pos=0;
    while(brand[pos] && text[pos]==brand[pos])++pos;
    int ok=brand[pos]==text[pos] || writeText(settings,L"DisplayTitle",text);
    SET(brand,text);SET(draftName,brand);
    for(int i=0;i<6;++i) {
        overrides[i]=draftDims[i];ok&=writeNumber(prefs[i],(U)overrides[i]);
    }
    ok&=writeNumber(L"CustomMain",customRadius[0]);ok&=writeNumber(L"CustomToast",customRadius[1]);
    int logoChanged=photoChange || mainShape!=draftShape;
    if(allShape!=draftApps){ok&=putShape(-1,draftApps);refreshMasks();}
    if(mainShape!=draftShape)ok&=putShape(-2,draftShape);
    discardImage();
    if(logoChanged)updateBrand();
    else {SetWindowTextW(window,brand);refresh();}
    applySizes(0);layout(0);showSample();
    flash(ok?TR(look_saved):TR(partial_save));
}
static int containsName(Str text,Str query) {
    if(!*query)return 1;
    int n=(int)length(query),end=(int)length(text)-n;
    for(int i=0;i<=end;++i)if(CompareStringOrdinal(text+i,n,query,n,1)==2)return 1;
    return 0;
}
static void filterLibrary(void) {
    libCount=libOffset=0;
    for(U i=0;i<catalogSize;++i) {
        W name[260];formatName(catalog[i],name);
        if(*catalog[i] && containsName(name,searchText))libIds[libCount++]=(int)i;
    }
}
static void openLibrary(void) {
    pollMixer();
    for(U i=0;i<COUNT(names);++i)if(*history[i])catalogId(history[i],1);
    for(U i=0;i<MAX_KEYS;++i)if(links[i].chord)catalogId(links[i].path,1);
    if(*selection)catalogId(selection,1);
    searchText[0]=0;filterLibrary();go(LIBRARY);
}
static int readFieldNumber(void) {
    if(fieldId>=INDEX)return positive(fieldText,1,(int)appCount);
    int i=fieldSlot(fieldId);
    return positive(fieldText,limits[i][0],limits[i][1]);
}
static void changeField(void) {
    if(!typing || !fieldId)return;
    notice=0;
    GetWindowTextW(entry,fieldText,PATH_CAP);
    if(fieldId==CAPTION){SET(draftName,fieldText);showSample();}
    else if(fieldId==SEARCH){SET(searchText,fieldText);filterLibrary();}
    else if(fieldId>=WIDTH && fieldId<=RADIUS) {
        int v=readFieldNumber();
        if(v>=0){draftDims[fieldSlot(fieldId)]=v;SetTimer(window,RESIZE,125,0);}
    }
    InvalidateRect(window,0,0);
}
static void startField(int id) {
    if(typing)return;
    fieldId=id;typing=1;suspendKeys();
    if(id>=WIDTH && id<=RADIUS)originalOverride=draftDims[fieldSlot(id)];
    if(id==EDIT)SET(originalText,selection);
    else if(id==CAPTION)SET(originalText,draftName);
    else if(id==SEARCH)SET(originalText,searchText);
    else number(originalText,PATH_CAP,id>=INDEX?id-INDEX+1:chosenDim(fieldSlot(id)));
    SendMessageW(entry,0xc5,id==EDIT?PATH_CAP-1:id==SEARCH?79:id==CAPTION?48:32,0);
    SET(fieldText,originalText);
    SetWindowTextW(entry,originalText);
    if(id>=WIDTH && id<=RADIUS)draftDims[fieldSlot(id)]=originalOverride;
    ShowWindow(entry,5);SetFocus(entry);
    SendMessageW(entry,0xb1,0,-1);
    InvalidateRect(window,0,0);
}
static int endField(int save) {
    if(!typing)return 1;
    int id=fieldId,num=0;
    if(id>=INDEX || (id>=WIDTH && id<=RADIUS)) {
        num=readFieldNumber();
        if(id>=INDEX && num<0)save=0;
        if(save && num<0) {
            flash(id>=INDEX?TR(number_help):TR(range_help));
            SendMessageW(entry,0xb1,0,-1);return 0;
        }
    }
    KillTimer(window,RESIZE);
    if(id==CAPTION){SET(draftName,save?fieldText:originalText);showSample();}
    if(id==SEARCH && !save){SET(searchText,originalText);filterLibrary();}
    if(id>=WIDTH && id<=RADIUS) {
        int i=fieldSlot(id);
        draftDims[i]=save && !samePath(originalText,fieldText)?num:originalOverride;
        previewLook(id!=RADIUS);
    }
    fieldId=typing=0;
    if(id==EDIT && !save)SET(selection,originalText);
    ShowWindow(entry,0);SetFocus(window);
    SendMessageW(entry,0xc5,PATH_CAP-1,0);
    SetWindowTextW(entry,selection);updateDirty();syncKeys();
    if(id>=INDEX && save) {
        notice=0;
        listOffset=clamp(listOffset,max2(0,num-PER_MIX),num-1);
        moveRow(id-INDEX,dm_position(id-INDEX,num,appCount),1);
    }
    InvalidateRect(window,0,0);return 1;
}
static void textBox(int id,int x,int y,int w,int h,Str text,Str hint,int center) {
    int active=typing && id==fieldId;
    int invalid=active && (id>=INDEX || (id>=WIDTH && id<=RADIUS)) && *fieldText && readFieldNumber()<0;
    int radius=id>=INDEX?5:12;
    int bg=blend(ui.card,ui.accent,8);
    if(active) {
        box(x,y,w,h,radius,invalid?ui.danger:ui.accent);
        box(x+1,y+1,w-2,h-2,radius-1,ui.card);
    } else box(x,y,w,h,radius,face(id,bg));
    int pad=center?2:10;
    if(!active) {
        label(x+pad,y,w-pad*2,h,small,*text?ui.text:ui.secondary,*text?text:hint,center);
        return;
    }
    U a=0,b=0;
    SendMessageW(entry,0xb0,(P)&a,(S)&b);
    U len=length(fieldText);
    a=a<len?a:len;b=b<len?b:len;
    H old=SelectObject(canvas,small);
    Rect area=rect(x+pad,y,w-pad*2,h);
    Point pos={0},end={0},all={0};
    GetTextExtentPoint32W(canvas,fieldText,(int)a,&pos);
    GetTextExtentPoint32W(canvas,fieldText,(int)b,&end);
    GetTextExtentPoint32W(canvas,fieldText,(int)len,&all);
    int width=area.right-area.left,offset=max2(0,end.x-width+3);
    int left=area.left+(center?max2(0,(width-all.x)/2):0);
    Rect mark={max2(area.left,left+pos.x-offset),area.top+unit(4),
               min2(area.right,left+end.x-offset+max2(1,unit(1))),area.bottom-unit(4)};
    if(mark.right>mark.left)solid(mark,a==b?ui.accent:blend(ui.card,ui.accent,24));
    SetBkMode(canvas,1);SetTextColor(canvas,bgr(ui.text));
    area.left=left-offset;
    int saved=SaveDC(canvas);
    IntersectClipRect(canvas,sx(x+pad),area.top,area.right,area.bottom);
    area.right=max2(area.right,area.left+all.x+10);
    DrawTextW(canvas,fieldText,-1,&area,0x20|0x4|0x800);
    RestoreDC(canvas,saved);
    SelectObject(canvas,old);
}
