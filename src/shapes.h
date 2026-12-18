#pragma once
typedef struct {U width,height;int stride,format;U *pixels;P reserved;} LockedPixels;
static int themeTab,draftShape,draftApps,mainShape,allShape;
static int getShape(int id) {
    W key[32];int def=id>=0?-1:0;
    if(id>=0){appKey(id,key);ADD(key,L".Shape");}
    int value=(int)readNumber(id>=0?key:id==-2?L"LogoShape":L"AppShape",(U)def);
    return value==0 || value==1 || (value>=100 && value<=150)?value:def;
}
static int putShape(int id,int value){
    W key[32];
    if(id>=0){appKey(id,key);ADD(key,L".Shape");}
    else if(id==-2)mainShape=value;
    else allShape=value;
    return writeNumber(id>=0?key:id==-2?L"LogoShape":L"AppShape",(U)value);
}
static int shapeRadius(int mode){
    if(mode<0)mode=allShape;
    return mode==1?28:mode>=100?mode-100:0;
}
static void maskIcon(H bitmap,int mode,int size) {
    int radius=(size*shapeRadius(mode)+50)/100;
    if(!bitmap || !radius)return;
    LockedPixels data={0};
    if(GdipBitmapLockBits(bitmap,0,3,0xe200b,&data))return;
    if(data.pixels && data.stride==4*size && data.height==(U)size && data.width==(U)size)
        alphaEdges(data.pixels,size,size,radius,1);
    GdipBitmapUnlockBits(bitmap,&data);
}
static void slideShape(int id,int x){
    int *setting=id==APP_SLIDE?&draftApps:&draftShape;
    int width=page==LOOK?125:230,origin=page==LOOK?250:130;
    int value=100+(clamp(x-origin,0,width)*50+width/2)/width;
    if(value!=*setting){*setting=value;InvalidateRect(window,0,0);}
}
