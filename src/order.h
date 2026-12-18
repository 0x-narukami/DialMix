#pragma once
#define PER_MIX 6
#define PER_KEYS 4
#define PER_LIBRARY 6
#define CAPACITY 512
static BYTE seenMixer[CAPACITY];
static W *catalog[CAPACITY];
static W emptyPath[1];
static U pathLengths[CAPACITY];
static Path foregroundPath;
static U catalogSize;
static void freeOrder(void){
    catalogSize=0;
    for(U i=0;i<CAPACITY;++i){
        if(catalog[i] && catalog[i]!=emptyPath)HeapFree(GetProcessHeap(),0,catalog[i]);
        catalog[i]=0;pathLengths[i]=0;
    }
}
static int setPath(U id,Str path){
    U n=length(path);
    W *stored=n?HeapAlloc(GetProcessHeap(),0,(n+1)*sizeof(W)):0;
    catalog[id]=stored?stored:emptyPath;
    if(!stored)return 0;
    pathLengths[id]=n;
    copyText(stored,n+1,path);
    return 1;
}
static U recentOrder[CAPACITY],userOrder[CAPACITY];
static int mixIds[MAX_APPS],manual,drag=-1,dropAt,dragY,dragBias;
static int shiftY[MAX_APPS],moving,dialogOpen;
static H focusHook,lastWindow;
static int heldRows(void) {
    return page==MIXLIST && (drag>=0 || typing || pressed || moving || dialogOpen);
}
static void appKey(U i,W *key) {
    W suffix[16];number(suffix,16,i);copyText(key,32,L"App.");appendText(key,32,suffix);
}
static void saveRanks(U *ranks) {
    RegSetKeyValueW(HKCU,settings,ranks==userOrder?L"ManualOrder":L"FocusOrder",3,ranks,sizeof(U)*catalogSize);
}
static void readRanks(U *ranks,Str key) {
    static U raw[CAPACITY];
    BYTE seen[CAPACITY]={0};
    U size=sizeof(raw),n=0;
    if(RegGetValueW(HKCU,settings,key,8,0,raw,&size)==0 && !(size%4)) {
        for(U j=0;j<size/4;++j)if(raw[j]<catalogSize && !seen[raw[j]]) {
            seen[raw[j]]=1;ranks[n++]=raw[j];
        }
    }
    for(U i=0;i<catalogSize;++i)if(!seen[i])ranks[n++]=i;
}
static void loadOrder(void) {
    freeOrder();
    manual=readNumber(L"Manual",0)==1;
    catalogSize=readNumber(L"CatalogSize",0);
    if(catalogSize>CAPACITY)catalogSize=0;
    for(U i=0;i<catalogSize;++i) {
        W key[32];appKey(i,key);
        static Path value;
        if(!readText(settings,key,value) || !isExe(value))value[0]=0;
        setPath(i,value);
    }
    U bytes=sizeof(seenMixer);
    if(RegGetValueW(HKCU,settings,L"InMixer",8,0,seenMixer,&bytes)!=0 || bytes>catalogSize)bytes=0;
    for(U i=bytes;i<CAPACITY;++i)seenMixer[i]=0;
    readRanks(userOrder,L"ManualOrder");readRanks(recentOrder,L"FocusOrder");
}
static int catalogId(Str file,int add) {
    U n=length(file);
    for(U i=0;i<catalogSize;++i)if(pathLengths[i]==n && samePath(file,catalog[i]))return (int)i;
    if(!add || catalogSize>=CAPACITY || !isExe(file))return -1;
    U i=catalogSize;
    if(!setPath(i,file))return -1;
    ++catalogSize;
    W key[32];appKey(i,key);
    userOrder[i]=recentOrder[i]=i;
    if(writeText(settings,key,file))writeNumber(L"CatalogSize",catalogSize);
    return (int)i;
}
static int rowId[MAX_APPS],rowIndex[CAPACITY];
static void orderRows(void) {
    U *rank=manual?userOrder:recentOrder;
    int edited=0;
    for(U i=0;i<appCount;++i) {
        int id=rowId[i]=catalogId(apps[i].path,1);
        if(id<0 || seenMixer[id])continue;
        seenMixer[id]=1;edited=1;
        U j=0;
        while(j<catalogSize && userOrder[j]!=(U)id)++j;
        while(j+1<catalogSize){userOrder[j]=userOrder[j+1];++j;}
        userOrder[catalogSize-1]=(U)id;
    }
    if(edited) {
        saveRanks(userOrder);
        RegSetKeyValueW(HKCU,settings,L"InMixer",3,seenMixer,catalogSize);
    }
    dm_sort(rank,catalogSize,rowId,appCount,mixIds,rowIndex);
    listOffset=clamp(listOffset,0,appCount>PER_MIX?(int)appCount-PER_MIX:0);
}
static int rememberFocus(Str file) {
    int id=-1;
    for(U i=0;i<appCount;++i)if(samePath(file,apps[i].path)){id=rowId[i];break;}
    if(id<0 || recentOrder[0]==(U)id)return 0;
    if(!dm_focus(recentOrder,catalogSize,(U)id))return 0;
    saveRanks(recentOrder);
    if(!manual && !heldRows()) {
        listOffset=0;orderRows();
        if(page==MIXLIST){hover=tooltip=0;InvalidateRect(window,0,0);}
    }
    return 1;
}
static int pollMixer(void) {
    if(heldRows())return 0;
    int previous[MAX_APPS];U count=appCount;
    for(U i=0;i<count;++i)previous[i]=rowId[mixIds[i]];
    status=scan(target,1,0);orderRows();
    if(*foregroundPath)rememberFocus(foregroundPath);
    if(count!=appCount)return 1;
    for(U i=0;i<count;++i)if(previous[i]<0 || previous[i]!=rowId[mixIds[i]])return 1;
    return 0;
}
static void trackFocus(H other) {
    if(!other || other==window || other==popup || other==lastWindow)return;
    lastWindow=other;
    U pid=0,n=PATH_CAP;
    GetWindowThreadProcessId(other,&pid);
    if(!pid)return;
    H process=OpenProcess(0x1000,0,pid);
    if(!process)return;
    static Path file;
    int ok=QueryFullProcessImageNameW(process,0,file,&n);
    CloseHandle(process);
    if(!ok || n>=PATH_CAP)return;
    file[n]=0;
    Str name=namePart(file);
    if(!isExe(file) || samePath(name,L"explorer.exe") || samePath(name,L"ShellExperienceHost.exe") ||
       samePath(name,L"SearchHost.exe") || samePath(name,L"StartMenuExperienceHost.exe"))return;
    SET(foregroundPath,file);
    rememberFocus(file);
}
static void foregroundChanged(H hook,U ev,H other,int obj,int child,U thread,U time) {
    (void)hook;(void)ev;(void)obj;(void)child;(void)thread;(void)time;
    if(other && other!=window && other!=popup)PostMessageW(window,ONFOCUS,0,(S)other);
}
static void moveRow(int a,int b,int animate) {
    if(!manual || a==b || a<0 || b<0 || a>=(int)appCount || b>=(int)appCount)return;
    int index=mixIds[a],d=a<b?1:-1;
    if(animate)for(int i=a;i!=b;i+=d)shiftY[mixIds[i+d]]=53*d;
    dm_move(mixIds,appCount,a,b);
    if(animate)shiftY[index]=clamp((a-b)*53,-53,53);
    dm_store(userOrder,catalogSize,rowId,appCount,mixIds,rowIndex);
    saveRanks(userOrder);hover=tooltip=0;
    if(animate){moving=1;SetTimer(window,ANIMATE,16,0);}
    if(window)InvalidateRect(window,0,0);
}
