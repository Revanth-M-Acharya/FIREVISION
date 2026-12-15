@echo off
setlocal enabledelayedexpansion

REM FireVision QNX x86_64 VM Staging & Deployment Helper for Windows
REM Usage:
REM   qnx\momentics\deploy\deploy-vm-x86_64.bat [user@vm_ip]
REM Example:
REM   qnx\momentics\deploy\deploy-vm-x86_64.bat root@192.168.100.10

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..\..\..") do set "REPO_ROOT=%%~fI"

set "PRESET=qnx-sdp8-x86_64"
set "STAGE_DIR=%REPO_ROOT%\build\deploy-stage\%PRESET%"
set "REMOTE_DIR=/tmp/firevision"

cmake -DPRESET=%PRESET% -P "%SCRIPT_DIR%stage-vm-bundle.cmake"
if errorlevel 1 exit /b 1

set "TARGET=%~1"
if "%TARGET%"=="" set "TARGET=%QNX_SSH_TARGET%"

if "%TARGET%"=="" (
    echo.
    echo Bundle staged cleanly in: %STAGE_DIR%
    echo Pass ^<user@vm_ip^> or set QNX_SSH_TARGET to upload via scp to %REMOTE_DIR% on the QNX VM.
    exit /b 0
)

echo Uploading bundle to %TARGET%:%REMOTE_DIR% ...
ssh -o StrictHostKeyChecking=accept-new "%TARGET%" "mkdir -p %REMOTE_DIR%/fixtures"
if errorlevel 1 exit /b 1

scp -o StrictHostKeyChecking=accept-new "%STAGE_DIR%\LoggerService" "%STAGE_DIR%\ConfigurationService" "%STAGE_DIR%\IPCService" "%STAGE_DIR%\BuildingStateService" "%STAGE_DIR%\HealthMonitorService" "%STAGE_DIR%\development.conf" "%TARGET%:%REMOTE_DIR%/"
if errorlevel 1 exit /b 1

scp -o StrictHostKeyChecking=accept-new "%STAGE_DIR%\fixtures\synthetic_building_v1.json" "%TARGET%:%REMOTE_DIR%/fixtures/"
if errorlevel 1 exit /b 1

ssh -o StrictHostKeyChecking=accept-new "%TARGET%" "chmod +x %REMOTE_DIR%/LoggerService %REMOTE_DIR%/ConfigurationService %REMOTE_DIR%/IPCService %REMOTE_DIR%/BuildingStateService %REMOTE_DIR%/HealthMonitorService && ls -la %REMOTE_DIR%"
if errorlevel 1 exit /b 1

echo DEPLOY_OK: All 5 QNX services deployed to %TARGET%:%REMOTE_DIR%
