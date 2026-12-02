@echo off
setlocal enabledelayedexpansion
title A7R3A Expanded Menu - Clean Unload
cd /d "%~dp0"

set "PY="
if exist ".tools-py\python.exe" set "PY=%CD%\.tools-py\python.exe"

rem optional local override: python-path.txt (one line, full path to python.exe)
if not defined PY if exist "python-path.txt" set /p PY=<python-path.txt

rem py.exe launcher (ships with python.org installer, defaults to 3.x)
if not defined PY for %%I in (py.exe) do if not defined PY set "PY=%%~$PATH:I"

rem python.exe in PATH, but SKIP the Microsoft Store stub (WindowsApps)
if not defined PY (
    for %%I in (python.exe) do set "CAND=%%~$PATH:I"
    if defined CAND echo !CAND! | findstr /I "WindowsApps" >nul || set "PY=!CAND!"
)

rem common install locations
if not defined PY for /d %%D in ("%LOCALAPPDATA%\Programs\Python\Python3*") do if not defined PY if exist "%%D\python.exe" set "PY=%%D\python.exe"
if not defined PY for /d %%D in ("C:\Python3*") do if not defined PY if exist "%%D\python.exe" set "PY=%%D\python.exe"
if not defined PY goto nopy

rem tools + vendored pmca; also pick up a local .toolchain (pip --target) if present
set "PYTHONPATH=%CD%\tools;%CD%\tools\vendor"
if exist ".toolchain" set "PYTHONPATH=%CD%\.toolchain;%PYTHONPATH%"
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
