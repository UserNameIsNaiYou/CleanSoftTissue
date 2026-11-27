@echo off
rem ============================================================================
rem Launch the CleanSoftTissue editor with the engine resolved from UE_ENGINE_DIR.
rem
rem This source engine only has the DebugGame editor built, so the default
rem executable is UnrealEditor-Win64-DebugGame.exe. Override with UE_EDITOR_EXE
rem if a full editor was built on this machine.
rem
rem Usage:
rem   Tools\run_editor.bat
rem   Tools\run_editor.bat -log
rem ============================================================================
setlocal EnableExtensions
title CleanSoftTissue editor

set "REPO_ROOT=%~dp0.."
for %%I in ("%REPO_ROOT%") do set "REPO_ROOT=%%~fI"
for /f "delims=" %%I in ('git -C "%REPO_ROOT%" rev-parse --show-toplevel 2^>nul') do set "REPO_ROOT=%%I"

set "PROJECT_DIR=%REPO_ROOT%\Game"
if not exist "%PROJECT_DIR%\CleanSoftTissue.uproject" set "PROJECT_DIR=%REPO_ROOT%\Game\CleanSoftTissue"
if not exist "%PROJECT_DIR%\CleanSoftTissue.uproject" set "PROJECT_DIR=%REPO_ROOT%"
set "UPROJECT=%PROJECT_DIR%\CleanSoftTissue.uproject"

if not exist "%UPROJECT%" (
    echo [FAIL] Missing "%UPROJECT%"
    exit /b 1
)

rem UnrealVersionSelector can leave the project file as UTF-16 with a machine
rem GUID, which breaks every other machine. Repair it before the engine sees it.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ensure_project_file.ps1"
if errorlevel 1 (
    echo [FAIL] CleanSoftTissue.uproject could not be repaired, see the message above.
    exit /b 1
)

if not defined UE_ENGINE_DIR (
    echo [FAIL] UE_ENGINE_DIR is not set. Run Tools\setup_machine.bat first.
    exit /b 1
)

set "EDITOR_EXE=%UE_EDITOR_EXE%"
if not defined EDITOR_EXE set "EDITOR_EXE=%UE_ENGINE_DIR%\Engine\Binaries\Win64\UnrealEditor-Win64-DebugGame.exe"
if not exist "%EDITOR_EXE%" set "EDITOR_EXE=%UE_ENGINE_DIR%\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR_EXE%" (
    echo [FAIL] No editor executable under "%UE_ENGINE_DIR%\Engine\Binaries\Win64".
    echo        Build the engine editor target, or set UE_EDITOR_EXE.
    exit /b 1
)

echo Editor  : %EDITOR_EXE%
echo Project : %UPROJECT%
echo.

"%EDITOR_EXE%" "%UPROJECT%" %*
set "EDITOR_EXIT=%errorlevel%"
if not "%EDITOR_EXIT%"=="0" echo [WARN] Editor exited with code %EDITOR_EXIT%.
endlocal & exit /b %EDITOR_EXIT%
