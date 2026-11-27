@echo off
rem ============================================================================
rem Installs a local pre-commit hook that runs the repository guard.
rem Hooks are local only, they are not committed and not shared across machines.
rem
rem Usage:
rem   Tools\install_hooks.bat
rem ============================================================================
setlocal EnableExtensions
title CleanSoftTissue install_hooks

set "PROJECT_ROOT=%~dp0.."
for %%I in ("%PROJECT_ROOT%") do set "PROJECT_ROOT=%%~fI"
set "HOOKS_DIR=%PROJECT_ROOT%\.git\hooks"

if not exist "%HOOKS_DIR%" (
    echo [FAIL] "%HOOKS_DIR%" not found, is this a git repository?
    exit /b 1
)

echo Installing pre-commit hook ...
> "%HOOKS_DIR%\pre-commit" (
    echo #!/bin/sh
    echo # CleanSoftTissue repository guard, installed by Tools\install_hooks.bat
    echo REPO_ROOT=$^(git rev-parse --show-toplevel^)
    echo powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$REPO_ROOT/Tools/check_machine.ps1" -Quick
)
if errorlevel 1 (
    echo [FAIL] Could not write "%HOOKS_DIR%\pre-commit"
    exit /b 1
)

echo [OK] Hook installed: %HOOKS_DIR%\pre-commit
echo      Bypass for one commit with: git commit --no-verify
endlocal
exit /b 0
