@echo off
rem Builds the newest C++ code first, then opens the project. Opening from the Epic launcher skips the build and starts old code.
title COOMBIE BODYCAM
cd /d "%~dp0"
set "UE=%USERPROFILE%\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" set "UE=%ProgramFiles%\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" (
  echo Unreal Engine 5.8 bulunamadi.
  pause
  exit /b 1
)
tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>nul | find /I "UnrealEditor.exe" >nul
if not errorlevel 1 (
  echo Unreal su an acik. Once kapat, sonra bu dosyayi yeniden ac.
  pause
  exit /b 1
)
echo Oyun derleniyor, birkac dakika surebilir...
call "%UE%\Engine\Build\BatchFiles\Build.bat" coombiebodycamEditor Win64 Development -Project="%~dp0coombiebodycam.uproject" -WaitMutex
if errorlevel 1 (
  echo.
  echo DERLEME HATASI: bu pencerenin resmini Claude'a gonder.
  pause
  exit /b 1
)
echo Aciliyor...
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0coombiebodycam.uproject"
