@echo off
REM ===================================================================
REM  Audio Switcher - per-user setup (no administrator prompt)
REM  Keep this file beside the matching Setup.ps1 and AudioSwitcher.exe.
REM ===================================================================
setlocal
cd /d "%~dp0"
title Audio Switcher - Setup

if exist "Setup.ps1" goto :run_setup

echo.
echo   The matching Setup.ps1 is missing. Get the complete Audio Switcher package.
echo   No administrator or downloaded-script fallback was attempted.
echo.
pause
exit /b 1

:run_setup
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Setup.ps1" %*
exit /b %errorlevel%
