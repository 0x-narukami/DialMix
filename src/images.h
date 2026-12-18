#pragma once
#include "import.h"
#include "shapes.h"
static const Guid pngEncoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
static H preview,defaultPhoto,maskedBrand;
static int pictureId=-1,photoChange;
static Path logoFile,pendingFile;
static void initImages(void) {
    mainShape=getShape(-2);allShape=getShape(-1);
    U n=GetEnvironmentVariableW(L"LOCALAPPDATA",iconsDir,PATH_CAP);
    if(!n || n>=PATH_CAP-60){iconsDir[0]=0;return;}
    ADD(iconsDir,L"\\DialMix");CreateDirectoryW(iconsDir,0);
    ADD(iconsDir,L"\\Icons");CreateDirectoryW(iconsDir,0);
    ADD(iconsDir,L"\\");
    joinIcon(logoFile,L"DialMix.png");joinIcon(newFile,L"candidate.png");joinIcon(pendingFile,L"draft.png");
}
static void photoFile(int id,W *file) {
    static Path canonical;
    SET(canonical,catalog[id]);
    CharUpperBuffW(canonical,length(canonical));
    uint64_t hash=14695981039346656037ull;
    for(U i=0;canonical[i];++i)hash=(hash^canonical[i])*1099511628211ull;
    W suffix[17];suffix[16]=0;
    for(int i=15;i>=0;--i){suffix[i]=L"0123456789abcdef"[hash&15];hash>>=4;}
    joinIcon(file,L"App-");appendText(file,PATH_CAP,suffix);appendText(file,PATH_CAP,L".png");
}
static int dimensions(H image,U *w,U *h) {
    return image && !GdipGetImageWidth(image,w) && !GdipGetImageHeight(image,h) &&
        *w && *h && *w<=16384 && *h<=16384 && *w * *h<=67108864u;
}
static int fitImage(H dc,H image,int x,int y,int n) {
    U w=0,h=0;
    if(!dimensions(image,&w,&h))return 0;
    int side=max2((int)w,(int)h);
    int a=max2(1,((int)w*n+side/2)/side),b=max2(1,((int)h*n+side/2)/side);
    GdipSetInterpolationMode(dc,7);GdipSetPixelOffsetMode(dc,4);
    return !GdipDrawImageRectI(dc,image,x-a/2,y-b/2,a,b);
}
static H squareCopy(H src,int n) {
    H dest=0,g=0;
    if(!src || GdipCreateBitmapFromScan0(n,n,0,0x26200a,0,&dest))return 0;
    int ok=!GdipGetImageGraphicsContext(dest,&g) && fitImage(g,src,n/2,n/2,n);
    if(g)GdipDeleteGraphics(g);
    if(!ok){GdipDisposeImage(dest);return 0;}
    return dest;
}
static H loadPhoto(Str file,int n) {
    H original=0;
    if(!*iconsDir || !pathExists(file) || GdipLoadImageFromFile(file,&original))return 0;
    H copy=squareCopy(original,n);
    GdipDisposeImage(original);
    return copy;
}
static int photo(H image,int x,int y,int size) {
    H g=0;
    if(!image || GdipCreateFromHDC(canvas,&g))return 0;
    int ok=fitImage(g,image,sx(x),sy(y),unit(size));
    GdipDeleteGraphics(g);return ok;
}
static H fromIcon(H handle,int n) {
    Surface s={0};
    if(!handle || !makeSurface(&s,256,256))return 0;
    for(int i=0;i<256*256;++i)s.bits[i]=0;
    H temp=0,result=0;
    if(DrawIconEx(s.dc,0,0,handle,256,256,0,0,3)) {
        GdiFlush();
        int alpha=0;
        for(int i=0;i<256*256 && !alpha;++i)alpha=(s.bits[i]>>24)!=0;
        if(!alpha) {
            for(int i=0;i<256*256;++i)s.bits[i]=0xffffffffu;
            DrawIconEx(s.dc,0,0,handle,256,256,0,0,1);GdiFlush();
            static U mask[65536];
            for(int i=0;i<65536;++i)mask[i]=(s.bits[i]&255)?0:0xff000000u;
            DrawIconEx(s.dc,0,0,handle,256,256,0,0,2);GdiFlush();
            for(int i=0;i<65536;++i)s.bits[i]=mask[i]?(s.bits[i]|mask[i]):0;
        }
        if(!GdipCreateBitmapFromScan0(256,256,1024,0xe200b,(BYTE*)s.bits,&temp)) {
            result=squareCopy(temp,n);GdipDisposeImage(temp);
        }
    }
    disposeSurface(&s);
    return result;
}
typedef struct {Path file;H image,raw,masked;int custom;} IconSlot;
static IconSlot icons[24];
static U replaceIcon;
static void emptySlot(IconSlot *s) {
    if(s->masked){GdipDisposeImage(s->masked);s->masked=0;}
    if(s->image)GdipDisposeImage(s->image);
    if(s->raw)DestroyIcon(s->raw);
    s->raw=s->image=0;s->custom=0;s->file[0]=0;
}
static void freeIcons(void) {
    for(U i=0;i<COUNT(icons);++i)emptySlot(icons+i);
    replaceIcon=0;
}
static void forgetIcon(Str path){
    for(U i=0;i<COUNT(icons);++i)if(samePath(icons[i].file,path))emptySlot(icons+i);
}
static void retryMissingIcons(void){
    for(U i=0;i<COUNT(icons);++i)if(!icons[i].image && !icons[i].raw)emptySlot(icons+i);
}
static void refreshMasks(void){
    for(U i=0;i<COUNT(icons);++i){
        IconSlot *s=icons+i;
        if(!s->image)continue;
        int id=catalogId(s->file,0);
        if(id>=0 && getShape(id)>=0)continue;
        if(s->masked)GdipDisposeImage(s->masked);
        s->masked=shapeRadius(allShape)?squareCopy(s->image,256):0;
        maskIcon(s->masked,allShape,256);
    }
}
static IconSlot *getIcon(Str path) {
    if(!*path || !isExe(path))return 0;
    for(U i=0;i<COUNT(icons);++i)if(*icons[i].file && samePath(icons[i].file,path))return icons+i;
    IconSlot *s=icons+(replaceIcon++%COUNT(icons));
    emptySlot(s);SET(s->file,path);
    int id=catalogId(path,0);
    if(id>=0 && *iconsDir) {
        static Path file;
        photoFile(id,file);s->image=loadPhoto(file,256);s->custom=s->image!=0;
    }
    if(!s->image && path[0]!=L'\\') {
        H raw=0;
        if(PrivateExtractIconsW(path,0,256,256,&raw,0,1,0)!=1 || !raw) {
            raw=0;
            if(ExtractIconExW(path,0,&raw,0,1)!=1)raw=0;
        }
        if(raw) {
            s->image=fromIcon(raw,256);
            if(s->image)DestroyIcon(raw);else s->raw=raw;
        }
    }
    int mode=id>=0?getShape(id):allShape;
    if(s->image && shapeRadius(mode)){s->masked=squareCopy(s->image,256);maskIcon(s->masked,mode,256);}
    return s;
}
static int previewIcon(H img,int x,int y,int size){
    if(!img)return 0;
    H copy=squareCopy(img,256);
    maskIcon(copy,draftShape,256);
    int ok=photo(copy,x,y,size);
    if(copy)GdipDisposeImage(copy);
    return ok;
}
static void avatar(Str path,int x,int y,int size,int tint) {
    IconSlot *s=getIcon(path);int n=unit(size);
    if(s && (photo(s->masked?s->masked:s->image,x,y,size) || (s->raw && DrawIconEx(canvas,sx(x)-n/2,sy(y)-n/2,s->raw,n,n,0,0,3))))return;
    symbol(I_APP,x,y,size,tint);
}
static H makeHandle(H img,int size,H fallback) {
    H bmp=squareCopy(img,size),handle=0;
    if(bmp){GdipCreateHICONFromBitmap(bmp,&handle);GdipDisposeImage(bmp);}
    return handle?handle:fallback;
}
static void updateBrand(void) {
    H oldBig=icon,oldSmall=smallIcon;
    if(!defaultPhoto) {
        H raw=LoadImageW(instance,RESOURCE(101),1,256,256,0);
        if(raw){defaultPhoto=fromIcon(raw,256);DestroyIcon(raw);}
    }
    if(brandPhoto)GdipDisposeImage(brandPhoto);
    brandPhoto=loadPhoto(logoFile,512);
    if(maskedBrand)GdipDisposeImage(maskedBrand);
    maskedBrand=squareCopy(brandPhoto?brandPhoto:defaultPhoto,256);
    maskIcon(maskedBrand,mainShape,256);
    icon=makeHandle(maskedBrand,px(32),defaultLarge);
    smallIcon=makeHandle(maskedBrand,px(16),defaultSmall);
    SetWindowTextW(window,brand);
    SendMessageW(window,0x80,1,(S)icon);SendMessageW(window,0x80,0,(S)smallIcon);
    SendMessageW(popup,0x80,1,(S)icon);SendMessageW(popup,0x80,0,(S)smallIcon);
    tray.icon=smallIcon;setTip();
    if(inTray && !Shell_NotifyIconW(1,&tray))addTray();
    if(oldBig && oldBig!=defaultLarge)DestroyIcon(oldBig);
    if(oldSmall && oldSmall!=defaultSmall)DestroyIcon(oldSmall);
}
static void brandMark(int x,int y,int size,int draft) {
    H img=(draft && photoChange)?preview:brandPhoto;
    if(draft?previewIcon(img?img:defaultPhoto,x,y,size):photo(maskedBrand,x,y,size))return;
    int n=unit(size);
    H h=LoadImageW(instance,RESOURCE(101),1,n,n,0);
    DrawIconEx(canvas,sx(x)-n/2,sy(y)-n/2,h?h:defaultLarge,n,n,0,0,3);
    if(h)DestroyIcon(h);
}
static void discardImage(void) {
    if(preview)GdipDisposeImage(preview);
    preview=0;photoChange=0;
    if(converting)abandon=1;
    else if(*newFile){DeleteFileW(newFile);DeleteFileW(pendingFile);}
}
static int commitImage(Str file) {
    if(!photoChange)return 1;
    if(!*iconsDir)return 0;
    if(photoChange<0)return !pathExists(file) || DeleteFileW(file);
    return preview && MoveFileExW(pendingFile,file,9);
}
static void finishImport(int result) {
    if(worker){CloseHandle(worker);worker=0;}
    converting=0;
    if(abandon){abandon=0;discardImage();return;}
    H fresh=result==1?loadPhoto(newFile,512):0;
    if(fresh && !MoveFileExW(newFile,pendingFile,9)){GdipDisposeImage(fresh);fresh=0;}
    if(!fresh) {
        flash(result==2?TR(svg_browser):TR(image_error));
        return;
    }
    if(preview)GdipDisposeImage(preview);
    preview=fresh;photoChange=1;
    if(page==LOOK)showSample();
    InvalidateRect(window,0,0);
}
static int extension(Str path,Str ext) {
    U n=length(path),k=length(ext);
    return n>k && samePath(path+n-k,ext);
}
static void importImage(void) {
    if(converting)return;
    if(!*iconsDir){flash(TR(icon_access));return;}
    OpenFile f={0};importFile[0]=0;
    f.size=sizeof(f);f.owner=window;f.instance=instance;
    f.filter=TR(image_types);f.filterIndex=1;
    f.file=importFile;f.fileLen=PATH_CAP;f.title=TR(pick_icon);f.flags=0x8180c;
    dialogOpen=1;int ok=GetOpenFileNameW(&f);dialogOpen=0;
    if(!ok)return;
    int svg=extension(importFile,L".svg");
    H img=0;
    if(svg || extension(importFile,L".webp")) {
        converting=1;abandon=0;
        U id;
        worker=CreateThread(0,0,convertImage,(H)(P)svg,0,&id);
        if(!worker)finishImport(0);
        return;
    }
    if(extension(importFile,L".ico")) {
        H h=LoadImageW(0,importFile,1,256,256,0x10);
        if(h){img=fromIcon(h,512);DestroyIcon(h);}
    }
    if(!img)img=loadPhoto(importFile,512);
    if(!img){finishImport(0);return;}
    DeleteFileW(newFile);
    ok=!GdipSaveImageToFile(img,newFile,&pngEncoder,0);
    GdipDisposeImage(img);
    finishImport(ok);
}
static void closeImages(void) {
    if(worker){WaitForSingleObject(worker,16000);CloseHandle(worker);worker=0;converting=0;}
    discardImage();
    if(brandPhoto)GdipDisposeImage(brandPhoto);
    if(maskedBrand)GdipDisposeImage(maskedBrand);
    if(defaultPhoto)GdipDisposeImage(defaultPhoto);
    if(icon && icon!=defaultLarge)DestroyIcon(icon);
    if(smallIcon && smallIcon!=defaultSmall)DestroyIcon(smallIcon);
    disposeSurface(surfaces);disposeSurface(surfaces+1);
}
