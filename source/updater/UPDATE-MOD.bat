@echo off
setlocal EnableExtensions DisableDelayedExpansion
title Lay of the Land multiplayer mod - update
rem Puts the mod from the zip next to this file into the game. Removes the old program files first.
rem Kept: player_key.bin, SERVER.txt, worlds.txt, inventories, waiting_*.bin, unfinished downloads and the logs.
set "EXE=LayOfTheLand-Win64-Shipping.exe"
set "SUB=LayOfTheLand\Binaries\Win64"
set "MODSUB=ue4ss\Mods\LOTLMultiplayer"
set "LINK=https://github.com/csdave420/Lay-OF-Land-SERVER"
set "WORK=%TEMP%\lotl_update_%RANDOM%%RANDOM%"
set "ZIP="
set "WIN="
set "OLD="
set "NEW="
echo.
echo   LAY OF THE LAND MULTIPLAYER MOD - UPDATE
echo.

rem ---- the zip: dropped onto this file, or the newest one next to it
if /i "%~x1"==".zip" set "ZIP=%~f1"
if defined ZIP goto unpack
for /f "delims=" %%F in ('dir /b /a-d /o-d "%~dp0LOTL*Multiplayer*.zip" 2^>nul') do if not defined ZIP set "ZIP=%~dp0%%F"
if defined ZIP goto unpack
echo   No mod zip found next to this file.
echo   Download LOTLMultiplayer-....zip from
echo     %LINK%
echo   and put it in the same folder as this file:
echo     "%~dp0"
echo   If you opened this file inside a zip, extract it first.
goto failed

:unpack
echo   Zip:      "%ZIP%"
md "%WORK%" 2>nul
if exist "%SystemRoot%\System32\tar.exe" "%SystemRoot%\System32\tar.exe" -xf "%ZIP%" -C "%WORK%" 2>nul
if exist "%WORK%\%MODSUB%\Scripts\main.lua" goto unpacked
powershell -NoProfile -Command "Expand-Archive -LiteralPath $env:ZIP -DestinationPath $env:WORK -Force" 2>nul
if exist "%WORK%\%MODSUB%\Scripts\main.lua" goto unpacked
echo.
echo   This zip could not be read, or it does not hold the mod. Download it again from
echo     %LINK%
echo   Nothing was changed.
goto failed
:unpacked
if not exist "%WORK%\%MODSUB%\lotl_net.dll" goto incomplete
call :version NEW "%WORK%\%MODSUB%\Scripts\main.lua"
if not defined NEW goto incomplete

rem ---- the game: this folder, Steam's libraries, or ask
call :try "%~dp0."
call :try "%~dp0%SUB%"
set "STEAM="
for /f "tokens=1,2,*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul') do if /i "%%A"=="SteamPath" set "STEAM=%%C"
if defined STEAM call :steam "%STEAM:/=\%"
call :steam "%ProgramFiles(x86)%\Steam"
:asked
if defined WIN goto found
echo.
echo   The game was not found. In Steam: right-click the game, Manage,
echo   Browse local files. Drag that folder into this window and press Enter.
set "ASK="
set /p "ASK=  Folder: "
if not defined ASK goto failed
set "ASK=%ASK:"=%"
call :try "%ASK%"
call :try "%ASK%\%SUB%"
call :try "%ASK%\Binaries\Win64"
if not defined WIN echo   %EXE% is not in there.
goto asked

:found
set "MOD=%WIN%\%MODSUB%"
if exist "%MOD%\Scripts\main.lua" call :version OLD "%MOD%\Scripts\main.lua"
if not defined OLD set "OLD=not installed"
echo   Game:     "%WIN%"
echo   Now:      %OLD%
echo   New:      %NEW%
echo.
if "%OLD%"=="not installed" goto running
call :number NEWNUM %NEW%
call :number OLDNUM %OLD%
if %NEWNUM% GEQ %OLDNUM% goto running
echo   The zip is OLDER than what you have.
set "YES="
set /p "YES=  To put it in anyway, type Y and press Enter: "
if not defined YES goto failed
set "YES=%YES:"=%"
if /i not "%YES%"=="Y" goto failed

:running
tasklist /fi "imagename eq %EXE%" /fo csv /nh 2>nul | findstr /i /c:"LayOfTheLand" >nul
if errorlevel 1 goto remove
echo   The game is running. Close it completely, then press a key.
pause >nul
goto running

rem ---- out with the old files. The dll goes first: if that fails, nothing else has been touched
:remove
if not exist "%MOD%\" goto copy
if exist "%MOD%\lotl_net.dll" del /f /q "%MOD%\lotl_net.dll" 2>nul
if exist "%MOD%\lotl_net.dll" goto locked
if exist "%MOD%\Scripts" rd /s /q "%MOD%\Scripts" 2>nul
if exist "%MOD%\Scripts" goto locked
for %%F in (README.txt MinHook-LICENSE.txt enabled.txt to_game.box to_net.box) do if exist "%MOD%\%%F" del /f /q "%MOD%\%%F" 2>nul
echo   Old files removed.

:copy
xcopy "%WORK%\ue4ss" "%WIN%\ue4ss" /e /i /y /q /r >nul
if errorlevel 1 goto copyfailed
fc /b "%WORK%\%MODSUB%\lotl_net.dll" "%MOD%\lotl_net.dll" >nul 2>nul
if errorlevel 1 goto copyfailed
fc /b "%WORK%\%MODSUB%\Scripts\main.lua" "%MOD%\Scripts\main.lua" >nul 2>nul
if errorlevel 1 goto copyfailed
echo   New files are in and checked.
echo.
if exist "%WIN%\dwmapi.dll" goto done
echo   ATTENTION: UE4SS is not installed, so the game will not load the mod.
echo   Get UE4SS_v4.0.0.zip from github.com/UE4SS-RE/RE-UE4SS/releases
echo   and extract it into the folder shown at "Game" above.
echo.
:done
echo   DONE. The mod is now version %NEW%.
echo   Your player key, server link and saved inventories were kept.
echo.
call :clean
pause
exit /b 0

:locked
echo   An old file could not be removed. Close the game completely and try again.
echo   If that does not help: right-click this file, Run as administrator.
goto failed
:copyfailed
echo   The new files could not be copied. The mod will not work until this is done:
echo   run this file again, or right-click it and choose Run as administrator.
goto failed
:incomplete
echo   A file is missing in this zip. Download it again. Nothing was changed.
:failed
echo.
echo   NOT UPDATED.
echo.
call :clean
pause
exit /b 1

:clean
if exist "%WORK%\" rd /s /q "%WORK%" 2>nul
exit /b 0
:version
for /f "tokens=3 delims== " %%V in ('findstr /b /c:"local VERSION" "%~2"') do set "%1=%%~V"
exit /b 0
:number
set "%1=0"
for /f "tokens=1-3 delims=." %%A in ("%~2") do set /a "%1=%%A*1000000+%%B*1000+%%C" 2>nul
exit /b 0
:steam
if defined WIN exit /b 0
call :library "%~1"
if not exist "%~1\steamapps\libraryfolders.vdf" exit /b 0
for /f "usebackq tokens=1,*" %%A in ("%~1\steamapps\libraryfolders.vdf") do if /i "%%~A"=="path" call :library "%%~B"
exit /b 0
:library
if defined WIN exit /b 0
set "LIB=%~1"
set "LIB=%LIB:\\=\%"
call :try "%LIB%\steamapps\common\Lay of the Land\%SUB%"
exit /b 0
:try
if defined WIN exit /b 0
if exist "%~1\%EXE%" set "WIN=%~f1"
exit /b 0
