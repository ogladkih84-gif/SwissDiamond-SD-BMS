@echo off
cd /d "%~dp0"
py -3 build.py %*
if errorlevel 1 (
  echo BUILD FAILED. Do not program an older HEX.
  pause
  exit /b 1
)
pause
