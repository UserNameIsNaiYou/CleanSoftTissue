@echo off
chcp 65001 >nul
title CleanSoftTissue Rules Board
where py >nul 2>&1
if %errorlevel%==0 (
    py -3 "%~dp0rules_board.py" --serve
) else (
    python "%~dp0rules_board.py" --serve
)
if errorlevel 1 (
    echo.
    echo Failed to start CleanSoftTissue Rules Board server. Press any key to exit.
    pause >nul
)
