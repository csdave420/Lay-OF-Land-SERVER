@echo off
setlocal enabledelayedexpansion
title Lay of the Land - the server's own game
cd /d "%~dp0"
set "MOD=%~dp0"
set "MOD=%MOD:~0,-1%"
if not exist "%MOD%\Scripts\calc.lua" set "MOD=%~dp0LayOfTheLand\Binaries\Win64\ue4ss\Mods\LOTLMultiplayer"
set "EXE=LayOfTheLand-Win64-Shipping.exe"
set "SETUP=%MOD%\SERVER-GAME.txt"
set "PING_=%MOD%\server_game_ping.txt"
set "STOP_=%MOD%\server_game_stop.txt"
set "CFG=%LOCALAPPDATA%\LayOfTheLand\Saved\Config\Windows\GameUserSettings.ini"
set "KEEP=%MOD%\GameUserSettings.server"
echo The server's own game
echo ---------------------
echo It starts Lay of the Land hidden, without a window. That game belongs to your dedicated server and works
echo out animals, monsters, trees, bombs and explosions for everybody. Nobody plays in it.
echo.
if not exist "%MOD%\Scripts\calc.lua" (
  echo The multiplayer mod 0.12.0 or newer was not found. This file works in the folder of the mod,
  echo or in the "Lay of the Land" folder, next to LayOfTheLand.exe.
  goto end
)
set "STEAM="
for /f "tokens=2,*" %%a in ('reg query "HKCU\Software\Valve\Steam" /v SteamExe 2^>nul ^| find "SteamExe"') do set "STEAM=%%b"
if not defined STEAM (
  echo Steam was not found on this PC. The game needs it, signed in with an account that owns the game.
  goto end
)

rem ---- the link of the server
find "lotl://" "%SETUP%" >nul 2>nul
if not errorlevel 1 goto havelink
echo Which server does it belong to? Open SERVER_GAME_LINK.txt in the server's folder,
echo copy one of the links in it and paste it here (right click), then press Enter.
echo.
set "LINK="
set /p "LINK=Link: "
set "OK_=1"
if not defined LINK set "LINK=x"
if "!LINK:lotl://=!"=="!LINK!" set "OK_="
if "!LINK:#=!"=="!LINK!" set "OK_="
if not defined OK_ (
  echo That is not a link from SERVER_GAME_LINK.txt. It starts with lotl:// and has a # with 32 characters at the end.
  goto end
)
>"%SETUP%" echo(!LINK!
>>"%SETUP%" echo.
>>"%SETUP%" echo The line above belongs to one server and works like a password. Keep it to yourself.
>>"%SETUP%" echo To use another server, delete this file.
>>"%SETUP%" echo.
>>"%SETUP%" echo mode=auto
>>"%SETUP%" echo mode can be auto, graphics or nographics. graphics: draws nothing, but uses the graphics card where the game wants it.
>>"%SETUP%" echo nographics: needs no graphics card at all. auto: graphics if this PC has a graphics card with 2 GB or more.
echo Saved.
echo.
:havelink

rem ---- with or without a graphics card
set "MODE=auto"
for /f "tokens=2 delims==" %%m in ('findstr /b /i "mode=" "%SETUP%"') do set "MODE=%%m"
if /i "%~1"=="graphics" set "MODE=graphics"
if /i "%~1"=="nographics" set "MODE=nographics"
set "MODE=%MODE: =%"
if /i not "%MODE%"=="graphics" if /i not "%MODE%"=="nographics" (
  set "MODE=nographics"
  for /f "delims=" %%g in ('powershell -NoProfile -Command "Get-CimInstance Win32_VideoController | Where-Object { $_.AdapterRAM -ge 2000000000 -and $_.Name -notmatch 'Microsoft|Basic|Remote|Virtual|VMware|QXL|Hyper-V|Citrix' } | Select-Object -First 1 -ExpandProperty Name" 2^>nul') do (
    set "MODE=graphics"
    echo Graphics card: %%g
  )
)

rem ---- is it running already?
call :alive
if defined ALIVE (
  echo The game is already running on this PC, maybe hidden since last time.
  choice /c YN /m "Close it now"
  if errorlevel 2 goto end
  call :close
)
if exist "%KEEP%" copy /y "%KEEP%" "%CFG%" >nul
set /a SHORT=0

:start
set "ARGS=-lotlservergame -unattended -nullrhi"
if /i "%MODE%"=="graphics" set "ARGS=-lotlservergame -unattended -RenderOffScreen -ResX=640 -ResY=360"
if exist "%CFG%" copy /y "%CFG%" "%KEEP%" >nul
del "%STOP_%" 2>nul
>"%PING_%" echo ping
if /i "%MODE%"=="graphics" echo %TIME:~0,8% starting it, with the graphics card
if /i not "%MODE%"=="graphics" echo %TIME:~0,8% starting it, without a graphics card
start "" "%STEAM%" -applaunch 2776090 %ARGS%
set /a N=0
:coming
call :rest 5
set /a N+=5
call :alive
if defined ALIVE goto here
if !N! geq 180 (
  echo %TIME:~0,8% The game did not start. If Steam asks something or is still signing in, answer it. Trying again.
  set /a SHORT+=1
  if !SHORT! geq 3 set "MODE=nographics"
  goto start
)
goto coming

:here
echo %TIME:~0,8% it is running. What it does is written in the server's log and in multiplayer_log.txt.
echo            Keep this window open. Press S here to stop it. Closing the window stops it too, after a few minutes.
set /a N=0, SILENT=0, SECS=0
:look
choice /c SN /n /t 10 /d N >nul 2>nul
set "KEY=!errorlevel!"
if "!KEY!"=="1" goto stop
if not "!KEY!"=="2" call :rest 10
set /a N+=10, SECS+=10
call :alive
if not defined ALIVE goto gone
if !N! lss 60 goto look
set /a N=0
if not exist "%PING_%" set /a SILENT=0
if exist "%PING_%" set /a SILENT+=1
>"%PING_%" echo ping
if !SILENT! lss 8 goto look
echo %TIME:~0,8% It has not answered for 8 minutes, so it is closed and started again.
call :close
:gone
call :rest 5
if exist "%KEEP%" copy /y "%KEEP%" "%CFG%" >nul
if !SECS! geq 120 set /a SHORT=0
if !SECS! lss 120 set /a SHORT+=1
if !SHORT! lss 3 goto again
if /i not "%MODE%"=="graphics" goto tired
echo %TIME:~0,8% It ended three times within two minutes. Now trying it without the graphics card.
set "MODE=nographics"
set /a SHORT=0
goto start
:tired
if !SHORT! lss 6 goto again
echo %TIME:~0,8% It keeps ending right away. Send multiplayer_log.txt to the one who made the mod:
echo            %MOD%
goto end
:again
echo %TIME:~0,8% the game has ended. Starting it again.
goto start

:stop
echo %TIME:~0,8% stopping it...
>"%STOP_%" echo stop
set /a N=0
:stopping
call :rest 3
set /a N+=3
call :alive
if defined ALIVE if !N! lss 45 goto stopping
if defined ALIVE call :close
if exist "%KEEP%" copy /y "%KEEP%" "%CFG%" >nul
del "%KEEP%" "%STOP_%" "%PING_%" 2>nul
echo Stopped. The players' games calculate for themselves now.
goto end

:alive
set "ALIVE="
for /f "tokens=1 delims=," %%m in ('tasklist /fo csv /nh /fi "imagename eq %EXE%" 2^>nul ^| find "%EXE%"') do set "ALIVE=1"
exit /b 0

:close
taskkill /f /im "%EXE%" >nul 2>nul
call :rest 5
exit /b 0

:rest
set /a R=%~1+1
ping -n !R! 127.0.0.1 >nul
exit /b 0

:end
echo.
pause
