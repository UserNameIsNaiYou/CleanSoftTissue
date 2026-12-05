@echo off
setlocal
set "SCRIPT_DIR=%~dp0"
set "SERVER_DIR=%SCRIPT_DIR%.."
set "REPO_ROOT=%SERVER_DIR%\.."
if exist "%REPO_ROOT%\Game\Intermediate\GoSDK\go\bin\go.exe" set "PATH=%REPO_ROOT%\Game\Intermediate\GoSDK\go\bin;%PATH%"

for /f "tokens=5" %%P in ('netstat -ano ^| findstr "127.0.0.1:18080" ^| findstr "LISTENING"') do (
    if not "%%P"=="0" (
        echo [INFO] Stopping existing process on 127.0.0.1:18080 ^(PID=%%P^)...
        taskkill /F /PID %%P >nul 2>&1
    )
)

pushd "%SERVER_DIR%"
echo [INFO] Starting CleanSoftTissue M4 Go server (HTTP + WebSocket) on 127.0.0.1:18080...
go run ./cmd/server -addr 127.0.0.1:18080 -csv "%REPO_ROOT%\Game\Config\Csv" -db "%SERVER_DIR%\data\cleansofttissue.db"
set "EXIT_CODE=%ERRORLEVEL%"
popd
if not "%EXIT_CODE%"=="0" (
    echo [FAIL] Server exited with code %EXIT_CODE%.
    pause
)
endlocal
exit /b %EXIT_CODE%
