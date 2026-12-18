#pragma once
#include "platform.h"
#include "themes.h"

typedef struct {
    int w,h,r,opacity,bg,text,secondary,accent,success,danger,line;
    int pw,ph,pr,po,pbg,ptext,ptrack,pstart,pend;
    int card,cr,btn,ink,br,iconSize,stroke,hover,press;
    int primary,primaryInk,primaryR,primaryHover,primaryPress;
    int track,trackH,trackR,start,end,thumb,thumbD,marks;
} Theme;
typedef struct {const char *selector,*key; U offset; int lo,hi,value;} Rule;
#define COLOR(s,k,f,v) {s,k,offsetof(Theme,f),-1,0,v}
#define DIM(s,k,f,a,b,v) {s,k,offsetof(Theme,f),a,b,v}
static const Rule rules[]={
    DIM(".window","width",w,352,950,468),
    DIM(".window","height",h,348,920,464),
    DIM(".window","border-radius",r,0,50,26),
    DIM(".window","opacity",opacity,40,100,100),
    COLOR(".window","background-color",bg,0xf0f4fa),
    COLOR(".window","color",text,0x172941),
    COLOR(".window","--secondary",secondary,0x5d718b),
    COLOR(".window","--accent",accent,0x1173e5),
    COLOR(".window","--success",success,0x12a476),
    COLOR(".window","--danger",danger,0xd73552),
    COLOR(".window","--line",line,0xe3ebf5),
    DIM(".popup","width",pw,170,700,256),
    DIM(".popup","height",ph,48,210,70),
    DIM(".popup","border-radius",pr,0,70,22),
    DIM(".popup","opacity",po,10,100,88),
    COLOR(".popup","background-color",pbg,0x152337),
    COLOR(".popup","color",ptext,0xffffff),
    COLOR(".popup","--track",ptrack,0x46566f),
    COLOR(".popup","--start",pstart,0x44d7e8),
    COLOR(".popup","--end",pend,0x6198ff),
    COLOR(".card","background-color",card,0xffffff),
    DIM(".card","border-radius",cr,0,32,21),
    COLOR(".button","background-color",btn,0xffffff),
    COLOR(".button","color",ink,0x2477da),
    DIM(".button","border-radius",br,0,32,16),
    DIM(".button","--icon-size",iconSize,14,30,22),
    DIM(".button","--stroke",stroke,1,4,2),
    COLOR(".button:hover","background-color",hover,0xe1eeff),
    COLOR(".button:active","background-color",press,0xcde2ff),
    COLOR(".primary","background-color",primary,0x147bf3),
    COLOR(".primary","color",primaryInk,0xffffff),
    DIM(".primary","border-radius",primaryR,0,32,17),
    COLOR(".primary:hover","background-color",primaryHover,0x086ee2),
    COLOR(".primary:active","background-color",primaryPress,0x095ac3),
    COLOR(".slider","background-color",track,0xdee8f5),
    DIM(".slider","height",trackH,4,18,9),
    DIM(".slider","border-radius",trackR,0,14,9),
    COLOR(".slider","--start",start,0x0cc3cc),
    COLOR(".slider","--end",end,0x387aff),
    COLOR(".slider","--thumb-color",thumb,0xffffff),
    DIM(".slider","--thumb-size",thumbD,16,34,24),
    COLOR(".slider","--mark-color",marks,0xffffff)
};
#undef COLOR
#undef DIM
static Theme ui;
static char css[65538];
static Path cssPath;
static int dark,themeState;
static int strEq(const char *a,const char *b) {
    while(*a && *a==*b) {++a;++b;}
    return !*a && !*b;
}
static int readValue(const Rule *r,const char *s) {
    int v=0,n=0;
    if(r->lo<0) {
        if(*s++!='#')return -1;
        for(;*s && n<6;++n,++s) {
            int c=*s;
            if(c>='0' && c<='9')c-='0';
            else if((c|32)>='a' && (c|32)<='f')c=(c|32)-'a'+10;
            else return -1;
            v=(v<<4)+c;
        }
        if(*s || (n!=3 && n!=6))return -1;
        return n==6?v:(((v&0xf00)<<8)|((v&0xf0)<<4)|(v&15))*17;
    }
    while(*s>='0' && *s<='9' && n<6) {v=v*10+(*s++-'0'); ++n;}
    if(strEq(r->key,"opacity")) {
        if(n && strEq(s,"%"))return clamp(v,r->lo,r->hi);
        v*=100;
        if(*s=='.') {
            ++s;
            for(int q=10;*s>='0' && *s<='9';q/=10) {v+=(*s++-'0')*q; ++n;}
        }
        if(*s)return -1;
    } else if(*s && !strEq(s,"px"))return -1;
    return n?clamp(v,r->lo,r->hi):-1;
}
static void resetStyle(void) {
    for(U i=0;i<COUNT(rules);++i)*(int*)((BYTE*)&ui+rules[i].offset)=rules[i].value;
}
static int parseStyle(char *s) {
    char *t=s,*base=s;
    if((BYTE)*s==239 && (BYTE)s[1]==187 && (BYTE)s[2]==191)s+=3;
    while(*s) {
        if(*s=='/' && s[1]=='*') {
            s+=2;
            while(*s && !(s[0]=='*' && s[1]=='/'))++s;
            if(!*s)return 0;
            s+=2;
        } else {
            if((BYTE)*s>32)*t++=*s;
            ++s;
        }
    }
    *t=0;
    char *p=base;
    struct {char *key,*value;} props[64];
    U propCount=0;
    int applied=0,bad=0;
    while(*p) {
        char *sel=p;
        while(*p && *p!='{')++p;
        if(!*p)return 0;
        *p++=0;
        while(*p && *p!='}') {
            if(*p==';'){++p;continue;}
            char *k=p;
            while(*p && *p!=':' && *p!='}')++p;
            if(*p!=':')return 0;
            *p++=0;
            char *v=p;
            while(*p && *p!=';' && *p!='}')++p;
            if(!*p)return 0;
            char end=*p;
            *p=0;
            int match=0;
            if(strEq(sel,":root") && k[0]=='-' && k[1]=='-' && propCount<COUNT(props)) {
                props[propCount].key=k;props[propCount++].value=v;match=1;
            } else if(p-v>6 && v[0]=='v' && v[1]=='a' && v[2]=='r' && v[3]=='(' && p[-1]==')') {
                p[-1]=0;
                for(U j=propCount;j>0;--j)if(strEq(props[j-1].key,v+4)) {
                    v=props[j-1].value;break;
                }
            }
            for(U i=0;!match && i<COUNT(rules);++i) {
                const Rule *r=rules+i;
                if(!strEq(sel,r->selector)||!strEq(k,r->key))continue;
                int value=readValue(r,v);
                if(value>=0) {
                    *(int*)((BYTE*)&ui+r->offset)=value;
                    ++applied;
                } else ++bad;
                match=1;
                break;
            }
            if(!match)++bad;
            if(end=='}') {*p='}'; break;}
            ++p;
        }
        if(*p!='}')return 0;
        ++p;
    }
    return !applied?0:bad?2:1;
}
static int readStyle(void) {
    resetStyle();
    U n=GetModuleFileNameW(0,cssPath,PATH_CAP);
    if(!n || n>=PATH_CAP-12){*cssPath=0;return 0;}
    cssPath[namePart(cssPath)-cssPath]=0;
    ADD(cssPath,dark?L"dark.css":L"style.css");
    if(readNumber(dark?L"StockDark":L"StockLight",0)){
        const char *standard=dark?baseDark:baseLight;
        U i=0;
        while(standard[i] && i+1<sizeof(css)){css[i]=standard[i];++i;}
        css[i]=0;return parseStyle(css)?3:0;
    }
    H f=CreateFileW(cssPath,0x80000000,7,0,3,128,0);
    if(f==(H)(S)-1 || !f)return 0;
    U bytes=0;
    int ok=ReadFile(f,css,65537,&bytes,0);
    CloseHandle(f);
    if(!ok || bytes>65536)return 0;
    css[bytes]=0;
    int result=parseStyle(css);
    if(!result)resetStyle();
    return result;
}
static void editStyle(void) {
    static Path editor,args;
    U n=GetSystemDirectoryW(editor,PATH_CAP);
    if(!n || n>=PATH_CAP-15 || !*cssPath || length(cssPath)>=PATH_CAP-3)return;
    ADD(editor,L"\\notepad.exe");
    SET(args,L"\""); ADD(args,cssPath); ADD(args,L"\"");
    if((S)ShellExecuteW(window,L"open",editor,args,0,1)<=32)
        warn(TR(open_theme_file));
}
