#pragma once
#define MAX_KEYS 24
#define PAUSE_ID MAX_KEYS
#define SLOTS (MAX_KEYS+1)
#define KEY_BASE 1450
typedef struct {U chord;Path path;} Binding;
static Binding links[SLOTS];
static int registered[SLOTS];
static volatile U twoKeys[SLOTS];
static U captured,held;
static int editing=-1,fromPage,ignoreHotkeys;
static Path bindPath;
static Str captureError;
#ifdef _MSC_VER
#include <intrin.h>
static void publish(U i,U v) {_InterlockedExchange((volatile long*)&twoKeys[i],(long)v);}
static U readPair(U i) {return (U)_InterlockedCompareExchange((volatile long*)&twoKeys[i],0,0);}
#else
static void publish(U i,U v) {__atomic_store_n(&twoKeys[i],v,__ATOMIC_RELEASE);}
static U readPair(U i) {return __atomic_load_n(&twoKeys[i],__ATOMIC_ACQUIRE);}
#endif
static U simpleKey(U k) {
    if(k==0xa0 || k==0xa1)return 16;
    if(k==0xa2 || k==0xa3)return 17;
    if(k==0xa4 || k==0xa5)return 18;
    return k==0x5c?0x5b:k;
}
static U modifier(U k) {
    k=simpleKey(k);
    return k==16?4:k==17?2:k==18?1:k==0x5b?8:0;
}
static int allowed(U k) {
    return k>7 && k<255 && k!=27 && k!=0x7b && k!=0xad && k!=0xae && k!=0xaf &&
           k!=0xe5 && k!=0xe7;
}
static U chordFor(U a,U b) {
    a=simpleKey(a);b=simpleKey(b);
    if(!allowed(a) || (b && !allowed(b)) || a==b)return 0;
    if(!b)return modifier(a)?0:a;
    if(modifier(a) && modifier(b))return 0;
    if(modifier(b) || (!modifier(a) && b<a)){U tmp=b;b=a;a=tmp;}
    return a*256+b;
}
static int plainPair(U k) {return k>255 && !modifier(k>>8);}
static int conflicts(U a,U b) {
    if(!a || !b)return 0;
    if(a==b)return 1;
    if(plainPair(a) && b<256)return b==(a>>8) || b==(a&255);
    if(plainPair(b) && a<256)return a==(b>>8) || a==(b&255);
    return 0;
}
static void keyName(U k,W *out) {
    if(k==16)copyText(out,40,L"Shift");
    else if(k==17)copyText(out,40,L"Ctrl");
    else if(k==18)copyText(out,40,L"Alt");
    else if(k==0x5b)copyText(out,40,L"Win");
    else if((k>=65 && k<=90)||(k>=48 && k<=57)){out[0]=(W)k;out[1]=0;}
    else if(k>=112 && k<=135){out[0]=L'F';number(out+1,39,k-111);}
    else {
        U code=MapVirtualKeyW(k,0)<<16;
        if((k>=33 && k<=40) || k==45 || k==46 || k==111)code|=1u<<24;
        if(!GetKeyNameTextW((int)code,out,40)){out[0]=L'#';number(out+1,39,k);}
    }
}
static void chordName(U k,W *out) {
    W part[40]; *out=0;
    if(k>>8) {keyName(k>>8,part);copyText(out,88,part);appendText(out,88,L" + ");}
    keyName(k&255,part);appendText(out,88,part);
}
static U linkCount(void) {
    U n=0;
    for(U i=0;i<MAX_KEYS;++i)if(links[i].chord)++n;
    return n;
}
static void slotName(U i,W *dest) {
    copyText(dest,32,L"Shortcut");
    number(dest+8,24,i+1);
}
static void loadKeys(void) {
    U pause=readNumber(L"PauseShortcut",0);
    if(pause>65535 || (pause<256?chordFor(pause,0):chordFor(pause>>8,pause&255))!=pause)pause=0;
    links[PAUSE_ID].chord=pause;
    for(U i=0;i<MAX_KEYS;++i) {
        W key[32];slotName(i,key);
        Binding *b=links+i;
        U size=sizeof(*b);
        if(RegGetValueW(HKCU,settings,key,8,0,b,&size) || size<8 || size%2 ||
           size>sizeof(*b) || b->path[(size-4)/2-1] || !isExe(b->path) ||
           !b->chord || b->chord>65535 ||
           b->chord!=(b->chord<256?chordFor(b->chord,0):chordFor(b->chord>>8,b->chord&255))) b->chord=0;
        for(U j=0;j<i;++j)if(conflicts(b->chord,links[j].chord))b->chord=0;
        if(b->chord && conflicts(b->chord,pause))links[PAUSE_ID].chord=0;
    }
}
static int storeLink(U i,Str path,U key) {
    if(i==PAUSE_ID){
        if(!writeNumber(L"PauseShortcut",key))return 0;
        links[i].chord=key;return 1;
    }
    static Binding temp;
    W name[32];slotName(i,name);
    temp.chord=key;
    SET(temp.path,path);
    U bytes=4+(length(temp.path)+1)*2;
    if(RegSetKeyValueW(HKCU,settings,name,3,&temp,bytes))return 0;
    links[i].chord=key;SET(links[i].path,temp.path);
    return 1;
}
static int regKey(U id,U chord) {
    return RegisterHotKey(window,(int)id,0x4000|modifier(chord>>8),chord&255);
}
static void suspendKeys(void) {
    for(U i=0;i<SLOTS;++i) {
        publish(i,0);
        if(registered[i]==1)UnregisterHotKey(window,KEY_BASE+(int)i);
        registered[i]=0;
    }
    ignoreHotkeys=1;
}
static void syncKeys(void) {
    suspendKeys();
    if(page==RECORD || typing || !*target)return;
    for(U i=0;i<SLOTS;++i) {
        if(!enabled && i!=PAUSE_ID)continue;
        U k=links[i].chord;
        if(!k)continue;
        if(plainPair(k)) {
            publish(i,k);
            registered[i]=2;
        } else registered[i]=regKey(KEY_BASE+i,k)?1:-1;
    }
    ignoreHotkeys=0;
}
static BYTE eaten[256];
static int pairEvent(U k,P msg) {
    if(k>255)return 0;
    if(msg==0x101 || msg==0x105) {
        int keep=eaten[k];eaten[k]=0;return keep;
    }
    if(msg!=0x100 && msg!=0x104)return 0;
    if(eaten[k])return 1;
    for(U i=0;i<SLOTS;++i) {
        U c=readPair(i);
        if(!c)continue;
        U a=c>>8,b=c&255;
        if(k!=a && k!=b)continue;
        if(!(GetAsyncKeyState((int)(k==a?b:a))&0x8000))continue;
        if((GetAsyncKeyState(16)|GetAsyncKeyState(17)|GetAsyncKeyState(18)|
            GetAsyncKeyState(91)|GetAsyncKeyState(92)|GetAsyncKeyState((int)k))&0x8000)return 0;
        eaten[k]=1;
        PostMessageW(window,ONPAIR,i,c);
        return 1;
    }
    return 0;
}
static void recordKey(U vk,int down,int repeat) {
    U k=simpleKey(vk);
    if(down) {
        if(repeat)return;
        if(!allowed(k)) {
            captured=held=0;
            captureError=TR(another_key);
        } else if(!held) {
            held=k;captured=0;captureError=0;
        } else if(k!=held && !captured) {
            captured=chordFor(held,k);
            if(!captured)captureError=TR(modifier_key);
        } else if(captured && k!=held) {
            captured=held=0;captureError=TR(pair_limit);
        }
    } else if(k==held) {
        if(!captured && !captureError)captured=chordFor(k,0);
        held=0;
    }
    InvalidateRect(window,0,0);
}
static int commitKey(void) {
    if(!captured || editing<0 || editing>=SLOTS)return 0;
    for(int i=0;i<SLOTS;++i)if(i!=editing && conflicts(captured,links[i].chord)) {
        captureError=TR(key_taken);return 0;
    }
    if(!plainPair(captured)) {
        if(!regKey(KEY_BASE+SLOTS,captured)) {
            captureError=TR(reserved);return 0;
        }
        UnregisterHotKey(window,KEY_BASE+SLOTS);
    }
    if(!storeLink((U)editing,bindPath,captured)) {
        captureError=TR(save_key_failed);return 0;
    }
    return 1;
}
