@echo off
rem Builds the MetaHuman characters listed in Saved\cb_mh_chain.txt, one per Unreal start (each needs about 10 GB of memory), then opens the game.
title COOMBIE - karakterler yapiliyor
cd /d "%~dp0"
tasklist /FI "IMAGENAME eq UnrealEditor.exe" 2>nul | find /I "UnrealEditor.exe" >nul
if not errorlevel 1 goto running
set "UE="
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul ^| find "InstalledDirectory"') do set "UE=%%B"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" set "UE=%USERPROFILE%\Epic Games\UE_5.9"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" goto noengine

call "%UE%\Engine\Build\BatchFiles\Build.bat" coombiebodycamEditor Win64 Development -Project="%~dp0coombiebodycam.uproject" -WaitMutex
if errorlevel 1 goto builderror

echo auto> "Saved\cb_mh_auto.txt"
set N=0
:loop
set /a N+=1
if %N% GTR 9 goto finish
del "Saved\cb_mh_left.txt" 2>nul
echo.
echo %N%. acilis: Unreal kendi acilip bir karakter yapacak ve kendi kapanacak. Hicbir seye dokunma...
<nul set /p "=py:cb_mh_chain.py"> "Saved\cb_run_build.flag"
start "" /wait "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0coombiebodycam.uproject" -unattended
if exist "Saved\cb_mh_left.txt" find "NONE" "Saved\cb_mh_left.txt" >nul && goto finish
goto loop

:finish
del "Saved\cb_mh_auto.txt" 2>nul
del "Saved\cb_run_build.flag" 2>nul
echo.
echo Bitti, oyun aciliyor...
call "%~dp0OYUNU_AC.bat"
exit /b 0

:running
echo Unreal su an acik. Once kapat, sonra bu dosyayi yeniden ac.
pause
exit /b 1
:noengine
echo Unreal Engine 5.9 bulunamadi.
pause
exit /b 1
:builderror
echo DERLEME HATASI: bu pencerenin resmini Claude'a gonder.
pause
exit /b 1
