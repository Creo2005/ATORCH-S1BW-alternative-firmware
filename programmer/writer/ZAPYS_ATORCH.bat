@echo off
chcp 65001 >nul
title ATORCH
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
  echo Python not found. Install it from python.org
  pause
  exit /b
)
echo ATORCH: okno programy vidkryvaietsia. Tse chorne vikno ne zakryvai.
%PY% atorch_zapys.py
if errorlevel 1 pause
