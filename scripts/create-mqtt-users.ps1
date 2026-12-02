# Cree le fichier passwd de Mosquitto avec les comptes utilises par l'ACL.
# A lancer dans PowerShell depuis la racine du depot :
#   .\scripts\create-mqtt-users.ps1
# Chaque mot de passe est demande (saisie masquee) et stocke sous forme de hash.
param([string]$MosquittoDir = "C:\Program Files\mosquitto",
      [string]$PasswdFile   = "$PSScriptRoot\..\broker\passwd")

$exe = Join-Path $MosquittoDir "mosquitto_passwd.exe"
if (-not (Test-Path $exe)) { Write-Error "mosquitto_passwd.exe introuvable dans $MosquittoDir"; exit 1 }

if (-not (Test-Path -LiteralPath $PasswdFile)) {
    New-Item -ItemType File -Path $PasswdFile -ErrorAction Stop | Out-Null
}

foreach ($u in @("admin", "cplab", "maintenance", "tab5-prod-st1", "tab5-maint-m1")) {
    Write-Host "Mot de passe pour le compte MQTT '$u' :"
    & $exe $PasswdFile $u
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
Write-Host "Fichier mis a jour : $PasswdFile (ne pas le committer, il est dans .gitignore)"
