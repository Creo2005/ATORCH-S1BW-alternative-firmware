@echo off
chcp 65001 >nul
title ATORCH reader
set "SELF=%~f0"
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath $env:SELF -Verb RunAs"
  exit /b
)
cd /d "%~dp0"
set PYTHONUTF8=1
set PYTHONDONTWRITEBYTECODE=1
where python >nul 2>&1 && (python read_atorch.py & goto end)
where py >nul 2>&1 && (py -3 read_atorch.py & goto end)
echo Python not found. Install it from python.org
pause
:end
