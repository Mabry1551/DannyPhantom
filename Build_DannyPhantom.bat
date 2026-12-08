@echo off
setlocal EnableExtensions EnableDelayedExpansion
title Danny Phantom - C++ build (leave this window open)

rem ==========================================================================
rem  Builds the Danny Phantom C++ and reopens the editor.
rem  Claude starts this from inside the editor (through the Claude bridge) and
rem  passes the editor's process ID; this waits for that editor to close,
rem  removes files queued in Saved\ClaudeBridge\pending_delete.txt, builds,
rem  and reopens the project. You can also double-click it with the editor closed.
rem  If the build fails, this window waits for Claude to fix the code and
rem  write Saved\ClaudeBridge\build_retry.txt, then builds again.
rem ==========================================================================
set "UE_ROOT="
set "UE_VERSION=5.8"
set "PROJECT_DIR=%~dp0"
if "%PROJECT_DIR:~-1%"=="\" set "PROJECT_DIR=%PROJECT_DIR:~0,-1%"
set "PROJECT=%PROJECT_DIR%\DannyPhantom.uproject"
set "BRIDGE=%PROJECT_DIR%\Saved\ClaudeBridge"
set "LOG=%PROJECT_DIR%\Saved\Logs\Claude_Build.log"
set "STATUS=%BRIDGE%\build_status.txt"
set "RETRY=%BRIDGE%\build_retry.txt"
if not exist "%BRIDGE%" mkdir "%BRIDGE%"
if not exist "%PROJECT_DIR%\Saved\Logs" mkdir "%PROJECT_DIR%\Saved\Logs"

rem ---- Find the engine ------------------------------------------------------
if exist "B:\UE_%UE_VERSION%\Engine\Build\BatchFiles\Build.bat" set "UE_ROOT=B:\UE_%UE_VERSION%"
if not defined UE_ROOT (
    for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\%UE_VERSION%" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "UE_ROOT=%%B"
)
if not defined UE_ROOT (
    for %%D in (C D E F G H I J K) do (
        if not defined UE_ROOT if exist "%%D:\UE_%UE_VERSION%\Engine\Build\BatchFiles\Build.bat" set "UE_ROOT=%%D:\UE_%UE_VERSION%"
        if not defined UE_ROOT if exist "%%D:\Program Files\Epic Games\UE_%UE_VERSION%\Engine\Build\BatchFiles\Build.bat" set "UE_ROOT=%%D:\Program Files\Epic Games\UE_%UE_VERSION%"
    )
)
if not defined UE_ROOT (
    echo [ERROR] Could not find Unreal Engine %UE_VERSION%. Set UE_ROOT at the top of this file.
    >"%STATUS%" echo FAILED no engine found
    pause
    exit /b 1
)
echo Engine:  %UE_ROOT%
echo Project: %PROJECT%
echo.

rem ---- Wait for the editor that started this to close -----------------------
set "EDITOR_PID=%~1"
if "%EDITOR_PID%"=="" goto afterwait
echo Waiting for the editor (process %EDITOR_PID%) to close...
set /a WAITED=0
:waitclose
tasklist /FI "PID eq %EDITOR_PID%" 2>nul | find "%EDITOR_PID%" >nul
if errorlevel 1 goto closed
timeout /t 2 /nobreak >nul
set /a WAITED+=2
if !WAITED! LSS 300 goto waitclose
echo [ERROR] The editor did not close within 5 minutes.
>"%STATUS%" echo FAILED editor did not close
pause
exit /b 1
:closed
timeout /t 2 /nobreak >nul
:afterwait

rem ---- Remove files queued while the editor had them open -------------------
if exist "%BRIDGE%\pending_delete.txt" (
    echo Removing queued files...
    set /a REMOVED=0
    for /f "usebackq delims=" %%F in ("%BRIDGE%\pending_delete.txt") do (
        if exist "%PROJECT_DIR%\%%F" (
            del /f /q "%PROJECT_DIR%\%%F" && set /a REMOVED+=1
        )
    )
    echo   removed !REMOVED! files
    move /y "%BRIDGE%\pending_delete.txt" "%BRIDGE%\pending_delete.done.txt" >nul
)

:build
del "%RETRY%" >nul 2>&1
>"%STATUS%" echo BUILDING %date% %time%
echo [1/2] Refreshing project files...
"%UE_ROOT%\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="%PROJECT%" -game -rocket -progress > "%LOG%" 2>&1
echo [2/2] Building DannyPhantomEditor...
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" DannyPhantomEditor Win64 Development -Project="%PROJECT%" -WaitMutex >> "%LOG%" 2>&1
if errorlevel 1 goto failed
goto succeeded

:failed
>"%STATUS%" echo FAILED %date% %time%
echo.
echo [BUILD FAILED] Claude is reading the log and fixing it.
echo This window rebuilds automatically when the fix is ready. Close it to stop.
set /a WAITED=0
:waitretry
timeout /t 10 /nobreak >nul
if exist "%RETRY%" goto retry
set /a WAITED+=10
if !WAITED! LSS 7200 goto waitretry
exit /b 1
:retry
echo.
echo Fix received, building again...
goto build

:succeeded
>"%STATUS%" echo OK %date% %time%
echo Build succeeded. Opening the editor...
start "" "%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJECT%"
timeout /t 5 >nul
endlocal
