@echo off
rem usage: build_v2.cmd dock ^| start ^| loader   (output goes to ..\build)
call "C:\\Program Files (x86)\\Microsoft Visual Studio\\2022\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul
cd /d "%~dp0"
mkdir ..\build\%1 2>nul
set F=/nologo /std:c++20 /EHsc /O1 /MT /W3 /bigobj /Fo..\build\%1\
if "%1"=="loader" cl %F% /Fe..\build\MochaDock2.exe loader_v2.cpp user32.lib advapi32.lib ole32.lib /link /SUBSYSTEM:WINDOWS /ENTRY:wmainCRTStartup
if "%1"=="dock" cl %F% /LD /Fe..\build\MochaDock37.dll dock_v2.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /DEF:dock.def /IMPLIB:..\build\dock\x.lib
if "%1"=="docktest" cl %F% /DMOCHA_TEST /LD /Fe..\build\MochaDock26t.dll dock_v2.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /DEF:dock.def /IMPLIB:..\build\docktest\x.lib
if "%1"=="start" cl %F% /LD /Fe..\build\MochaStart4.dll start.cpp windowsapp.lib user32.lib ole32.lib /link /DEF:dock.def /IMPLIB:..\build\start\x.lib
if "%1"=="glass" cl %F% /LD /Fe..\build\MochaGlass20.dll glass.cpp windowsapp.lib user32.lib ole32.lib advapi32.lib /link /DEF:dock.def /IMPLIB:..\build\glass\x.lib
if "%1"=="host" cl %F% /DMOCHA_TEST /Fe..\build\cardhost.exe cardhost.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="card" cl %F% /Fe..\build\MochaCard.exe card.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="cardtest" cl %F% /DMOCHA_TEST /Fe..\build\MochaCardT.exe card.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="launchtest" cl %F% /Fe..\build\launchtest.exe launchtest.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib
if "%1"=="look" cl %F% /DMOCHA_TEST /Fe..\build\lookhost.exe lookhost.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="bench" cl %F% /DMOCHA_TEST /Fe..\build\glowbench.exe glowbench.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="files" cl %F% /Iwinui /LD /Fe..\build\MochaFiles15.dll files.cpp filesglass.cpp windowsapp.lib dwmapi.lib uxtheme.lib CoreMessaging.lib comctl32.lib gdi32.lib user32.lib ole32.lib advapi32.lib shell32.lib /link /DEF:dock.def /IMPLIB:..\build\files\x.lib
if "%1"=="filestest" cl %F% /Fe..\build\filestest.exe filestest.cpp user32.lib ole32.lib advapi32.lib
if "%1"=="fileslog" cl %F% /DFILES_LOG /Iwinui /LD /Fe..\build\%OUT%.dll files.cpp filesglass.cpp windowsapp.lib dwmapi.lib uxtheme.lib CoreMessaging.lib comctl32.lib gdi32.lib user32.lib ole32.lib advapi32.lib shell32.lib /link /MAP:..\build\%OUT%.map /DEF:dock.def /IMPLIB:..\build\fileslog\x.lib
if "%1"=="menu" cl %F% %MENUDEF% /LD /Iwinui /Fe..\build\MochaMenu1.dll menu.cpp menuglass.cpp old.cpp windowsapp.lib CoreMessaging.lib comctl32.lib ole32.lib minhook\src\buffer.c minhook\src\hook.c minhook\src\trampoline.c minhook\src\hde\hde64.c user32.lib gdi32.lib uxtheme.lib dwmapi.lib uuid.lib /link /IMPLIB:..\build\menu\x.lib
if "%1"=="menutest" cl %F% /Fe..\build\menutest.exe menutest.cpp user32.lib gdi32.lib shell32.lib ole32.lib uuid.lib
if "%1"=="oldtest" cl %F% /Fe..\build\oldtest.exe /D_CRT_SECURE_NO_WARNINGS oldtest.cpp user32.lib gdi32.lib shell32.lib ole32.lib uuid.lib /link /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="menuin" cl %F% /Fe..\build\menuin.exe menuin.cpp user32.lib
if "%1"=="menustress" cl %F% /D_CRT_SECURE_NO_WARNINGS /Fe..\build\menustress.exe menustress.cpp user32.lib gdi32.lib shell32.lib ole32.lib uuid.lib psapi.lib /link /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="menuin2" cl %F% /Fe..\build\menuin2.exe menuin2.cpp user32.lib advapi32.lib
if "%1"=="dockin" cl %F% /Fe..\build\dockin.exe dockin.cpp user32.lib advapi32.lib
if "%1"=="docklog" cl %F% /DDOCK_LOG %LOOK% /D_CRT_SECURE_NO_WARNINGS /LD /Fe..\build\%OUT%.dll dock_v2.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /DEF:dock.def /IMPLIB:..\build\docklog\x.lib
if "%1"=="photoback" cl %F% /D_CRT_SECURE_NO_WARNINGS /Fe..\build\photoback.exe photoback.cpp user32.lib gdi32.lib shell32.lib /link /SUBSYSTEM:WINDOWS
if "%1"=="clock" cl %F% /D_CRT_SECURE_NO_WARNINGS /Fe..\build\MochaClock.scr clock.cpp windowsapp.lib user32.lib ole32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="bar" cl %F% /DMOCHA_TEST /Fe..\build\barhost.exe barhost.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="notch" cl %F% /DMOCHA_TEST /Fe..\build\notchhost.exe notchhost.cpp windowsapp.lib ws2_32.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
if "%1"=="peek" cl %F% /D_CRT_SECURE_NO_WARNINGS /LD /Fe..\build\MochaPeek2.dll peek.cpp windowsapp.lib user32.lib ole32.lib /link /EXPORT:PeekAdd /EXPORT:PeekOff /IMPLIB:..\build\peek\x.lib
if "%1"=="peekhost" cl %F% /DMOCHA_TEST /D_CRT_SECURE_NO_WARNINGS /Fe..\build\peekhost.exe peekhost.cpp windowsapp.lib user32.lib ole32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:cardhost.manifest
