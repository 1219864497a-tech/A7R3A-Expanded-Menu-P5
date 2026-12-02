@echo off
setlocal
title A7R3A Expanded Menu - Clean Unload
cd /d "%~dp0"

set "PY="
if exist ".tools-py\python.exe" set "PY=%CD%\.tools-py\python.exe"
if not defined PY for %%I in (python.exe) do if not defined PY set "PY=%%~$PATH:I"
if not defined PY goto nopy

set "PYTHONPATH=%CD%\tools;%CD%\tools\vendor"
set "PYTHONIOENCODING=utf-8"

echo ============================================================
echo   Clean Unload - remove all hooks from camera RAM
echo ============================================================
echo.
echo   Run this BEFORE powering the camera off.
echo   The shutter-sfx module holds a DSP audio channel; leaving it
echo   open across a soft power-off can hang the next boot.
echo.
pause

"%PY%" tools\r3a_inject.py --quit
set "RC=%ERRORLEVEL%"
echo.
if "%RC%"=="0" echo   [OK] Hooks removed. Unplug USB, then power off.
if not "%RC%"=="0" echo   [FAILED] exit code %RC%
echo.
pause
endlocal
goto :eof

:nopy
echo.
echo   [ERROR] Python not found.
pause
endlocal
