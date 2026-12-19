@echo off
setlocal
call "C:\Users\Administrator\app\Qt\qt6_msvc_env.bat"
cd /d "%~dp0"

cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
if errorlevel 1 exit /b 1

cmake --build build-cmake --config Release
if errorlevel 1 exit /b 1

windeployqt --release --no-translations build-cmake\QtTextEditor.exe
if errorlevel 1 exit /b 1

echo [OK] Build complete: %CD%\build-cmake\QtTextEditor.exe