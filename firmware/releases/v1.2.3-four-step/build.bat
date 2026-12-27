@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "XC8=C:\Program Files\Microchip\xc8\v3.10\bin\xc8-cc.exe"
set "DFP="
for /d %%D in ("C:\Program Files\Microchip\MPLABX\v6.30\packs\Microchip\PIC16F1xxxx_DFP\*") do (
    if exist "%%~fD\xc8\pic" set "DFP=%%~fD\xc8"
)
for /d %%D in ("%USERPROFILE%\.mchp_packs\Microchip\PIC16F1xxxx_DFP\*") do (
    if exist "%%~fD\xc8\pic" set "DFP=%%~fD\xc8"
)
if not exist "%XC8%" (
    echo XC8 not found: "%XC8%"
    exit /b 1
)
if not defined DFP (
    echo PIC16F1xxxx_DFP not found
    exit /b 1
)
if not exist "build" mkdir "build"
set "NAME=BMS_v123_RGB_HANDLE_4STEP_MONITOR"
set "MODE=-DBMS_BENCH_CHARGE=0"
if /i "%~1"=="bench" (
    set "NAME=BMS_v123_RGB_HANDLE_4STEP_MONITOR_BENCH"
    set "MODE=-DBMS_BENCH_CHARGE=1"
)
if exist "build\%NAME%.hex" del /q "build\%NAME%.hex"
"%XC8%" -mcpu=16F18346 -mdfp="%DFP%" -O1 %MODE% -o "build\%NAME%.elf" "BMS_v123_RGB_HANDLE_4STEP_MONITOR_main.c"
if errorlevel 1 (
    echo BUILD ERROR - do not use old HEX.
    exit /b 1
)
if not exist "build\%NAME%.hex" (
    echo HEX file not found
    exit /b 1
)
echo Ready: build\%NAME%.hex
exit /b 0
