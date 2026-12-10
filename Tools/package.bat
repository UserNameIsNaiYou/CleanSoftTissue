@echo off
rem ============================================================================
rem CleanSoftTissue Win64 Development packaging.
rem Produces a standalone build under Game\Packaged\ so runtime behaviour can be
rem verified without the editor, as required by M5.
rem Engine path comes from UE_ENGINE_DIR, never from a hardcoded drive letter.
rem
rem Usage:
rem   Tools\package.bat
rem   Tools\package.bat -clientconfig=Development
rem
rem Default config is DebugGame because the bundled UnLua plugin only ships
rem Lua.dll under lib-c\Win64\Debug; the Release folder lacks it, so a
rem Development package fails at rule generation.
rem Extra arguments are forwarded to RunUAT.
rem ============================================================================
setlocal EnableExtensions EnableDelayedExpansion
title CleanSoftTissue package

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

if not defined UE_ENGINE_DIR (
    echo [FAIL] UE_ENGINE_DIR is not set. Run Tools\setup_machine.bat first.
    exit /b 1
)
set "RUNUAT=%UE_ENGINE_DIR%\Engine\Build\BatchFiles\RunUAT.bat"
if not exist "%RUNUAT%" (
    echo [FAIL] Missing "%RUNUAT%". UE_ENGINE_DIR points to "%UE_ENGINE_DIR%".
    exit /b 1
)

set "OUTPUT_DIR=%PROJECT_DIR%\Packaged"
set "ARCHIVE_DIR=%OUTPUT_DIR%\Win64"

rem Default is DebugGame: the bundled UnLua plugin only ships Lua.dll under
rem lib-c\Win64\Debug. The Release folder has Lua.lib but no Lua.dll, so a
rem Development package fails during rule generation. Pass
rem -clientconfig=Development to opt back in once the plugin ships that DLL.
set "CLIENT_CONFIG=DebugGame"
set "CONFIG_ARG=-clientconfig=DebugGame"
echo %* | findstr /i /c:"-clientconfig=" >nul
if not errorlevel 1 set "CLIENT_CONFIG="
if not defined CLIENT_CONFIG set "CONFIG_ARG="
if defined CLIENT_CONFIG set "CLIENT_CONFIG=DebugGame"

echo Project : %UPROJECT%
echo Engine  : %UE_ENGINE_DIR%
echo Config  : %CLIENT_CONFIG%
echo Output  : %ARCHIVE_DIR%
echo.

call "%RUNUAT%" BuildCookRun ^
 -project="%UPROJECT%" ^
 -noP4 -platform=Win64 %CONFIG_ARG% ^
 -cook -build -stage -pak -archive ^
 -archivedirectory="%ARCHIVE_DIR%" ^
 -unattended -utf8output %*
set "PACKAGE_EXIT=%errorlevel%"

echo.
if "%PACKAGE_EXIT%"=="0" (
    echo [OK] Package finished: %ARCHIVE_DIR%
) else (
    echo [FAIL] Package failed with exit code %PACKAGE_EXIT%.
    echo        Full log: %PROJECT_DIR%\Saved\Logs\
)
endlocal & exit /b %PACKAGE_EXIT%
