@echo off
setlocal
cd /d "%~dp0"
python ..\build\assets.py || exit /b 1
python ..\build\locales.py || exit /b 1
rc /nologo DialMix.rc || exit /b 1
cl /nologo /std:c11 /O2 /Gy /Gw /MT /utf-8 /W4 /DUNICODE /D_UNICODE DialMix.c DialMix.res /link /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /MACHINE:X64 /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /OUT:DialMix.exe kernel32.lib user32.lib gdi32.lib advapi32.lib ole32.lib shell32.lib comdlg32.lib gdiplus.lib crypt32.lib
if errorlevel 1 exit /b 1
if not exist console mkdir console
rc /nologo /d DM_CONSOLE_RES /fo console.res DialMix.rc || exit /b 1
cl /nologo /std:c11 /O2 /Gy /Gw /MT /utf-8 /W4 /DUNICODE /D_UNICODE console.c console.res /link /OPT:REF /OPT:ICF /SUBSYSTEM:CONSOLE /MACHINE:X64 /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /OUT:console\dialmix.exe kernel32.lib user32.lib advapi32.lib ole32.lib shell32.lib
if errorlevel 1 exit /b 1
rc /nologo setup.rc || exit /b 1
cl /nologo /std:c11 /O2 /Gy /Gw /MT /utf-8 /W4 /DUNICODE /D_UNICODE setup.c setup.res /link /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /MACHINE:X64 /MANIFEST:NO /DYNAMICBASE /NXCOMPAT /OUT:Setup.exe kernel32.lib user32.lib advapi32.lib shell32.lib
exit /b %errorlevel%
