#pragma once
static int canvasW,canvasH,basisW,basisH;
static H canvas;
static int min2(int a,int b){return a<b?a:b;}
static int sx(int v){return (v*canvasW+basisW/2)/basisW;}
static int sy(int v){return (v*canvasH+basisH/2)/basisH;}
static int unit(int v){return min2(sx(v),sy(v));}
static Rect rect(int x,int y,int w,int h) {
    Rect b={sx(x),sy(y),sx(x+w),sy(y+h)};
    return b;
}
static U bgr(U c){return (c>>16)|((c&255)<<16)|(c&0xff00);}
static int blend(int a,int b,int pct) {
    int r=0;
    for(int i=0;i<24;i+=8)
        r|=((((a>>i)&255)*(100-pct)+((b>>i)&255)*pct+50)/100)<<i;
    return r;
}
static void solid(Rect box,int color) {
    H brush=CreateSolidBrush(bgr((U)color));
    FillRect(canvas,&box,brush);DeleteObject(brush);
}
static void shape(Rect b,int radius,int a,int z) {
    int w=b.right-b.left,h=b.bottom-b.top;
    if(w<1 || h<1)return;
    int d=min2(radius*2,min2(w,h));
    if(a==z && d<2){solid(b,a);return;}
    H g=0,path=0,brush=0;
    if(GdipCreateFromHDC(canvas,&g)) {solid(b,a);return;}
    GdipSetSmoothingMode(g,4);
    if(a!=z) {
        Point p={b.left,b.top},q={b.right,b.top};
        GdipCreateLineBrushI(&p,&q,0xff000000u|a,0xff000000u|z,1,&brush);
    }
    if(!brush)GdipCreateSolidFill(0xff000000u|a,&brush);
    if(brush && !GdipCreatePath(0,&path)) {
        d=max2(d,1);
        GdipAddPathArcI(path,b.left,b.top,d,d,180.f,90.f);
        GdipAddPathArcI(path,b.right-d,b.top,d,d,270.f,90.f);
        GdipAddPathArcI(path,b.right-d,b.bottom-d,d,d,0.f,90.f);
        GdipAddPathArcI(path,b.left,b.bottom-d,d,d,90.f,90.f);
        GdipClosePathFigure(path);GdipFillPath(g,brush,path);GdipDeletePath(path);
    }
    if(brush)GdipDeleteBrush(brush);
    GdipDeleteGraphics(g);
}
static void box(int x,int y,int w,int h,int radius,int color) {
    shape(rect(x,y,w,h),unit(radius),color,color);
}
static void dot(int x,int y,int size,int color) {
    int n=max2(1,unit(size)),l=sx(x)-n/2,t=sy(y)-n/2;
    Rect b={l,t,l+n,t+n};shape(b,n,color,color);
}
static void label(int x,int y,int w,int h,H font,int color,Str s,U align) {
    Rect r=rect(x,y,w,h);
    H old=SelectObject(canvas,font);
    SetBkMode(canvas,1);SetTextColor(canvas,bgr((U)color));
    DrawTextW(canvas,s,-1,&r,0x20|0x4|0x800|0x8000|align);
    SelectObject(canvas,old);
}
static H makeFont(int size,int weight) {
    return CreateFontW(-max2(8,size),0,0,0,weight,0,0,0,1,0,0,5,0,L"Segoe UI");
}
static void freeFonts(void) {
    H fonts[]={normal,medium,bold,heading,big,small,popName,popValue,popSmall};
    for(U i=0;i<COUNT(fonts);++i)if(fonts[i])DeleteObject(fonts[i]);
}
static void setBasis(int isPopup) {
    canvasW=isPopup?popW:frameW;canvasH=isPopup?popH:frameH;
    basisW=isPopup?POP_W:WIN_W;basisH=isPopup?POP_H:WIN_H;
}
static void layout(int initial) {
    Rect area={0,0,1280,720},old={0,0,0,0};
    SystemParametersInfoW(48,0,&area,0);GetWindowRect(window,&old);
    MonitorInfo mon={sizeof(mon),{0},{0},0};
    if(!initial && GetMonitorInfoW(MonitorFromWindow(window,2),&mon))area=mon.work;
    int aw=area.right-area.left,ah=area.bottom-area.top;
    frameW=px(ui.w);frameH=px(ui.h);
    if(frameH>ah) {frameW=frameW*ah/frameH;frameH=ah;}
    if(frameW>aw) {frameH=frameH*aw/frameW;frameW=aw;}
    popW=min2(px(ui.pw),aw);popH=min2(px(ui.ph),ah);
    int x=initial?area.left+(aw-frameW)/2:old.left;
    int y=initial?area.top+(ah-frameH)/2:old.top;
    if(initial || (x>=area.left && x<area.right && y>=area.top && y<area.bottom)) {
        x=clamp(x,area.left,area.right-frameW);y=clamp(y,area.top,area.bottom-frameH);
    }
    setBasis(0);
    H prev=normal;
    if(prev)SendMessageW(entry,0x30,0,0);
    freeFonts();
    normal=makeFont(unit(16),400);medium=makeFont(unit(16),600);
    bold=makeFont(unit(19),600);small=makeFont(unit(14),400);
    heading=makeFont(unit(23),650);big=makeFont(unit(36),600);
    setBasis(1);popSmall=makeFont(unit(11),400);popName=makeFont(unit(16),600);popValue=makeFont(unit(18),650);
    setBasis(0);
    if(editBrush)DeleteObject(editBrush);
    editBrush=CreateSolidBrush(bgr(ui.card));
    SendMessageW(entry,0x30,(P)normal,1);
    int eh=unit(23);
    SetWindowPos(entry,0,-8000,-8000,400,eh,0x14);
    SetWindowPos(window,0,x,y,frameW,frameH,0x14);
    SetWindowPos(popup,0,0,0,popW,popH,0x16);
    InvalidateRect(window,0,0);
    InvalidateRect(popup,0,0);
}
#include "vectors.h"
static void symbol(int type,int x,int y,int size,int ink) {
    H g=0,pen=0,path=0;
    float q=unit(size)/24.f;
    float l=sx(x)-12*q,t=sy(y)-12*q,a=0,b=0;
    if(GdipCreateFromHDC(canvas,&g))return;
    GdipSetSmoothingMode(g,4);
    if(GdipCreatePen1(0xff000000u|ink,q*(float)ui.stroke,2,&pen) || GdipCreatePath(0,&path))goto done;
    GdipSetPenStartCap(pen,2);GdipSetPenEndCap(pen,2);GdipSetPenLineJoin(pen,2);
    const short *p=pathsSvg+offsetsSvg[type];
    while(*p) {
        int command=*p++;
        if(command==4){GdipClosePathFigure(path);continue;}
        float c=l+q*p[0]/1000.f,d=t+q*p[1]/1000.f;p+=2;
        if(command==1)GdipStartPathFigure(path);
        if(command==2)GdipAddPathLine(path,a,b,c,d);
        if(command==3) {
            float ex=l+q*p[2]/1000.f,ey=t+q*p[3]/1000.f;
            GdipAddPathBezier(path,a,b,c,d,l+q*p[0]/1000.f,t+q*p[1]/1000.f,ex,ey);
            p+=4;c=ex;d=ey;
        }
        a=c;b=d;
    }
    GdipDrawPath(g,pen,path);
done:
    if(path)GdipDeletePath(path);
    if(pen)GdipDeletePen(pen);
    GdipDeleteGraphics(g);
}
static void meter(int x,int y,int w,int h,int pop) {
    int base=pop?ui.ptrack:ui.track;
    int a=pop?ui.pstart:ui.start,b=pop?ui.pend:ui.end;
    if(status.muted){a=b=pop?ui.ptext:ui.secondary;}
    box(x,y-h/2,w,h,ui.trackR,base);
    int amount=pop || displayed<0?status.level:displayed;
    if(amount>0)shape(rect(x,y-h/2,max2(2,w*amount/100),h),unit(ui.trackR),a,b);
    if(!pop && amount>=0) {
        int pos=x+w*amount/100,sz=clamp(ui.thumbD,14,26);
        if(pressed==TRACK || hover==TRACK)dot(pos,y,sz+7,blend(ui.card,b,20));
        dot(pos,y,sz,b);dot(pos,y,sz-6,ui.thumb);
    }
}
typedef struct {H dc,bmp,old;U *bits;int w,h;} Surface;
static Surface surfaces[2];
static void disposeSurface(Surface *s) {
    if(s->old)SelectObject(s->dc,s->old);
    if(s->bmp)DeleteObject(s->bmp);
    if(s->dc)DeleteDC(s->dc);
    s->dc=s->old=s->bmp=0;s->bits=0;
}
static int makeSurface(Surface *s,int w,int h) {
    if(s->bits && s->w==w && s->h==h)return 1;
    disposeSurface(s);
    DIB info={40,w,-h,1,32,0,0,0,0,0,0};
    s->w=w;s->h=h;
    s->dc=CreateCompatibleDC(0);
    s->bmp=CreateDIBSection(s->dc,&info,0,(H*)&s->bits,0,0);
    if(!s->dc || !s->bmp || !s->bits){disposeSurface(s);return 0;}
    s->old=SelectObject(s->dc,s->bmp);
    return 1;
}
static U covered(U rgb,U a) {
    if(a==255)return rgb|0xff000000u;
    return (a<<24)|((((rgb>>16)&255)*a+127)/255<<16)|((((rgb>>8)&255)*a+127)/255<<8)|(((rgb&255)*a+127)/255);
}
static P cube(P x){return x*x*x;}
static U fadePixel(U pixel,U a) {
    return (covered(pixel,a)&0xffffff)|((((pixel>>24)*a+127)/255)<<24);
}
static void alphaEdges(U *bits,int w,int h,int radius,int keep) {
    int r=min2(radius,min2(w,h)/2);
    if(!keep)for(int i=0;i<w*h;++i)bits[i]|=0xff000000u;
    P extent=cube(16*r);
    for(int y=0;y<r;++y)for(int x=0;x<r;++x) {
        int dx=16*(r-x),dy=16*(r-y);
        if(cube(dx)+cube(dy)<=extent)break;
        U inside=0;
        if(cube(dx-16)+cube(dy-16)<extent) {
            for(int u=1;u<16;u+=2)for(int v=1;v<16;v+=2)
                inside+=cube(dx-u)+cube(dy-v)<=extent;
        }
        U a=(inside*255+32)/64;
        int i=y*w+x,j=y*w+w-1-x;
        bits[i]=fadePixel(bits[i],a);bits[j]=fadePixel(bits[j],a);
        i=w*h-1-i;j=w*h-1-j;
        bits[i]=fadePixel(bits[i],a);bits[j]=fadePixel(bits[j],a);
    }
}
static void smoothEdges(U *bits,int w,int h,int radius){alphaEdges(bits,w,h,radius,0);}
static U *lastPage;
static U transitionStart;
static int transitionW,transitionH;
static void finishTransition(void) {
    if(lastPage) {
        KillTimer(window,TRANSIT);
        HeapFree(GetProcessHeap(),0,lastPage);lastPage=0;
    }
}
static void beginTransition(void) {
    finishTransition();
    Surface *s=surfaces;
    int enabledEffects=0;
    if(!s->bits || s->w*s->h>2400000 || !IsWindowVisible(window) ||
       !SystemParametersInfoW(0x1042,0,&enabledEffects,0) || !enabledEffects)return;
    lastPage=HeapAlloc(GetProcessHeap(),0,s->w*s->h*sizeof(U));
    if(!lastPage)return;
    transitionW=s->w;transitionH=s->h;
    for(int i=0;i<s->w*s->h;++i)lastPage[i]=s->bits[i];
    transitionStart=GetTickCount();SetTimer(window,TRANSIT,16,0);
}
static void crossfade(Surface *s) {
    if(!lastPage)return;
    U elapsed=GetTickCount()-transitionStart;
    if(elapsed>=105 || s->w!=transitionW || s->h!=transitionH){finishTransition();return;}
    U weight=1+(105-elapsed)*(105-elapsed)*200/11025;
    U other=256-weight,mask=0x00ff00ff;
    for(int i=0;i<s->w*s->h;++i) {
        U a=lastPage[i],b=s->bits[i];
        U rb=(((a&mask)*weight+(b&mask)*other)>>8)&mask;
        U ga=(((a>>8)&mask)*weight+((b>>8)&mask)*other)&0xff00ff00;
        s->bits[i]=rb|ga;
    }
}
