@echo off
setlocal EnableDelayedExpansion
title IRIS-CV1 - Backup an ESP32 board
echo.
echo  ============================================================
echo   IRIS-CV1  -  BACKUP the program that is on an ESP32 board
echo  ============================================================
echo.
echo  This copies the WHOLE memory of one board into a .bin file,
echo  so the vendor app can be put back later with restore_board.bat.
echo  It does NOT change anything on the board.
echo.

rem ---- find esptool (installed by Arduino IDE's esp32 package) ----
set "ESPTOOL="
for /d %%D in ("%LOCALAPPDATA%\Arduino15\packages\esp32\tools\esptool_py\*") do (
  if exist "%%D\esptool.exe" set "ESPTOOL=%%D\esptool.exe"
)
if not defined ESPTOOL (
  echo  [X] Could not find esptool.exe.
  echo      Install Arduino IDE and the "esp32 by Espressif" 2.0.11 package first
  echo      ^(START_HERE.txt, Part A^), then run this again.
  echo.
  pause
  exit /b 1
)
echo  Using: %ESPTOOL%
echo.

echo  Which board are you backing up?
echo    1 = MAIN board  ^(the ESP32 on the car shield^)
echo    2 = CAMERA board ^(ESP32-CAM^)
set /p WHICH="  Type 1 or 2 and press Enter: "
if "%WHICH%"=="1" ( set "NAME=main" ) else if "%WHICH%"=="2" ( set "NAME=camera" ) else (
  echo  [X] Please type 1 or 2.
  pause
  exit /b 1
)

echo.
echo  Which COM port is the board on?  ^(Arduino IDE: Tools ^> Port, e.g. COM5^)
set /p PORT="  COM port: "
if "%PORT%"=="" ( echo  [X] No port given. & pause & exit /b 1 )

if "%NAME%"=="camera" (
  echo.
  echo  CAMERA: put it in download mode now:
  echo    - USB base board: hold IO0, press+release RST, release IO0
  echo    - USB adapter with wires: jumper IO0 to GND, then press RST
)
echo.
echo  Checking the board...
"%ESPTOOL%" --chip esp32 --port %PORT% --baud 115200 flash_id > "%TEMP%\iris_flashid.txt" 2>&1
if errorlevel 1 (
  type "%TEMP%\iris_flashid.txt"
  echo.
  echo  [X] Could not talk to the board on %PORT%.
  echo      - Is it the right COM port? Is Arduino IDE's Serial Monitor closed?
  echo      - Main board: unplug the camera's 4-wire cable, hold BOOT while this connects.
  echo      - Camera: redo the download-mode step above.
  pause
  exit /b 1
)

set "SIZE=0x400000"
set "BYTES=4194304"
findstr /C:"Detected flash size: 8MB" "%TEMP%\iris_flashid.txt" >nul && ( set "SIZE=0x800000" & set "BYTES=8388608" )
findstr /C:"Detected flash size: 16MB" "%TEMP%\iris_flashid.txt" >nul && ( set "SIZE=0x1000000" & set "BYTES=16777216" )
findstr /C:"MAC:" "%TEMP%\iris_flashid.txt"
findstr /C:"Detected flash size" "%TEMP%\iris_flashid.txt"

set "STAMP=backup"
for /f %%T in ('powershell -NoProfile -Command "Get-Date -Format yyyyMMdd_HHmmss"') do set "STAMP=%%T"
set "OUT=%~dp0%NAME%_vendor_backup_%STAMP%.bin"

if "%NAME%"=="camera" (
  echo.
  echo  CAMERA: put it in download mode AGAIN ^(same as before^), then press a key.
  pause >nul
)
echo.
echo  Reading %SIZE% bytes into:
echo    %OUT%
echo  This takes about 2 minutes. Don't unplug anything.
echo.
"%ESPTOOL%" --chip esp32 --port %PORT% --baud 460800 read_flash 0 %SIZE% "%OUT%"
if errorlevel 1 (
  echo.
  echo  Fast speed failed - retrying slowly ^(about 6 minutes^)...
  if "%NAME%"=="camera" ( echo  Put the CAMERA in download mode again, then press a key. & pause >nul )
  "%ESPTOOL%" --chip esp32 --port %PORT% --baud 115200 read_flash 0 %SIZE% "%OUT%"
  if errorlevel 1 ( echo. & echo  [X] Backup FAILED. Do NOT flash new firmware yet. & pause & exit /b 1 )
)

for %%F in ("%OUT%") do set "GOT=%%~zF"
if not "%GOT%"=="%BYTES%" (
  echo  [X] Backup file is the wrong size ^(%GOT% bytes, expected %BYTES%^). Run this again.
  pause
  exit /b 1
)
echo.
echo  ============================================================
echo   [OK] BACKUP SAVED  ^(%GOT% bytes^)
echo   %OUT%
echo   Copy this file somewhere safe ^(Google Drive / USB stick^).
echo  ============================================================
if "%NAME%"=="camera" echo   Camera: remove the IO0-GND jumper if you used one, press RST.
echo.
pause
