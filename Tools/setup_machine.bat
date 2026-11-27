@echo off
rem ============================================================================
rem CleanSoftTissue machine setup.
rem Registers the engine alias used by Game\CleanSoftTissue.uproject and sets
rem UE_ENGINE_DIR for the current user. Run once per machine, no admin needed.
rem
rem Usage:
rem   Tools\setup_machine.bat
rem   Tools\setup_machine.bat "<engine-root>"
rem
rem Layout: repository root holds Tools, the UE project lives in Game\.
rem The script also works before the layout migration, when Tools sits inside
rem Game\CleanSoftTissue\.
rem ============================================================================
setlocal EnableExtensions
title CleanSoftTissue setup_machine

set "ALIAS=CSTEngine58"
set "REPO_ROOT=%~dp0.."
for %%I in ("%REPO_ROOT%") do set "REPO_ROOT=%%~fI"
for /f "delims=" %%I in ('git -C "%REPO_ROOT%" rev-parse --show-toplevel 2^>nul') do set "REPO_ROOT=%%I"

set "PROJECT_DIR=%REPO_ROOT%\Game"
if not exist "%PROJECT_DIR%\CleanSoftTissue.uproject" set "PROJECT_DIR=%REPO_ROOT%\Game\CleanSoftTissue"
if not exist "%PROJECT_DIR%\CleanSoftTissue.uproject" set "PROJECT_DIR=%REPO_ROOT%"
set "UPROJECT=%PROJECT_DIR%\CleanSoftTissue.uproject"

set "ENGINE_ROOT=%~1"
if "%ENGINE_ROOT%"=="" if defined UE_ENGINE_DIR set "ENGINE_ROOT=%UE_ENGINE_DIR%"
if "%ENGINE_ROOT%"=="" (
    echo [FAIL] UE_ENGINE_DIR is empty and no engine path argument was given.
    echo        Usage: Tools\setup_machine.bat "<engine-root>"
    exit /b 1
)

set "ENGINE_ROOT=%ENGINE_ROOT:"=%"
if "%ENGINE_ROOT:~-1%"=="\" set "ENGINE_ROOT=%ENGINE_ROOT:~0,-1%"

echo [1/5] Checking engine root ...
if not exist "%ENGINE_ROOT%\Engine\Build\BatchFiles\Build.bat" (
    echo [FAIL] Not an Unreal Engine root: "%ENGINE_ROOT%"
    echo        Missing Engine\Build\BatchFiles\Build.bat
    exit /b 1
)
if not exist "%ENGINE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Win64-DebugGame.exe" (
    echo [WARN] Engine has no UnrealEditor-Win64-DebugGame.exe yet.
    echo        Build the engine editor target once before running the project.
)
echo        OK "%ENGINE_ROOT%"

echo [2/5] Registering engine alias %ALIAS% ...
rem The engine keeps only one registration per engine root and deletes the rest
rem (DesktopPlatformWindows::EnumerateEngineInstallations), and the survivor is
rem not predictable. Keeping only the alias for this root is what makes
rem UnrealVersionSelector write CSTEngine58 into .uproject instead of a GUID.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0register_engine_alias.ps1" -EngineRoot "%ENGINE_ROOT%" -Alias "%ALIAS%"
if errorlevel 1 (
    echo [FAIL] Could not write HKCU\Software\Epic Games\Unreal Engine\Builds
    exit /b 1
)

echo [3/5] Setting user environment variable UE_ENGINE_DIR ...
setx UE_ENGINE_DIR "%ENGINE_ROOT%" >nul
if errorlevel 1 (
    echo [WARN] setx failed. Set UE_ENGINE_DIR manually to "%ENGINE_ROOT%".
) else (
    echo        OK current session may need a new terminal to see it.
)

echo [4/5] Checking git lfs and project alias ...
where git >nul 2>&1
if errorlevel 1 (
    echo [FAIL] git not found in PATH.
    exit /b 1
)
git -C "%REPO_ROOT%" lfs version >nul 2>&1
if errorlevel 1 (
    echo [FAIL] git-lfs not installed. LFS assets will not check out.
    exit /b 1
)
echo        OK git lfs present

if not exist "%UPROJECT%" (
    echo [FAIL] Missing "%UPROJECT%"
    exit /b 1
)
findstr /i /c:"%ALIAS%" "%UPROJECT%" >nul
if errorlevel 1 (
    echo [WARN] %UPROJECT% does not reference %ALIAS% yet.
    echo        Apply the change described in Docs\Repo\EngineAssociationDiff.md
) else (
    echo        OK project references %ALIAS%
)

echo [5/5] Checking Visual Studio toolchain ...
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_INSTALL="
if exist "%VSWHERE%" for /f "usebackq delims=" %%P in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_INSTALL=%%P"
if defined VS_INSTALL (
    echo        OK Visual Studio at "%VS_INSTALL%"
) else (
    echo [WARN] Visual Studio with C++ toolchain not detected by vswhere.
    echo        UBT will fail if no MSVC toolchain is installed.
)

echo.
echo Done. Next steps:
echo   1. Tools\build.bat
echo   2. Tools\run_editor.bat
echo   3. Tools\check_machine.ps1
endlocal
exit /b 0
