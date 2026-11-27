@echo off
rem ============================================================================
rem Headless automation tests.
rem Two conditions are mandatory on this project, otherwise the commandlet exits
rem immediately with an empty log:
rem   1. use the DebugGame commandlet launcher, not UnrealEditor-Cmd.exe
rem   2. set UE_SKIP_UBT_SDK_SETUP=1 so the editor does not run SDK validation
rem
rem Usage:
rem   Tools\run_tests.bat
rem   Tools\run_tests.bat CleanSoftTissue.Battle
rem ============================================================================
setlocal EnableExtensions
title CleanSoftTissue tests

set "REPO_ROOT=%~dp0.."
for %%I in ("%REPO_ROOT%") do set "REPO_ROOT=%%~fI"
for /f "delims=" %%I in ('git -C "%REPO_ROOT%" rev-parse --show-toplevel 2^>nul') do set "REPO_ROOT=%%I"

set "PROJECT_DIR=%REPO_ROOT%\Game"
if not exist "%PROJECT_DIR%\CleanSoftTissue.uproject" set "PROJECT_DIR=%REPO_ROOT%\Game\CleanSoftTissue"
if not exist "%PROJECT_DIR%\CleanSoftTissue.uproject" set "PROJECT_DIR=%REPO_ROOT%"
set "UPROJECT=%PROJECT_DIR%\CleanSoftTissue.uproject"
set "LOG_FILE=%PROJECT_DIR%\Saved\Logs\CleanSoftTissue.log"

if not exist "%UPROJECT%" (
    echo [FAIL] Missing "%UPROJECT%"
    exit /b 1
)
if not defined UE_ENGINE_DIR (
    echo [FAIL] UE_ENGINE_DIR is not set. Run Tools\setup_machine.bat first.
    exit /b 1
)
set "CMD_EXE=%UE_ENGINE_DIR%\Engine\Binaries\Win64\UnrealEditor-Win64-DebugGame-Cmd.exe"
if not exist "%CMD_EXE%" (
    echo [FAIL] Missing "%CMD_EXE%". Build the engine editor target first.
    exit /b 1
)

set "TEST_FILTER=%~1"
if "%TEST_FILTER%"=="" set "TEST_FILTER=CleanSoftTissue"

set "UE_SKIP_UBT_SDK_SETUP=1"
echo Commandlet : %CMD_EXE%
echo Project    : %UPROJECT%
echo Filter     : %TEST_FILTER%
echo.

"%CMD_EXE%" "%UPROJECT%" -ExecCmds="Automation RunTests %TEST_FILTER%; Quit" -unattended -nopause -nosplash -nullrhi -nosound -log
set "TEST_EXIT=%errorlevel%"

echo.
echo Log: %LOG_FILE%
findstr /c:"Test Completed." /c:"Result=" "%LOG_FILE%" 2>nul
if not "%TEST_EXIT%"=="0" echo [FAIL] Commandlet exit code %TEST_EXIT%.
endlocal & exit /b %TEST_EXIT%
