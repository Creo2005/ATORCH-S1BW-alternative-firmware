@echo off
chcp 65001 >nul
title ATORCH S1BW flasher
set "SELF=%~f0"
net session >nul 2>&1
if errorlevel 1 (
  powershell -NoProfile -Command "Start-Process -FilePath $env:SELF -Verb RunAs"
  exit /b
)
cd /d "%~dp0"
set PYTHONUTF8=1
set PYTHONDONTWRITEBYTECODE=1
set "PY="
where python >nul 2>&1 && set "PY=python"
if not defined PY where py >nul 2>&1 && set "PY=py -3"
if not defined PY (
  echo Python 3 not found. Install it from python.org
  pause
  exit /b
)
%PY% -c "import serial" 2>nul || %PY% -m pip install -r requirements.txt
echo The window of the program opens now. Do not close this black window.
%PY% flasher.py
if errorlevel 1 pause
