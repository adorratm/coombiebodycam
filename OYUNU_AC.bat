@echo off
rem First run with 5.9: copies Content to _yedek_5.8 (assets saved by 5.9 cannot be opened by 5.8).
rem Then builds the newest C++ code and opens the project. Opening from the Epic launcher skips the build and starts old code.
title COOMBIE BODYCAM
cd /d "%~dp0"
set "UE="
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "UE=%%B"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" set "UE=%USERPROFILE%\Epic Games\UE_5.9"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" set "UE=%ProgramFiles%\Epic Games\UE_5.9"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" goto noengine
echo Motor: "%UE%"

tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>nul | find /I "UnrealEditor.exe" >nul
if not errorlevel 1 goto running

if not exist "%UE%\Engine\Plugins\MetaHuman\MetaHumanCharacter\Content\Optional" (
  echo.
  echo UYARI: MetaHuman Creator Core Data bulunamadi. Launcher'da indirme surerse bu pencereyi kapat, bitince tekrar ac.
  echo Yine de devam etmek icin bir tusa bas.
  pause >nul
)

if exist "_yedek_5.8\TAMAM.txt" goto build
echo.
echo 5.8 yedegi aliniyor, yaklasik 42 GB. Bu yalnizca bir kez olur, pencereyi kapatma...
robocopy "%~dp0Content" "%~dp0_yedek_5.8\Content" /E /MT:16 /R:1 /W:1 /NFL /NDL /NP
if errorlevel 8 goto nobackup
echo ok> "_yedek_5.8\TAMAM.txt"

:build
echo.
echo Oyun derleniyor. 5.9 ile ilk derleme uzun surebilir...
call "%UE%\Engine\Build\BatchFiles\Build.bat" coombiebodycamEditor Win64 Development -Project="%~dp0coombiebodycam.uproject" -WaitMutex
if errorlevel 1 goto builderror
echo Aciliyor...
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0coombiebodycam.uproject"
exit /b 0

:noengine
echo Unreal Engine 5.9 bulunamadi. Kurulum bitti mi?
pause
exit /b 1
:running
echo Unreal su an acik. Once kapat, sonra bu dosyayi yeniden ac.
pause
exit /b 1
:nobackup
echo.
echo YEDEK ALINAMADI, oyun acilmadi. Bu pencerenin resmini Claude'a gonder.
pause
exit /b 1
:builderror
echo.
echo DERLEME HATASI: bu pencerenin resmini Claude'a gonder.
pause
exit /b 1
