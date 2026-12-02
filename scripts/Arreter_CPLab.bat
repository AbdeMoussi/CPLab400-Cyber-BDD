@echo off
chcp 65001 >nul
REM ======================================================================
REM  CPLab 400 - arrete Mosquitto, Node-RED et le site de supervision
REM  (les processus qui ecoutent sur 1880, 8443 et 8883)
REM ======================================================================
echo.
echo  === CPLab 400 : arret ===
powershell -NoProfile -Command ^
  "$ports = 1880, 8443, 8883, 1883;" ^
  "$ids = Get-NetTCPConnection -State Listen -ErrorAction SilentlyContinue | Where-Object { $ports -contains $_.LocalPort } | Select-Object -ExpandProperty OwningProcess -Unique;" ^
  "if (-not $ids) { Write-Host '  Rien a arreter.' }" ^
  "foreach ($id in $ids) { $p = Get-Process -Id $id -ErrorAction SilentlyContinue; if ($p) { Write-Host ('  Arret de ' + $p.ProcessName + ' (PID ' + $id + ')'); Stop-Process -Id $id -Force } }"
echo.
echo  Termine. Vous pouvez fermer les fenetres restantes.
ping -n 4 127.0.0.1 >nul
