#define DM_SETUP
#include "runtime.h"

/* Per-user package. Stage all files first, never overwrite a theme. */
typedef struct {Path dest,temp,backup;int staged,moved,placed;} Part;

static Path destDir,prompt;
static const Str files[]={L"\\DialMix.exe",L"\\console\\dialmix.exe",L"\\style.css",L"\\dark.css",L"\\LICENSE",L"\\THIRD_PARTY_NOTICES.md"};
enum { PARTS=COUNT(files) };
static Part parts[PARTS];

static int folder(Str path){
    if(CreateDirectoryW(path,0))return 1;
    U a=GetFileAttributesW(path);
    return a!=~0u && (a&0x410)==0x10;
}
static int stage(Part *p,int i){
    SET(p->dest,destDir);ADD(p->dest,files[i]);
    U attr=GetFileAttributesW(p->dest);
    if(attr!=~0u){
        if(attr&0x410)return 0;
        if(i==2 || i==3)return 1;
    }
    SET(p->temp,p->dest);ADD(p->temp,L".dm-new");
    SET(p->backup,p->dest);ADD(p->backup,L".dm-old");
    H info=FindResourceW(0,RESOURCE(200+i),RESOURCE(10));
    U len=info?SizeofResource(0,info):0;
    H memory=len?LoadResource(0,info):0;
    H blob=memory?LockResource(memory):0;
    if(!blob || GetFileAttributesW(p->backup)!=~0u)return 0;
    H file=CreateFileW(p->temp,0x40000000,0,0,1,128,0);
    if(file==(H)(S)-1)return 0;
    p->staged=1;
    U written=0;
    int ok=WriteFile(file,blob,len,&written,0) && written==len;
    return CloseHandle(file) && ok;
}
static int place(Part *p,int i){
    if(!p->staged)return 1;
    if((i<2 || i>3) && GetFileAttributesW(p->dest)!=~0u){
        if(!MoveFileExW(p->dest,p->backup,8))return 0;
        p->moved=1;
    }
    if(!MoveFileExW(p->temp,p->dest,8))return 0;
    p->placed=1;p->staged=0;
    return 1;
}
static int installAll(void){
    int ok=1;
    for(int i=0;i<PARTS && ok;++i)ok=stage(parts+i,i);
    for(int i=0;i<PARTS && ok;++i)ok=place(parts+i,i);
    for(int i=PARTS-1;i>=0;--i){
        Part *p=parts+i;
        if(p->staged)DeleteFileW(p->temp);
        if(!ok && p->placed)DeleteFileW(p->dest);
        if(p->moved){
            if(ok)DeleteFileW(p->backup);
            else MoveFileExW(p->backup,p->dest,8);
        }
    }
    return ok;
}
static int runSetup(void){
    temporaryLanguage=1;loadLanguage();
    if(SHGetFolderPathW(0,0x1c,0,0,destDir)!=0 || !*destDir || length(destDir)>190)return 4;
    ADD(destDir,L"\\Programs");
    SET(prompt,TR(setup_confirm));ADD(prompt,L"\r\n\r\n");ADD(prompt,destDir);ADD(prompt,L"\\DialMix");
    if(MessageBoxW(0,prompt,TR(setup_caption),0x124)!=6)return 0;
    if(!folder(destDir))return 4;
    ADD(destDir,L"\\DialMix");
    if(!folder(destDir))return 4;
    SET(prompt,destDir);ADD(prompt,L"\\console");
    if(!folder(prompt) || !installAll())return 4;
    SET(prompt,TR(setup_done));ADD(prompt,L"\r\n\r\n");ADD(prompt,destDir);
    if(MessageBoxW(0,prompt,TR(setup_caption),0x44)==6)ShellExecuteW(0,L"open",destDir,0,0,1);
    return 0;
}
static int installer(void){
    int result=runSetup();
    if(result)MessageBoxW(0,TR(setup_error),TR(setup_caption),0x10);
    return result;
}
#ifdef _MSC_VER
int WinMain(H a,H b,char *args,int n){(void)a;(void)b;(void)args;(void)n;return installer();}
#else
void Start(void){ExitProcess((U)installer());}
#endif
