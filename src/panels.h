#pragma once
static void settingsView(void) {
    nav(TR(settings));
    const Str text[]={TR(general),TR(appearance),TR(app_icons),TR(hotkeys)};
    const Str sub[]={TR(about_general),TR(about_appearance),TR(about_icons),TR(about_keys)};
    static const int ids[]={GENERAL_PAGE,LOOK_PAGE,LIB_PAGE,KEYS};
    static const int glyph[]={I_MIX,I_CORNERS,I_IMAGE,I_KEYS};
    for(int i=0;i<4;++i) {
        int y=74+i*94,id=ids[i];
        region(id,20,y,428,82,0);box(20,y,428,82,ui.cr,face(id,ui.card));
        box(35,y+19,44,44,14,blend(ui.card,ui.accent,9));
        symbol(glyph[i],57,y+41,23,ui.ink);
        label(95,y+10,296,33,bold,ui.text,text[i],0);
        label(95,y+40,303,31,small,ui.secondary,sub[i],0);
        symbol(I_RIGHT,417,y+41,17,ui.secondary);
    }
}
static void segment(int id,int x,int y,int w,Str labelText,int on,Str tip) {
    region(id,x,y,w,34,tip);
    box(x,y,w,34,11,on?ui.accent:face(id,blend(ui.card,ui.accent,8)));
    label(x+2,y,w-4,34,small,on?ui.primaryInk:ui.text,labelText,1);
}
static void numberBox(int id,int x,int y,int w,int h,int value) {
    W s[16];number(s,16,value);
    region(id,x,y,w,h,id>=INDEX?TR(edit_position):0);
    textBox(id,x,y,w,h,s,L"",1);
}
static void shapePicker(int y,int app){
    const Str modes[]={TR(square),TR(rounded),TR(radius),TR(default_shape)};
    int compact=page==LOOK,mode=app?draftApps:draftShape;
    int which=mode<0?3:mode>=100?2:mode;
    int width=compact?134:100;
    if(compact)label(36,y-27,which==2?207:386,26,small,ui.secondary,
                       app?TR(apps_shape):TR(logo_shape),0);
    for(int i=0;i<(compact?3:4);++i)
        segment((app?APP_OPT:SHAPE_OPT)+i,35+width*i,y,width-5,modes[i],which==i,0);
    if(which==2){
        int value=shapeRadius(mode),a=compact?250:130,w=compact?125:230;
        int x=a+value*w/50,cy=compact?y-14:y+56;
        if(!compact)label(38,y+40,88,32,small,ui.secondary,TR(radius),0);
        box(a,cy-3,w,7,4,ui.track);
        if(value)box(a,cy-3,x-a,7,4,ui.accent);
        dot(x,cy,18,ui.end);dot(x,cy,12,ui.thumb);
        region(app?APP_SLIDE:SHAPE_SLIDE,a-10,cy-12,w+20,24,TR(percent_radius));
        W num[16];number(num,16,value);ADD(num,L"%");
        label(380,cy-14,50,28,small,ui.ink,num,2);
    } else if(!compact)label(32,y+39,404,34,small,ui.secondary,which==3?TR(using_default):TR(display_mask),1);
}
static void lookView(void) {
    nav(TR(appearance));
    segment(TAB_THEME,20,68,210,TR(theme_icon),!themeTab,0);
    segment(TAB_WINDOWS,238,68,210,TR(windows),themeTab,0);
    if(!themeTab){
        card(20,113,428,65);
        label(37,115,205,31,medium,ui.text,dark?TR(dark_theme):TR(light_theme),0);
        label(37,141,205,29,small,themeState==3?ui.success:themeState==1?ui.secondary:ui.danger,themeState==3?TR(built_in):dark?L"dark.css":L"style.css",0);
        button(NIGHT,dark?I_SUN:I_MOON,239,126,39,dark?TR(light_theme):TR(dark_theme),1,1);
        button(STYLE,I_PEN,289,126,39,TR(edit_css),1,1);
        button(RELOAD,I_RELOAD,339,126,39,TR(reload_css),1,1);
        button(STANDARD_STYLE,I_RESET,389,126,39,TR(stock_theme),1,1);
        card(20,186,428,193);
        brandMark(62,217,50,1);
        button(REPLACE,I_UPLOAD,100,189,29,TR(upload_logo),!converting,1);
        button(RESTORE,I_RESET,100,219,29,TR(restore_shape),!converting,1);
        label(145,188,281,22,small,ui.secondary,converting?TR(image_progress):TR(app_name),0);
        region(CAPTION,143,210,239,34,0);
        textBox(CAPTION,143,210,239,34,draftName,title,0);
        button(RESET_CAPTION,I_RESET,392,210,34,TR(restore_dialmix),1,1);
        shapePicker(271,0);
        shapePicker(335,1);
    } else {
    card(20,113,428,266);
    label(36,119,389,36,medium,ui.text,TR(size_shape),0);
    segment(MAIN_SIZE,34,167,196,TR(main_window),!popupTab,0);
    segment(POP_SIZE,238,167,196,TR(tray_window),popupTab,0);
    label(36,211,76,37,small,ui.secondary,TR(width),0);
    numberBox(WIDTH,107,211,78,37,chosenDim(fieldSlot(WIDTH)));
    label(206,211,74,37,small,ui.secondary,TR(height),0);
    numberBox(HEIGHT,273,211,78,37,chosenDim(fieldSlot(HEIGHT)));
    button(DEFAULT_SIZE,I_RESET,397,212,36,TR(theme_sizes),1,1);
    if(fieldId==WIDTH || fieldId==HEIGHT)
        label(36,250,391,22,small,ui.secondary,popupTab?TR(popup_bounds):TR(window_bounds),0);
    else label(36,250,391,22,small,ui.secondary,TR(corners),0);
    const Str levels[]={TR(square),TR(slight),TR(round),TR(strong),TR(custom)};
    const Str tips[]={TR(square_corners),TR(slight_corners),TR(round_corners),TR(extra_rounded),TR(custom_radius)};
    int mode=cornerMode(),value=chosenDim(fieldSlot(RADIUS));
    for(int i=0;i<5;++i)segment(CORNER+i,34+i*81,277,76,levels[i],mode==i,tips[i]);
    if(mode==4) {
        int x=130+value*207/limits[fieldSlot(RADIUS)][1];
        label(36,325,78,36,small,ui.secondary,TR(radius),0);
        box(130,339,207,8,4,ui.track);
        if(x>130)shape(rect(130,339,x-130,8),unit(4),ui.start,ui.end);
        dot(x,343,21,ui.end);dot(x,343,15,ui.thumb);
        region(ARC,114,321,240,44,popupTab?TR(zero_seventy):TR(zero_fifty));
        numberBox(RADIUS,364,324,69,38,value);
    } else {
        W s[40],val[12];number(val,12,value);SET(s,TR(radius));ADD(s,L"   ");ADD(s,val);ADD(s,L" px");
        label(37,321,180,43,small,ui.secondary,s,0);
        label(212,321,213,43,small,ui.secondary,TR(preview),2);
    }
    }
    button(RESET_LOOK,I_RESET,20,390,54,TR(reset_look),!converting,0);
    applyButton(84,390,364,!converting);
}
static void libraryView(void) {
    nav(TR(app_icons));
    button(RESET_ICONS,I_RESET,308,16,40,TR(reset_all_icons),1,0);
    button(BROWSE,I_FOLDER,358,16,40,TR(select_file),1,0);
    card(20,73,428,55);
    symbol(I_SEARCH,47,100,20,ui.secondary);
    region(SEARCH,66,80,368,40,0);
    textBox(SEARCH,66,80,368,40,searchText,TR(search),0);
    int rowH=libCount>PER_LIBRARY?43:49;
    card(20,140,428,rowH*PER_LIBRARY+8);
    if(!libCount)label(30,232,408,50,medium,ui.secondary,TR(not_found),1);
    for(int i=0;i<PER_LIBRARY && libOffset+i<libCount;++i) {
        int y=144+i*rowH,num=libIds[libOffset+i],id=PICK+num;
        Str path=catalog[num];
        W name[260];formatName(path,name);
        region(id,25,y,418,rowH-1,0);box(25,y,418,rowH-1,ui.br,face(id,ui.card));
        avatar(path,53,y+rowH/2,29,ui.ink);
        label(83,y,287,rowH,medium,ui.text,name,0);
        IconSlot *s=getIcon(path);
        if(s && s->custom)dot(380,y+rowH/2,8,ui.accent);
        symbol(I_RIGHT,412,y+rowH/2,16,ui.secondary);
        if(i<PER_LIBRARY-1 && libOffset+i+1<libCount)box(83,y+rowH-1,337,1,0,ui.line);
    }
    pager(libCount,libOffset,PER_LIBRARY,411);
}
static void pictureView(void) {
    nav(TR(app_icon));
    W name[260];card(20,74,428,300);
    {
        Str file=catalog[pictureId];formatName(file,name);
        IconSlot *item=getIcon(file);
        if(!previewIcon(preview?preview:item?item->image:0,100,152,104))symbol(I_APP,100,152,62,ui.ink);
        label(184,88,244,36,bold,ui.text,name,0);
        label(184,124,244,28,small,ui.secondary,converting?TR(processing):L"PNG · SVG · ICO · JPG · WebP",0);
        button(REPLACE,I_UPLOAD,185,164,45,TR(upload_image),!converting,1);
        button(RESTORE,I_RESET,242,164,45,TR(restore_inherit),!converting,1);
    }
    label(35,232,398,32,medium,ui.text,TR(corners),0);
    shapePicker(276,0);
    applyButton(20,389,428,!converting);
}
static void confirmView(void) {
    label(25,10,360,50,heading,ui.text,TR(reset_icons),0);
    button(CANCEL_RESET,I_CLOSE,408,16,40,TR(close),1,0);
    card(20,74,428,290);
    symbol(I_RESET,234,145,48,ui.danger);
    label(35,197,398,38,bold,ui.text,TR(confirm_icons),1);
    label(30,243,408,30,small,ui.secondary,TR(confirm_remove),1);
    label(30,270,408,30,small,ui.secondary,TR(keep_logo),1);
    button(BACK,I_CLOSE,20,390,54,TR(cancel),1,0);applyButton(84,390,364,1);
}
