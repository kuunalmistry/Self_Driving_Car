@echo off
setlocal EnableDelayedExpansion
title IRIS-CV1 - Restore a backup onto an ESP32 board
echo.
echo  ============================================================
echo   IRIS-CV1  -  RESTORE a backup (puts the vendor app back)
echo  ============================================================
echo.
echo  This ERASES what is on the board now and writes a backup
echo  made earlier by backup_board.bat.
echo.

set "ESPTOOL="
for /d %%D in ("%LOCALAPPDATA%\Arduino15\packages\esp32\tools\esptool_py\*") do (
  if exist "%%D\esptool.exe" set "ESPTOOL=%%D\esptool.exe"
)
if not defined ESPTOOL (
  echo  [X] Could not find esptool.exe. Install Arduino IDE + esp32 2.0.11 first.
  pause
  exit /b 1
)

echo  Backups found in this folder:
echo.
set /a N=0
for %%F in ("%~dp0*.bin") do (
  set /a N+=1
  set "F!N!=%%~fF"
  echo    !N! = %%~nxF
)
if %N%==0 ( echo  [X] No .bin backup files next to this script. & pause & exit /b 1 )
echo.
set /p PICK="  Type the number of the backup to restore: "
set "FILE=!F%PICK%!"
if not defined FILE ( echo  [X] Not a valid number. & pause & exit /b 1 )

echo.
echo  CHECK: main_... files go on the MAIN board, camera_... files on the CAMERA.
echo  Restoring:  %FILE%
echo.
set /p PORT="  COM port of the board (Arduino IDE: Tools > Port, e.g. COM5): "
if "%PORT%"=="" ( echo  [X] No port given. & pause & exit /b 1 )
echo.
echo  If this is the CAMERA, put it in download mode now:
echo    - USB base board: hold IO0, press+release RST, release IO0
echo    - adapter with wires: jumper IO0 to GND, press RST
echo  If this is the MAIN board: unplug the camera's 4-wire cable first.
echo.
set /p OK="  Type YES to erase the board and restore: "
if /i not "%OK%"=="YES" ( echo  Cancelled. & pause & exit /b 0 )

"%ESPTOOL%" --chip esp32 --port %PORT% --baud 460800 write_flash 0x0 "%FILE%"
if errorlevel 1 (
  echo.
  echo  Fast speed failed - retrying slowly...
  "%ESPTOOL%" --chip esp32 --port %PORT% --baud 115200 write_flash 0x0 "%FILE%"
  if errorlevel 1 ( echo  [X] Restore FAILED. Check the port / download mode and try again. & pause & exit /b 1 )
)
echo.
echo  [OK] Restored. Remove any IO0-GND jumper, then press RST (or power-cycle the car).
echo.
pause
