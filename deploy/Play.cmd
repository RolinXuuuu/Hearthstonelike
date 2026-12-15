@echo off
setlocal
cd /d "%~dp0"
call :player
if not errorlevel 1 goto game
start "hearthstonelike - Player" /min "%~dp0ember_player.exe"
for /l %%n in (1,1,8) do (
    call :player
    if not errorlevel 1 goto game
)
echo Player service did not start. Check port 9073 and access to player-data.
pause
exit /b 1
:game
call :ready
if not errorlevel 1 goto play
start "hearthstonelike - Server" /min "%~dp0ember_server.exe"
for /l %%n in (1,1,8) do (
    call :ready
    if not errorlevel 1 goto play
)
echo Server did not start. Check ports 9071 and 9072.
pause
exit /b 1
:play
start "" "%~dp0hearthstonelike.exe" %*
exit /b 0
:ready
curl.exe --noproxy * -sf --max-time 1 http://127.0.0.1:9072/metrics | findstr /b ember_matches >nul
exit /b %errorlevel%
:player
curl.exe --noproxy * -sf --max-time 1 http://127.0.0.1:9073/healthz | findstr ember_player >nul
exit /b %errorlevel%
