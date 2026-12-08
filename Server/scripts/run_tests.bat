@echo off
rem ============================================================================
rem Go battle core unit tests.
rem
rem Order: bundled Go SDK first, then go.exe on PATH. GOCACHE points at a
rem writable temp directory so the suite also runs in restricted shells.
rem
rem Usage:
rem   Server\scripts\run_tests.bat
rem   Server\scripts\run_tests.bat -v
rem   Server\scripts\run_tests.bat -run TestGolden -count=1
rem ============================================================================
setlocal EnableExtensions

set "SCRIPT_DIR=%~dp0"
set "SERVER_DIR=%SCRIPT_DIR%.."
set "REPO_ROOT=%SERVER_DIR%\.."

set "GO_EXE="
if exist "%REPO_ROOT%\Game\Intermediate\GoSDK\go\bin\go.exe" set "GO_EXE=%REPO_ROOT%\Game\Intermediate\GoSDK\go\bin\go.exe"
if not defined GO_EXE for %%I in (go.exe) do set "GO_EXE=%%~$PATH:I"
if not defined GO_EXE (
    echo [FAIL] Go toolchain not found.
    echo [HINT] Expected "%REPO_ROOT%\Game\Intermediate\GoSDK\go\bin\go.exe" or go.exe on PATH.
    echo [HINT] See Docs\Setup\NewMachineChecklist.md.
    exit /b 1
)

set "GOCACHE=%TEMP%\cst_go_build_cache"
set "GOFLAGS=-mod=readonly"
if not exist "%GOCACHE%" mkdir "%GOCACHE%" >nul 2>&1

echo [INFO] Repo   : %REPO_ROOT%
echo [INFO] Server : %SERVER_DIR%
echo [INFO] Go     : %GO_EXE%
echo [INFO] GOCACHE: %GOCACHE%
"%GO_EXE%" version
echo.

pushd "%SERVER_DIR%"
"%GO_EXE%" test ./... %*
set "EXIT_CODE=%ERRORLEVEL%"
popd

echo.
if not "%EXIT_CODE%"=="0" (
    echo [FAIL] go test exited with code %EXIT_CODE%.
) else (
    echo [PASS] go test completed.
)
endlocal & exit /b %EXIT_CODE%
