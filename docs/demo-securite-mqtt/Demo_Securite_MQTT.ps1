# =====================================================================
#  CPLab 400 - Démonstration de sécurité MQTT (3 essais)
#  1. Connexion TLS réussie (CA CPLab + compte valide)
#     1b. Refus TLS avec une autre CA
#  2. Connexion anonyme refusée
#  3. Publication refusée par l'ACL malgré une connexion acceptée
#     3b. Le même compte peut lire : il est bien connecté, mais ses droits sont limités
#
#  Lancer : double-clic sur Lancer_Demo.bat (ou powershell -ExecutionPolicy Bypass -File ...)
#  Les mots de passe sont demandés en saisie masquée et ne s'affichent jamais.
# =====================================================================

param(
    [string]$Broker = "127.0.0.1",
    [int]$Port = 8883,
    [string]$MosquittoDir = "C:\Program Files\mosquitto",
    [string]$Ca = "$PSScriptRoot\..\..\broker\certs\ca.crt",
    [string]$AutreCa = "$PSScriptRoot\..\..\broker\certs\autre_ca.crt",
    [switch]$TesterCompteTablette
)

# Le nom ou l'IP de Broker doit figurer dans le certificat du serveur.
$superviseur = "admin"                               # compte superviseur (lecture/écriture cplab/#)
$maintenance = "maintenance"                         # compte maintenance (écriture limitée à ack et plan)
$topicHb     = "cplab/hb/maint-m1"                   # heartbeat de la Tab5 Maintenance (toutes les 10 s)
$topicTest   = "cplab/demo/acl-check"                # topic hors droits, sans effet sur les tablettes
# ----------------------------------------------------------------------

$sub = Join-Path $MosquittoDir "mosquitto_sub.exe"
$pub = Join-Path $MosquittoDir "mosquitto_pub.exe"

function Titre($t) {
    Write-Host ""
    Write-Host ("=" * 70) -ForegroundColor DarkCyan
    Write-Host "  $t" -ForegroundColor Cyan
    Write-Host ("=" * 70) -ForegroundColor DarkCyan
}

function Attendre($msg = "Entrée pour continuer...") {
    Write-Host ""
    Read-Host "  $msg" | Out-Null
}

# Lance un client Mosquitto et colore les lignes importantes.
function Invoke-Mqtt([string]$exe, [string[]]$argList, [string]$affiche) {
    Write-Host ""
    Write-Host "  > $affiche" -ForegroundColor DarkGray
    Write-Host ""
    & $exe @argList 2>&1 | ForEach-Object {
        $l = "$_"
        if     ($l -match 'CONNACK \(0\)|received PUBLISH|^cplab/')        { Write-Host "    $l" -ForegroundColor Green }
        elseif ($l -match 'CONNACK \((?!0\))|PUBACK \(.*(135|0x87)|Not authori|not authori|refused|certificate verify failed|Error|error|denied') { Write-Host "    $l" -ForegroundColor Red }
        elseif ($l -match 'PUBACK')                                         { Write-Host "    $l" -ForegroundColor Yellow }
        else                                                                { Write-Host "    $l" }
    }
}

function Lire-MotDePasse([string]$compte) {
    $s = Read-Host "  Mot de passe du compte '$compte' (saisie masquée)" -AsSecureString
    $b = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($s)
    try { return [Runtime.InteropServices.Marshal]::PtrToStringBSTR($b) } finally { [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($b) }
}

# ---------------------------------------------------------------- vérifications
foreach ($f in $sub, $pub, $ca, $autreCa) { if (-not (Test-Path $f)) { Write-Host "Fichier manquant : $f" -ForegroundColor Red; exit 1 } }

Titre "Préparation (hors projection)"
Write-Host "  Broker : ${broker}:$port   CA : $ca"
$pwdSup  = Lire-MotDePasse $superviseur
$pwdMain = Lire-MotDePasse $maintenance
if ($TesterCompteTablette) { $pwdTab5 = Lire-MotDePasse 'tab5-maint-m1' }
Clear-Host

# ---------------------------------------------------------------- 1
Titre "1. Connexion TLS + compte valide  ->  acceptée"
Write-Host "  Le client vérifie le certificat du broker avec la CA CPLab, puis s'authentifie."
Write-Host "  À montrer : CONNACK (0) = succès, puis un heartbeat réel de la Tab5 Maintenance."
Invoke-Mqtt $sub @("-h", $broker, "-p", $port, "--cafile", $ca, "-V", "mqttv5", "-u", $superviseur, "-P", $pwdSup, "-t", $topicHb, "-v", "-d", "-C", "1", "-W", "30") `
    "mosquitto_sub -h $broker -p $port --cafile ca.crt -V mqttv5 -u $superviseur -P ******** -t $topicHb -v -d"
Attendre

Titre "1b. Même commande avec une AUTRE CA  ->  refus TLS"
Write-Host "  Le client ne reconnaît pas le certificat du broker : la connexion s'arrête avant MQTT."
Invoke-Mqtt $sub @("-h", $broker, "-p", $port, "--cafile", $autreCa, "-V", "mqttv5", "-u", $superviseur, "-P", $pwdSup, "-t", $topicHb, "-v", "-d", "-W", "10") `
    "mosquitto_sub -h $broker -p $port --cafile autre_ca.crt -V mqttv5 -u $superviseur -P ******** -t $topicHb -v -d"
Attendre

# ---------------------------------------------------------------- 2
Titre "2. Même connexion TLS, SANS compte  ->  refusée"
Write-Host "  La CA prouve l'identité du broker ; le compte prouve l'identité du client."
Write-Host "  À montrer : CONNACK avec code d'erreur (135 = Not authorized)."
Invoke-Mqtt $sub @("-h", $broker, "-p", $port, "--cafile", $ca, "-V", "mqttv5", "-t", $topicHb, "-v", "-d", "-W", "10") `
    "mosquitto_sub -h $broker -p $port --cafile ca.crt -V mqttv5 -t $topicHb -v -d"
Attendre

# ---------------------------------------------------------------- 3
Titre "3. Compte maintenance : publication hors de ses droits  ->  refusée"
Write-Host "  À montrer : CONNACK (0) = le compte est connecté,"
Write-Host "              puis PUBACK avec code 135 (Not authorized) = l'ACL bloque ce topic."
Invoke-Mqtt $pub @("-h", $broker, "-p", $port, "--cafile", $ca, "-V", "mqttv5", "-u", $maintenance, "-P", $pwdMain, "-t", $topicTest, "-m", "test ACL", "-q", "1", "-d") `
    "mosquitto_pub -h $broker -p $port --cafile ca.crt -V mqttv5 -u $maintenance -P ******** -t $topicTest -m ""test ACL"" -q 1 -d"
Attendre

Titre "3b. Le même compte maintenance peut LIRE le heartbeat  ->  autorisé"
Write-Host "  L'ACL lui donne la lecture sur cplab/# : connecté, mais droits limités en écriture."
Invoke-Mqtt $sub @("-h", $broker, "-p", $port, "--cafile", $ca, "-V", "mqttv5", "-u", $maintenance, "-P", $pwdMain, "-t", $topicHb, "-v", "-d", "-C", "1", "-W", "30") `
    "mosquitto_sub -h $broker -p $port --cafile ca.crt -V mqttv5 -u $maintenance -P ******** -t $topicHb -v -d"

if ($TesterCompteTablette) {
    Attendre
    Titre "4. Compte embarqué tab5-maint-m1 -> publication hors ACL refusée"
    Write-Host "  À montrer : CONNACK (0), puis PUBACK avec code 135 (Not authorized)."
    Invoke-Mqtt $pub @("-h", $broker, "-p", $port, "--cafile", $ca, "-V", "mqttv5", "-u", "tab5-maint-m1", "-P", $pwdTab5, "-t", $topicTest, "-m", "test ACL", "-q", "1", "-d") `
        "mosquitto_pub -h $broker -p $port --cafile ca.crt -V mqttv5 -u tab5-maint-m1 -P ******** -t $topicTest -q 1 -d"
    $pwdTab5 = $null
}

$pwdSup = $null; $pwdMain = $null
Titre "Fin de la démonstration"
Write-Host "  1. TLS + compte valide : accepté      1b. autre CA : refus TLS"
Write-Host "  2. sans compte : refusé              3. publication hors ACL : refusée (lecture autorisée)"
Attendre "Entrée pour fermer"
