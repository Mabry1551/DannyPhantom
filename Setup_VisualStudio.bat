@echo off
setlocal EnableDelayedExpansion
title Danny Phantom - Visual Studio setup
rem The installer must start with administrator rights, so this window reopens itself as administrator.
net session >nul 2>&1
if errorlevel 1 (
    echo Asking Windows for administrator permission...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
rem Adds the Visual Studio 2022 parts Unreal Engine 5.8 needs to compile this project.
rem Windows will ask for permission once. Close the Visual Studio Installer window before running this.
set "VSI=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
set "OUT=%~dp0Saved\ClaudeBridge"
if not exist "%OUT%" mkdir "%OUT%"
if not exist "%VSI%\setup.exe" (
    echo Visual Studio Installer was not found. Install Visual Studio 2022 Community first.
    pause
    exit /b 1
)
set "VSPATH="
for /f "usebackq delims=" %%P in (`"%VSI%\vswhere.exe" -latest -products * -property installationPath`) do set "VSPATH=%%P"
if not defined VSPATH (
    echo No Visual Studio install was found. Install Visual Studio 2022 Community first.
    pause
    exit /b 1
)
echo Visual Studio: %VSPATH%
echo Adding the Unreal Engine components. A progress window will open; this can take a while.
"%VSI%\setup.exe" modify --installPath "%VSPATH%" --add Microsoft.VisualStudio.Workload.NativeGame --add Microsoft.VisualStudio.Workload.NativeDesktop --add Microsoft.VisualStudio.Workload.ManagedDesktop --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.22621 --add Microsoft.Net.Component.4.8.SDK --add Microsoft.Net.Component.4.6.2.TargetingPack --passive --norestart
set "RC=!ERRORLEVEL!"
echo.
echo Finished with code !RC! (0 or 3010 means success).
> "%OUT%\vs_setup_result.txt" echo %DATE% %TIME% exit !RC!
"%VSI%\vswhere.exe" -all -products * -format json > "%OUT%\vs_installed.json" 2>nul
if not "!RC!"=="0" if not "!RC!"=="3010" (
    set "N=0"
    for /f "delims=" %%F in ('dir /b /o-d "%TEMP%\dd_*.log" 2^>nul') do (
        if !N! LSS 6 copy /y "%TEMP%\%%F" "%OUT%\vslog_%%F.txt" >nul
        set /a N+=1
    )
    echo The log files were copied for Claude to read.
)
pause
