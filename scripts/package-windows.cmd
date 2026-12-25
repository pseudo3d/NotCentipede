@echo off
rem Builds a release and packages it as a zip for players.
rem Usage: scripts\package-windows.cmd
rem
rem The package holds the game, the data extractor and the player guide.
rem It never holds Apeiron's own files: players extract those from their
rem own copy (see docs\PLAYING.md).
setlocal
set ROOT=%~dp0..
call "%~dp0build-windows.cmd" Release || exit /b 1

for /f "tokens=3" %%v in ('findstr /r /c:"project(apeiron_port VERSION" "%ROOT%\CMakeLists.txt"') do set VERSION=%%v
set NAME=apeiron-port-%VERSION%-windows-x64
set OUT=%ROOT%\build\package
set PKG=%OUT%\%NAME%

if exist "%PKG%" rmdir /s /q "%PKG%"
if exist "%OUT%\%NAME%.zip" del "%OUT%\%NAME%.zip"
mkdir "%PKG%\extract" || exit /b 1

copy /y "%ROOT%\build\windows-Release\apeiron.exe" "%PKG%\" >nul || exit /b 1
for %%f in (apeiron_extract.py hfs.py hfsplus.py rsrc.py) do (
  copy /y "%ROOT%\tools\extract\%%f" "%PKG%\extract\" >nul || exit /b 1
)
copy /y "%ROOT%\docs\PLAYING.md" "%PKG%\README.txt" >nul || exit /b 1
copy /y "%ROOT%\PERMISSION.md" "%PKG%\PERMISSION.txt" >nul || exit /b 1

rem Refuse to package anything that looks like game data.
for /r "%PKG%" %%f in (*.rsrc *.dsk *.img *.hfs) do (
  echo Game data found in the package: %%f
  exit /b 1
)

rem Windows 10's own tar writes a standard zip (forward-slash paths).
"%SystemRoot%\System32\tar.exe" -a -c -f "%OUT%\%NAME%.zip" -C "%OUT%" "%NAME%" || exit /b 1
echo Packaged %OUT%\%NAME%.zip
