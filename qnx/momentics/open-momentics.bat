@echo off
setlocal enabledelayedexpansion

REM Launch QNX Momentics IDE (qde.exe) on Windows with QNX SDP 8.0 environment validated.
REM Usage:
REM   call C:\qnx800\qnxsdp-env.bat
REM   qnx\momentics\open-momentics.bat [workspace_dir]

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..\..") do set "REPO_ROOT=%%~fI"

if "%~1"=="" (
    set "WORKSPACE_DIR=%USERPROFILE%\firevision-momentics-workspace"
) else (
    set "WORKSPACE_DIR=%~1"
)

if "%QNX_HOST%"=="" (
    echo ERROR: QNX_HOST is not set. Run ^<QNX_SDP_8_0^>\qnxsdp-env.bat first.
    exit /b 1
)
if "%QNX_TARGET%"=="" (
    echo ERROR: QNX_TARGET is not set. Run ^<QNX_SDP_8_0^>\qnxsdp-env.bat first.
    exit /b 1
)

set "QDE_BIN="
for %%P in (qde.exe) do set "QDE_BIN=%%~$PATH:P"
if "%QDE_BIN%"=="" if exist "%QNX_HOST%\usr\bin\qde.exe" set "QDE_BIN=%QNX_HOST%\usr\bin\qde.exe"
if "%QDE_BIN%"=="" (
    echo ERROR: QNX Momentics IDE ^(qde.exe^) not found on PATH or in %QNX_HOST%\usr\bin.
    exit /b 1
)

if not exist "%WORKSPACE_DIR%" mkdir "%WORKSPACE_DIR%"

echo Launching QNX Momentics IDE:
echo   Repository : %REPO_ROOT%
echo   Workspace  : %WORKSPACE_DIR%
echo   QNX_HOST   : %QNX_HOST%
echo   QNX_TARGET : %QNX_TARGET%

"%QDE_BIN%" -data "%WORKSPACE_DIR%" -import "%REPO_ROOT%"
