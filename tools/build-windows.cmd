@echo off
rem Build dist\TrayCalendar-x64.exe and -x86.exe with Visual Studio or Build Tools.
rem "build-windows.cmd test" also builds the simulated-clock exe for tests\windows\ui.ps1.
setlocal
cd /d "%~dp0.."
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual C++ build tools not found & exit /b 1
if not exist dist mkdir dist
copy /y hdays.dat dist\ >nul
call :one x64 vcvars64.bat || exit /b 1
call :one x86 vcvarsamd64_x86.bat || exit /b 1
if /i "%~1"=="test" call :fake || exit /b 1
exit /b 0

:one
setlocal
call "%VS%\VC\Auxiliary\Build\%2" >nul
if not exist build_output\%1 mkdir build_output\%1
rc /nologo /fo build_output\%1\app.res TrayCalendar.rc || exit /b 1
cl /nologo /W3 /O2 /MT /DWIN32 /DNDEBUG /D_WINDOWS /DUNICODE /D_UNICODE /Fobuild_output\%1\ /Fedist\TrayCalendar-%1.exe SystemTrayIcon.cpp TrayCalendar.cpp build_output\%1\app.res /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib advapi32.lib
exit /b %errorlevel%

:fake
setlocal
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist build_output\fake mkdir build_output\fake
copy /y hdays.dat build_output\ >nul
cl /nologo /w /O2 /MT /FItests\windows\fake_clock.h /DWIN32 /DNDEBUG /D_WINDOWS /DUNICODE /D_UNICODE /Fobuild_output\fake\ /Febuild_output\FakeClock.exe SystemTrayIcon.cpp TrayCalendar.cpp build_output\x64\app.res /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib shell32.lib advapi32.lib
exit /b %errorlevel%
