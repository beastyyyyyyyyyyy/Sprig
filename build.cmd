@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
set opts=/nologo /std:c++17 /utf-8 /EHsc /W4 /O1 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00
set libs=user32.lib gdi32.lib shell32.lib gdiplus.lib winmm.lib dwmapi.lib ole32.lib uuid.lib delayimp.lib
set linkopts=/DELAYLOAD:gdiplus.dll /DELAYLOAD:winmm.dll /DELAYLOAD:dwmapi.dll
rc /nologo Sprig.rc || exit /b 1
if /i "%1"=="test" (
 cl %opts% /DTESTING Sprig.cpp Sprig.res /Fe:Check.exe %libs% /link %linkopts% /SUBSYSTEM:CONSOLE
 if errorlevel 1 exit /b 1
 Check.exe || exit /b 1
 exit /b 0
)
if /i "%1"=="bench" (
 cl %opts% /DBENCHMARK Sprig.cpp Sprig.res /Fe:Bench.exe %libs% /link %linkopts% /SUBSYSTEM:CONSOLE
 if errorlevel 1 exit /b 1
 exit /b 0
)
cl %opts% Sprig.cpp Sprig.res /Fe:Sprig.exe %libs% /link %linkopts% /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /MANIFEST:EMBED /MANIFESTINPUT:Sprig.manifest
