@echo off
rem Builds shadcn-vi's tests and preview with MSVC, runs the tests and renders docs\*.png.
rem SHVI_SDK = the unpacked shvi-sdk-0.4.0 (for the preview's text widths); BUILD_DIR = another build folder.
setlocal
if not defined SHVI_SDK set "SHVI_SDK=C:\dev\tools\shvi-sdk-0.4.0"
if not defined BUILD_DIR set "BUILD_DIR=%~dp0build"
if defined VSCMD_VER goto build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`call "%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 3
:build
cmake -S "%~dp0." -B "%BUILD_DIR%" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DSHVI_SDK="%SHVI_SDK%" >nul || exit /b 3
cmake --build "%BUILD_DIR%" || exit /b 3
ctest --test-dir "%BUILD_DIR%" --output-on-failure || exit /b 4
cmake --build "%BUILD_DIR%" --target preview || exit /b 5
