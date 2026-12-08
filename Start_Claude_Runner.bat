@echo off
title Danny Phantom - Claude runner
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Claude_Runner.ps1"
echo.
echo The runner stopped. Press any key to close this window.
pause >nul
