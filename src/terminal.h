#pragma once
typedef struct {short x,y;} Cell;
typedef struct {Cell size,cursor;WORD attr;short left,top,right,bottom;Cell maximum;} ConsoleInfo;
typedef struct {WORD type,pad;union {
    struct {int down;WORD repeat,vk,scan;W ch;U state;} key;
    struct {Cell pos;U buttons,state,flags;} mouse;
};} InputEvent;
_Static_assert(sizeof(InputEvent)==20 && sizeof(ConsoleInfo)==22,"Console ABI");
API(KERNEL32,H,GetStdHandle,(U));
API(KERNEL32,int,GetConsoleMode,(H,U*));
API(KERNEL32,int,SetConsoleMode,(H,U));
API(KERNEL32,int,GetConsoleScreenBufferInfo,(H,ConsoleInfo*));
API(KERNEL32,int,WriteConsoleW,(H,Str,U,U*,H));
API(KERNEL32,int,ReadConsoleInputW,(H,InputEvent*,U,U*));
API(KERNEL32,int,WideCharToMultiByte,(U,U,Str,int,char*,int,Str,int*));
API(KERNEL32,void,Sleep,(U));
API(KERNEL32,int,SetConsoleCtrlHandler,(int (*)(U),int));
API(SHELL32,W**,CommandLineToArgvW,(Str,int*));
API(USER32,U,MsgWaitForMultipleObjectsEx,(U,const H*,U,U,U));
