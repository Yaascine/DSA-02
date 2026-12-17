@echo off
rem start.bat - double-click to play. Builds the program the first time (needs Visual Studio with the
rem "Desktop development with C++" workload and MFC), then just opens it. "start.bat rebuild" builds again.
setlocal
cd /d "%~dp0"
set "EXE=build\gui\Release\TheGodExperiment.exe"
if /i "%~1"=="rebuild" goto build
if exist "%EXE%" goto run

:build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VS="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.ATLMFC -property installationPath`) do set "VS=%%i"
if not defined VS goto novs
set "CMAKE=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE%" set "CMAKE=cmake"
echo Building The God Experiment. The first time takes a few minutes...
"%CMAKE%" -B build -A x64 || goto failed
"%CMAKE%" --build build --config Release --target TheGodExperiment || goto failed

:run
start "" "%EXE%"
exit /b 0

:novs
echo Visual Studio with C++ and MFC was not found. Install the "Desktop development with C++" workload
echo and the "C++ MFC" component, then run this file again.
pause
exit /b 1

:failed
echo The build did not finish. The messages above say why.
pause
exit /b 1
