@echo off
chcp 65001 >nul
setlocal
set PYTHONUTF8=1
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  echo Не найден Python Launcher. Установите Python 3 для Windows с компонентом py launcher.
  pause
  exit /b 1
)
py -3 -c "import pyvisa" >nul 2>nul
if errorlevel 1 (
  echo Устанавливаю библиотеку PyVISA через pip в выбранный Python 3.
  py -3 -m pip install "pyvisa>=1.14,<2"
  if errorlevel 1 (
    echo Установка не завершилась. Пришлите сообщение об ошибке.
    pause
    exit /b 1
  )
)
echo Осциллограф должен хранить запись в STOP. Закройте Ultra Sigma перед выгрузкой.
if not "%~1"=="" goto explicit
echo.
echo Выберите каналы выгрузки:
echo [2] CH1 CH2
echo [3] CH1 CH2 CH3
echo [4] CH1 CH2 CH3 CH4
echo [A] Все включённые каналы автоматически
choice /C 234A /N /M "Нажмите 2, 3, 4 или A: "
set "SELECT=%ERRORLEVEL%"
set "CHANNELS="
if "%SELECT%"=="1" set "CHANNELS=--channels 1 2"
if "%SELECT%"=="2" set "CHANNELS=--channels 1 2 3"
if "%SELECT%"=="3" set "CHANNELS=--channels 1 2 3 4"
if "%SELECT%"=="4" set "CHANNELS=--auto-channels"
if not defined CHANNELS exit /b 1
py -3 rigol_export.py %CHANNELS%
set "RESULT=%ERRORLEVEL%"
goto finish
:explicit
py -3 rigol_export.py %*
set "RESULT=%ERRORLEVEL%"
:finish
pause
exit /b %RESULT%
