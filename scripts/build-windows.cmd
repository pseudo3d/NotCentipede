@echo off
rem Builds the port with MSVC (x64) using the CMake and Ninja bundled with
rem Visual Studio / Build Tools. Usage: scripts\build-windows.cmd [Debug|Release]
setlocal
set CONFIG=%1
if "%CONFIG%"=="" set CONFIG=Release

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VSDIR=%%i
if "%VSDIR%"=="" (
  echo Visual Studio C++ build tools not found.
  exit /b 1
)
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

set ROOT=%~dp0..
cmake -S "%ROOT%" -B "%ROOT%\build\windows-%CONFIG%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% || exit /b 1
cmake --build "%ROOT%\build\windows-%CONFIG%" || exit /b 1
echo Built to %ROOT%\build\windows-%CONFIG%
