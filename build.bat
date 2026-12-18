@echo off
setlocal
call "C:\Users\Administrator\app\Qt\qt6_msvc_env.bat"
cd /d "%~dp0"

if not exist build mkdir build
cd build

qmake6 ..\QtTextEditor.pro
if errorlevel 1 exit /b 1

nmake
if errorlevel 1 exit /b 1

windeployqt --release release\QtTextEditor.exe
if errorlevel 1 exit /b 1

echo [OK] Build complete: %CD%\release\QtTextEditor.exe
