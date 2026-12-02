@echo off
rem ============================================================
rem  A7R3A Expanded Menu - Drag & Drop Injector
rem
rem  USAGE:
rem     Drag any .so file from modules\ onto this .bat
rem     (or run it without arguments to see the module list)
rem ============================================================
setlocal enabledelayedexpansion
title A7R3A Inject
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

set "SO=%~1"

rem ---------- no argument: show help ----------
if "%SO%"=="" goto help

rem ---------- validate ----------
if not exist "%SO%" goto badpath

set "EXT=%~x1"
if /I not "%EXT%"==".so" goto badext

rem ---------- python ----------
if not defined PY goto nopy

rem tools + vendored pmca; also pick up a local .toolchain (pip --target) if present
set "PYTHONPATH=%CD%\tools;%CD%\tools\vendor"
if exist ".toolchain" set "PYTHONPATH=%CD%\.toolchain;%PYTHONPATH%"
set "PYTHONIOENCODING=utf-8"

rem ---------- show what we are about to inject ----------
for %%A in ("%SO%") do set "SOSIZE=%%~zA"
for %%A in ("%SO%") do set "SONAME=%%~nxA"

echo ============================================================
echo   A7R3A Expanded Menu - Inject
echo ------------------------------------------------------------
echo   module : %SONAME%
echo   size   : %SOSIZE% bytes
echo   path   : %SO%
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
echo   Module notes:
echo     v12 .................................. no crash on power off
echo     b7  .................................. no crash, no shutter sfx
echo     v9   ................................. CRASHES unless you run unload.bat first
echo.
pause

echo.
echo [*] Injecting ...
"%PY%" tools\r3a_inject.py --so "%SO%"
set "RC=%ERRORLEVEL%"
echo.

if "%RC%"=="0" goto okf
echo ============================================================
echo   [FAILED] exit code %RC%
echo.
echo   Common causes:
echo     - Camera not in Mass Storage mode
echo     - USB driver not bound (Zadig 2.8, libusb-win32 on PID_0336)
echo     - sysroot\ missing (extract glibc from your own n7 dump)
echo     - Another program is using the camera
echo ============================================================
goto end

:okf
echo ============================================================
echo   [OK] Press MENU on the camera, see the 7th category
echo ============================================================
echo.
echo   Before powering the camera off, run unload.bat if you
echo   injected v9. v12 and b7 can be powered off directly.
goto end

rem ---------- help ----------
:help
echo ============================================================
echo   A7R3A Expanded Menu - Drag and Drop Injector
echo ============================================================
echo.
echo   HOW TO USE:
echo     Drag a .so file from the modules folder onto this .bat
echo.
echo   AVAILABLE MODULES:
echo.
if exist "modules\*.so" (
    for %%F in ("modules\*.so") do (
        for %%A in ("%%~fF") do (
            echo     %%~nxF   ^(%%~zA bytes^)
        )
    )
) else (
    echo     (modules folder not found)
)
echo.
echo   RECOMMENDED: A7R3A_addon_v12.so
echo.
echo   REMEMBER: run unload.bat before powering off if you
echo   injected v9_all_sfx_fixed.so.
echo ============================================================
echo.
echo   TIP: you can also drag a file onto this window, or
echo        run:  inject-drop.bat modules\A7R3A_addon_v12.so
echo.
goto end

:badpath
echo.
echo   [ERROR] File not found:
echo          %SO%
echo.
goto end

:badext
echo.
echo   [ERROR] Not a .so file: %SO%
echo          Please drag one of the modules\*.so files.
echo.
goto end

:nopy
echo.
echo   [ERROR] Python not found in PATH.
echo          Install Python 3.10+ and make sure "python" works
echo          in a new terminal, or put python.exe in .tools-py\
echo.
goto end

:end
echo.
pause
endlocal
