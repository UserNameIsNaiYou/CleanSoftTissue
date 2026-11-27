@echo off
rem ============================================================================
rem CleanSoftTissue editor build.
rem Fixed target: CleanSoftTissueEditor Win64 DebugGame, as required by AGENTS.md.
rem Engine path comes from UE_ENGINE_DIR, never from a hardcoded drive letter.
rem
rem Usage:
rem   Tools\build.bat
rem   Tools\build.bat -Clean
rem
rem Extra arguments are forwarded to UnrealBuildTool.
rem ============================================================================
setlocal EnableExtensions EnableDelayedExpansion
title CleanSoftTissue build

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
rem GUID. UnrealBuildTool cannot parse that, and the GUID is meaningless on other
rem machines, so repair it before the build starts.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0ensure_project_file.ps1"
if errorlevel 1 (
    echo [FAIL] CleanSoftTissue.uproject could not be repaired, see the message above.
    exit /b 1
)

if not defined UE_ENGINE_DIR (
    echo [FAIL] UE_ENGINE_DIR is not set. Run Tools\setup_machine.bat first.
    exit /b 1
)
set "UBT_BAT=%UE_ENGINE_DIR%\Engine\Build\BatchFiles\Build.bat"
if not exist "%UBT_BAT%" (
    echo [FAIL] Missing "%UBT_BAT%". UE_ENGINE_DIR points to "%UE_ENGINE_DIR%".
    exit /b 1
)

rem Resolve the MSVC toolchain so this script does not depend on machine setup.
rem VCTargetsPath must end with a backslash, otherwise MSBuild raises MSB4019.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_INSTALL="
if exist "%VSWHERE%" for /f "usebackq delims=" %%P in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_INSTALL=%%P"

if defined VS_INSTALL (
    if exist "%VS_INSTALL%\MSBuild\Microsoft\VC\v170\" set "VCTargetsPath=%VS_INSTALL%\MSBuild\Microsoft\VC\v170\"
    if exist "%VS_INSTALL%\MSBuild\Microsoft\VC\v180\" set "VCTargetsPath=%VS_INSTALL%\MSBuild\Microsoft\VC\v180\"
    if exist "%VS_INSTALL%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "PATH=%VS_INSTALL%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
)

echo Project : %UPROJECT%
echo Engine  : %UE_ENGINE_DIR%
if defined VCTargetsPath echo MSBuild : !VCTargetsPath!
echo Target  : CleanSoftTissueEditor Win64 DebugGame
echo.

call "%UBT_BAT%" CleanSoftTissueEditor Win64 DebugGame -Project="%UPROJECT%" -WaitMutex -NoHotReloadFromIDE -NoUBA -MaxParallelActions=8 %*
set "BUILD_EXIT=%errorlevel%"

echo.
if "%BUILD_EXIT%"=="0" (
    echo [OK] Build finished.
) else (
    echo [FAIL] Build failed with exit code %BUILD_EXIT%.
    echo        Full log: %PROJECT_DIR%\Saved\Logs\UnrealBuildTool.log
)
endlocal & exit /b %BUILD_EXIT%
