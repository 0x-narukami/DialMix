#pragma once
static Path iconsDir,newFile,importFile;
static H worker;
static int converting,abandon;
static int pathExists(Str file) {
    U attr=GetFileAttributesW(file);
    return attr!=0xffffffff && !(attr&16);
}
static void joinIcon(W *dst,Str name) {
    copyText(dst,PATH_CAP,iconsDir);appendText(dst,PATH_CAP,name);
}
static H readBytes(Str file,U limit,U *size) {
    H f=CreateFileW(file,0x80000000,1,0,3,128,0),buf=0;
    if(f==(H)(S)-1 || !f)return 0;
    U hi=0,n=GetFileSize(f,&hi);
    if(!hi && n>0 && n<=limit) {
        buf=HeapAlloc(GetProcessHeap(),8,n+1);
        if(buf && (!ReadFile(f,buf,n,size,0) || *size!=n)) {
            HeapFree(GetProcessHeap(),0,buf);buf=0;
        }
    }
    CloseHandle(f);return buf;
}
static int writeBytes(H file,const void *buf,U n) {
    U written=0;
    return WriteFile(file,buf,n,&written,0) && written==n;
}
static int writePage(Str file,int svg) {
    // The chosen file is always an inert data image. Never navigate to an SVG.
    static const char prefix[]="<!doctype html><meta charset=utf-8>"
        "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; script-src 'unsafe-inline'; img-src data:\">"
        "<body><img id=pic src=\"data:image/";
    static const char suffix[]="\"><script>window.onload=()=>{const i=document.getElementById('pic'),"
        "w=i.naturalWidth,h=i.naturalHeight;if(!w||!h||w*h>67108864)return;"
        "const c=document.createElement('canvas'),s=512/Math.max(w,h);c.width=c.height=512;"
        "const g=c.getContext('2d');g.imageSmoothingQuality='high';"
        "g.drawImage(i,(512-w*s)/2,(512-h*s)/2,w*s,h*s);"
        "document.body.textContent='DMIX'+c.toDataURL('image/png').split(',')[1]+'!';}</script></body>";
    U size=0,count=0;
    BYTE *data=readBytes(importFile,16*1024*1024,&size);
    if(!data)return 0;
    int ok=0;
    CryptBinaryToStringA(data,size,0x40000001,0,&count);
    char *encoded=count?HeapAlloc(GetProcessHeap(),0,count):0;
    if(encoded && CryptBinaryToStringA(data,size,0x40000001,encoded,&count)) {
        H f=CreateFileW(file,0x40000000,0,0,2,128,0);
        if(f!=(H)(S)-1) {
            ok=writeBytes(f,prefix,sizeof(prefix)-1) &&
               (svg?writeBytes(f,"svg+xml;base64,",15):writeBytes(f,"webp;base64,",12)) &&
               writeBytes(f,encoded,count) && writeBytes(f,suffix,sizeof(suffix)-1);
            CloseHandle(f);
        }
    }
    if(encoded)HeapFree(GetProcessHeap(),0,encoded);
    HeapFree(GetProcessHeap(),0,data);
    return ok;
}
static int decodePage(Str file) {
    U n=0;
    char *buf=readBytes(file,4*1024*1024,&n);
    if(!buf)return 0;
    int ok=0;
    for(U i=0;i+8<n;++i) {
        if(buf[i]!='>' || buf[i+1]!='D' || buf[i+2]!='M' || buf[i+3]!='I' || buf[i+4]!='X')continue;
        U start=i+5,end=start;
        while(end<n && buf[end]!='!')++end;
        U bytes=n;
        BYTE *png=HeapAlloc(GetProcessHeap(),0,bytes);
        if(png && end<n && CryptStringToBinaryA(buf+start,end-start,1,png,&bytes,0,0)
           && bytes>32 && png[0]==137 && png[1]=='P' && png[2]=='N' && png[3]=='G') {
            H f=CreateFileW(newFile,0x40000000,0,0,2,128,0);
            if(f!=(H)(S)-1){ok=writeBytes(f,png,bytes);CloseHandle(f);}
        }
        if(png)HeapFree(GetProcessHeap(),0,png);
        break;
    }
    HeapFree(GetProcessHeap(),0,buf);
    return ok;
}
static int findRenderer(W *exe) {
    static const Str paths[]={L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe",
        L"%ProgramFiles%\\Microsoft\\Edge\\Application\\msedge.exe",
        L"%ProgramFiles%\\Google\\Chrome\\Application\\chrome.exe",
        L"%ProgramFiles(x86)%\\Google\\Chrome\\Application\\chrome.exe",
        L"%LOCALAPPDATA%\\Google\\Chrome\\Application\\chrome.exe",
        L"%LOCALAPPDATA%\\Microsoft\\Edge\\Application\\msedge.exe"};
    for(U i=0;i<COUNT(paths);++i) {
        U n=ExpandEnvironmentStringsW(paths[i],exe,PATH_CAP);
        if(n>3 && n<PATH_CAP && exe[1]==':' && pathExists(exe))return 1;
    }
    return 0;
}
static U convertImage(H svg) {
    static Path browser,html,out;
    static W cmd[PATH_CAP*4];
    joinIcon(html,L"render.html");joinIcon(out,L"render.txt");
    int result=0;
    if(!findRenderer(browser)){result=2;goto done;}
    if(!writePage(html,svg!=0))goto done;
    SET(cmd,L"\"");ADD(cmd,browser);
    ADD(cmd,L"\" --headless=new --no-first-run --no-default-browser-check --disable-background-networking"
        L" --disable-extensions --disable-sync --disable-component-update --disable-gpu --disable-logging"
        L" --user-data-dir=\"");ADD(cmd,iconsDir);
    ADD(cmd,L"Renderer\" --dump-dom \"");ADD(cmd,html);ADD(cmd,L"\"");
    Security sec={sizeof(sec),0,1};
    H sink=CreateFileW(L"NUL",0xc0000000,3,&sec,3,128,0);
    H log=CreateFileW(out,0x40000000,1,&sec,2,128,0);
    if(sink!=(H)(S)-1 && log!=(H)(S)-1) {
        StartInfo si={0};ProcessInfo pi={0};
        si.size=sizeof(si);si.flags=0x101;si.output=log;si.error=si.input=sink;
        if(CreateProcessW(browser,cmd,0,0,1,0x8000000,0,0,&si,&pi)) {
            CloseHandle(pi.thread);
            for(int i=0;i<150;++i) {
                if(WaitForSingleObject(pi.process,100)==0){result=1;break;}
            }
            CloseHandle(pi.process);
        }
    }
    if(log!=(H)(S)-1)CloseHandle(log);
    if(sink!=(H)(S)-1)CloseHandle(sink);
    if(result==1)result=decodePage(out);
done:
    DeleteFileW(html);DeleteFileW(out);
    PostMessageW(window,ONIMAGE,(U)result,0);
    return (U)result;
}
