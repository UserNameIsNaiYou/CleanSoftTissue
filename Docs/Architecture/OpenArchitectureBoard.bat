@echo off
chcp 65001 >nul
title CleanSoftTissue Architecture Board
where py >nul 2>&1
if %errorlevel%==0 (
    py -3 "%~dp0architecture_board.py" --serve
) else (
    python "%~dp0architecture_board.py" --serve
)
if errorlevel 1 (
    echo.
    echo Failed to start CleanSoftTissue Architecture Board server. Press any key to exit.
    pause >nul
)
