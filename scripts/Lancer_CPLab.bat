@echo off
chcp 65001 >nul
setlocal
REM ======================================================================
REM  CPLab 400 - lance Mosquitto, Node-RED et le site de supervision HTTPS
REM  Version du depot : scripts\Lancer_CPLab.bat (broker\ doit contenir passwd)
REM  Pour tout arreter : scripts\Arreter_CPLab.bat
REM  Option : Lancer_CPLab.bat nobrowser  (n'ouvre pas le navigateur)
REM ======================================================================
set "ROOT=%~dp0..\"
REM Dossier d'installation de Mosquitto (contient mosquitto.exe) : a adapter
set "MOSQ=C:\Program Files\mosquitto"
title CPLab 400 - lanceur

echo.
echo  === CPLab 400 : demarrage ===
echo.

REM --- 1. Mosquitto -------------------------------------------------------
sc query mosquitto | find "RUNNING" >nul
if %errorlevel%==0 (
    echo  [!] Le service Windows "mosquitto" tourne deja avec une AUTRE configuration.
    echo      Arretez-le ^(services.msc ou "net stop mosquitto" en administrateur^) puis relancez.
    pause
    exit /b 1
)
netstat -ano | find ":8883 " | find "LISTENING" >nul
if %errorlevel%==0 (
    echo  [=] Mosquitto semble deja lance ^(port 8883 occupe^), etape ignoree.
) else (
    echo  [1/3] Mosquitto  : ports 1883, 8883 ^(Tab5 MQTTS^), 9001, 9443 ^(wss^)
    start "CPLab - Mosquitto" /D "%ROOT%broker" "%MOSQ%\mosquitto.exe" -c mosquitto.conf -v
    ping -n 3 127.0.0.1 >nul
)

REM --- 2. Node-RED --------------------------------------------------------
netstat -ano | find ":1880 " | find "LISTENING" >nul
if %errorlevel%==0 (
    echo  [=] Node-RED semble deja lance ^(port 1880 occupe^), etape ignoree.
) else (
    echo  [2/3] Node-RED   : https://localhost:1880  ^(dashboard : /dashboard^)
    start "CPLab - Node-RED" cmd /k node-red
)

REM --- 3. Site de supervision HTTPS ---------------------------------------
netstat -ano | find ":8443 " | find "LISTENING" >nul
if %errorlevel%==0 (
    echo  [=] Site deja lance ^(port 8443 occupe^), etape ignoree.
) else (
    echo  [3/3] Supervision : https://localhost:8443  ^(broker : wss://localhost:9443^)
    start "CPLab - Supervision HTTPS" /D "%ROOT%web\supervision-https" cmd /k node serve-https.js
)

echo.
echo  Adresses IPv4 de ce PC ^(doit correspondre a BROKER_HOST des Tab5^) :
for /f "tokens=2 delims=:" %%a in ('ipconfig ^| findstr /c:"IPv4"') do echo     %%a
echo.

if /i "%~1"=="nobrowser" goto fin
echo  Ouverture du navigateur dans 12 s ^(le temps que Node-RED demarre^)...
ping -n 13 127.0.0.1 >nul
start "" "https://localhost:1880/dashboard"
start "" "https://localhost:8443"

:fin
echo.
echo  Tout est lance. Les 3 services tournent dans leurs propres fenetres.
echo  Pour tout arreter : Arreter_CPLab.bat
echo.
endlocal
