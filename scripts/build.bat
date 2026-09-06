@echo off
setlocal enabledelayedexpansion

rem Builds vmeta.exe (console) and vmetagui.exe (GUI): /W4 warnings, /O1 size optimization, no CRT (Win32 API only, x64).
rem Runs from the repository root regardless of where it is invoked from.
rem Pass /strict to treat warnings as errors (used by the test runner and CI).

pushd "%~dp0.."

set "STRICT="
if /I "%~1"=="/strict" set "STRICT=/WX"

if not exist build mkdir build

where cl >nul 2>nul
if not errorlevel 1 goto have_compiler

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo Error: MSVC not found. Run this from a "x64 Native Tools Command Prompt" or install Visual Studio with C++ tools.
    exit /b 1
)
set "VSPATH="
"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%TEMP%\vmeta_vspath.txt"
set /p VSPATH=<"%TEMP%\vmeta_vspath.txt"
del "%TEMP%\vmeta_vspath.txt" >nul 2>nul
if not defined VSPATH (
    echo Error: no Visual Studio installation with C++ tools was found.
    exit /b 1
)
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo Error: failed to initialize the x64 build environment.
    exit /b 1
)

:have_compiler
set "SOURCES=src\platform.c src\image.c src\meta_keys.c src\doc.c src\format.c src\riff.c src\mp4.c src\avi.c src\wave.c src\mkv.c src\flac.c src\main.c src\gui_main.c"

cl /nologo /W4 %STRICT% /O1 /GS- /GR- /Zl /Fo:build\ /c %SOURCES%
if errorlevel 1 exit /b 1

rc /nologo /fo build\app.res res\app.rc
if errorlevel 1 exit /b 1

set "SHARED_OBJS=build\platform.obj build\image.obj build\meta_keys.obj build\doc.obj build\format.obj build\riff.obj build\mp4.obj build\avi.obj build\wave.obj build\mkv.obj build\flac.obj build\app.res"

set "HARDEN=/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT"

link /NOLOGO /NODEFAULTLIB %HARDEN% /SUBSYSTEM:CONSOLE /ENTRY:entry_main /OUT:build\vmeta.exe %SHARED_OBJS% build\main.obj kernel32.lib shell32.lib
if errorlevel 1 exit /b 1

link /NOLOGO /NODEFAULTLIB %HARDEN% /SUBSYSTEM:WINDOWS /ENTRY:entry_gui /MANIFEST:EMBED /MANIFESTINPUT:res\app.manifest /OUT:build\vmetagui.exe %SHARED_OBJS% build\gui_main.obj kernel32.lib shell32.lib user32.lib gdi32.lib comctl32.lib comdlg32.lib dwmapi.lib uxtheme.lib advapi32.lib
if errorlevel 1 exit /b 1

echo Build succeeded: build\vmeta.exe and build\vmetagui.exe
popd
