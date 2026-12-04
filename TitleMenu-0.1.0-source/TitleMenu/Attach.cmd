@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "menuFolder=%~dp0"
if exist "%menuFolder%TitleAttach.exe" goto launch
set "menuFolder=%~dp0dist\TitleMenu-0.1.0-win64\"
if exist "%menuFolder%TitleAttach.exe" goto launch
echo The compiled TitleMenu package was not found.
echo Extract the runtime ZIP, or build using scripts\build.ps1.
pause
exit /b 2
:launch
pushd "%menuFolder%" || exit /b 1
"%menuFolder%TitleAttach.exe" %*
set "menuExit=%ERRORLEVEL%"
popd
pause
exit /b %menuExit%
