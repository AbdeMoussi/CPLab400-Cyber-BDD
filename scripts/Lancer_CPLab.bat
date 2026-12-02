@echo off
chcp 65001 >nul
setlocal
REM ======================================================================
REM  CPLab 400 - lance Mosquitto, Node-RED et ouvre la supervision (web\supervision-historique)
REM  Version du depot : scripts\Lancer_CPLab.bat (broker\ doit contenir passwd)
REM  Double-cliquer ce fichier. Pour tout arreter : Arreter_CPLab.bat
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

REM --- 3. Page web principale ----------------------------------------------
REM supervision_festo_historique_admin s'ouvre en local (file://) : c'est la
REM seule origine acceptee par l'API historique (CORS "null" dans api-auth.js).
set "PAGE=%ROOT%web\supervision-historique\index.html"
if not exist "%PAGE%" (
    echo  [!] Page introuvable : %PAGE%
) else (
    echo  [3/3] Supervision : web\supervision-historique\index.html
    echo        broker ws://localhost:9001 ^(ou wss://localhost:9443^), API https://localhost:1880/api/festo/historique
)

echo.
echo  Adresses IPv4 de ce PC ^(doivent correspondre a l'IP saisie sur les Tab5^) :
for /f "tokens=2 delims=:" %%a in ('ipconfig ^| findstr /c:"IPv4"') do echo     %%a
echo.

if /i "%~1"=="nobrowser" goto fin
echo  Ouverture du navigateur dans 12 s ^(le temps que Node-RED demarre^)...
ping -n 13 127.0.0.1 >nul
REM Le dashboard en premier : il permet d'accepter le certificat HTTPS de Node-RED,
REM sans quoi l'onglet Historique SQL ne peut pas joindre l'API.
start "" "https://localhost:1880/dashboard"
if exist "%PAGE%" start "" "%PAGE%"

:fin
echo.
echo  Tout est lance. Les 3 services tournent dans leurs propres fenetres.
echo  Pour tout arreter : Arreter_CPLab.bat
echo.
endlocal
