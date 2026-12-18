#pragma once
#include "i18n_data.h"
static int language=LANG_RU,temporaryLanguage;
#define TR(id) (banks[language]+offsets[language][DM_T_##id])
static int languageIndex(Str code){
    for(int i=0;i<LANG_COUNT;++i)if(samePath(code,langCodes[i]))return i;
    return -1;
}
static void useLanguage(int index){
    if((U)index>=LANG_COUNT)index=LANG_EN;
    language=index;
    SetThreadUILanguage(langIDs[index]);
}
static int defaultLanguage(WORD system,int upgrade){
    if(upgrade)return LANG_RU;
    for(int i=0;i<LANG_COUNT;++i)if((system&1023)==(langIDs[i]&1023))return i;
    return LANG_EN;
}
static void loadLanguage(void){
    W code[12]={0};U len=sizeof(code);
    int index=-1;
    if(RegGetValueW(HKCU,settings,L"Language",2,0,code,&len)==0 && len>=4 && len<=sizeof(code)){
        code[COUNT(code)-1]=0;
        index=languageIndex(code);
    }
    if(index<0){
        H h=0;
        int upgrade=RegOpenKeyExW(HKCU,settings,0,1,&h)==0 && h;
        if(h)RegCloseKey(h);
        index=defaultLanguage(GetUserDefaultUILanguage(),upgrade);
        if(!upgrade && !temporaryLanguage)writeText(settings,L"Language",langCodes[index]);
    }
    useLanguage(index);
}
static int setLanguage(int index,int persist){
    if((U)index>=LANG_COUNT)return 0;
    if(persist && !writeText(settings,L"Language",langCodes[index]))return 0;
    useLanguage(index);
    notice=0;
    if(persist){
        H destinations[]={FindWindowW(windowClass,0),FindWindowExW(MSG_ONLY,0,tuiClass,0),FindWindowExW(MSG_ONLY,0,serviceClass,0)};
        for(U i=0;i<COUNT(destinations);++i)
            if(destinations[i] && destinations[i]!=window)PostMessageW(destinations[i],ONLANGUAGE,0,0);
    }
    return 1;
}
static Str translatedRef(Str ref,int old){
    if(ref)for(U i=0;i<COUNT(offsets[0]);++i)
        if(ref==banks[old]+offsets[old][i])return banks[language]+offsets[language][i];
    return ref;
}

#ifdef DM_CONSOLE
static int countForm(U n){
    if(!slavic[language])return n==1?0:3;
    if(n%10==1 && n%100!=11)return 0;
    if(n%10>=2 && n%10<=4 && !(n%100>=12 && n%100<=14))return 1;
    return 2;
}
static void formatCount(W *out,U size,U count){
    Str fmt=countLabels[language][countForm(count)];
    W digits[16];number(digits,COUNT(digits),count);
    U pos=0;
    while(*fmt && pos+1<size){
        if(*fmt=='{'){
            for(U j=0;digits[j] && pos+1<size;++j)out[pos++]=digits[j];
            while(*fmt && *fmt!='}')++fmt;
            if(*fmt)++fmt;
        }else out[pos++]=*fmt++;
    }
    out[pos]=0;
}
#endif
