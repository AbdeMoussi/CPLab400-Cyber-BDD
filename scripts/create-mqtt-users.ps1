# Cree le fichier passwd de Mosquitto avec les 3 comptes utilises par l'ACL.
# A lancer dans PowerShell depuis la racine du depot :
#   .\scripts\create-mqtt-users.ps1
# Chaque mot de passe est demande (saisie masquee) et stocke sous forme de hash.
param([string]$MosquittoDir = "C:\Program Files\mosquitto",
      [string]$PasswdFile   = "$PSScriptRoot\..\broker\passwd")

$exe = Join-Path $MosquittoDir "mosquitto_passwd.exe"
if (-not (Test-Path $exe)) { Write-Error "mosquitto_passwd.exe introuvable dans $MosquittoDir"; exit 1 }

if (Test-Path $PasswdFile) { Remove-Item $PasswdFile -Confirm:$false }
New-Item -ItemType File -Path $PasswdFile | Out-Null

foreach ($u in @("admin", "cplab", "maintenance")) {
    Write-Host "Mot de passe pour le compte MQTT '$u' :"
    & $exe $PasswdFile $u
}
Write-Host "Fichier cree : $PasswdFile (ne pas le committer, il est dans .gitignore)"
