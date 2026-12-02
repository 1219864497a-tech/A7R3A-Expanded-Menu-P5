@echo off
setlocal enabledelayedexpansion
title A7R3A Expanded Menu - Inject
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

set "SO=modules\A7R3A_addon_v12.so"
if not "%~1"=="" set "SO=%~1"
if not exist "%SO%" goto noso

echo ============================================================
echo   A7R3A Expanded Menu - Inject
echo ------------------------------------------------------------
echo   module : %SO%
echo   python : %PY%
echo ============================================================
echo.
echo   BEFORE START:
echo     1. Camera ON, MENU - Setup - USB Connection - Mass Storage
echo     2. USB cable connected to this PC
echo     3. First time only: Zadig 2.8 bound libusb-win32 to PID_0336
echo.
echo   *** DEVELOPMENT BUILD - NOT STABLE ***
echo   All modules here are unverified development builds.
echo   Untested bugs may crash the camera and lose the module.
echo   Do not rely on it for important shoots.
echo.
echo   This only writes camera RAM (/tmp_bt tmpfs).
echo   Power cycle restores everything. Flash is NOT touched.
echo.
pause

"%PY%" tools\r3a_inject.py --so "%SO%"
set "RC=%ERRORLEVEL%"
echo.
if "%RC%"=="0" goto ok

echo ============================================================
echo   [FAILED] exit code %RC%
echo.
echo   Common causes:
echo     - Camera not in Mass Storage mode
echo     - USB driver not bound (Zadig 2.8, libusb-win32 on PID_0336)
echo     - sysroot\ missing (extract glibc from your own n7 dump)
echo ============================================================
goto end

:ok
echo ============================================================
echo   [OK] Press MENU, see the 7th category
echo ============================================================
goto end

:nopy
echo.
echo   [ERROR] Python not found. Install Python 3.10+ first.
goto end

:noso
echo.
echo   [ERROR] Module not found: %SO%
dir /b modules\*.so
goto end

:end
echo.
pause
endlocal
