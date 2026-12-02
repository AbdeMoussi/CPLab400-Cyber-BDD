# Lire un journal CSV depuis une TAB5

Le menu **Journal local** permet de consulter les événements récents. Pour vérifier le HMAC de toutes les lignes conservées, récupérer le fichier CSV LittleFS sur une tablette du banc dont on connaît le profil de partition. Le script lit uniquement la partition de journal et redémarre la tablette. Effectuer l’opération avec le banc à l’arrêt. Conserver l’image et les journaux hors du dépôt.

## Préparer le profil et le port

1. Depuis le [guide Arduino](../../README.md#8-firmware-des-tab5), relever le port USB utilisé au téléversement et le schéma de partition du firmware **déjà installé**. Utiliser le même cœur et les mêmes options de carte. Compiler avec les journaux détaillés de l’IDE et récupérer le fichier `partitions.csv` du répertoire de compilation. On peut aussi le conserver avec `arduino-cli compile --fqbn m5stack:esp32:m5stack_tab5 --build-path <dossier-compilation> <dossier-du-sketch>` pour le profil par défaut testé.
2. Ouvrir `partitions.csv` et vérifier la ligne `spiffs, data, spiffs, …`. Le profil par défaut du cœur M5Stack 3.3.9 a donné l’adresse `0xc90000` et la taille `0x360000`. Le script lit les valeurs du fichier fourni. Si le profil réellement installé est inconnu, consulter le journal depuis l’écran jusqu’à ce que le profil puisse être confirmé.
3. Fermer le moniteur série Arduino et brancher le port USB de programmation de la TAB5. Noter le nom du port COM de la tablette à lire.

## Récupérer et vérifier le CSV

Depuis la racine du dépôt sous PowerShell, renseigner le chemin et le port relevés. `COM7` est un exemple.

```powershell
$partitions = Read-Host "Chemin du partitions.csv du firmware installé"
$port = Read-Host "Port de programmation de la TAB5 (ex. COM7)"
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Lire_Journal_TAB5.ps1 -PartitionsCsv $partitions -Port $port
```

Le script utilise par défaut les versions `esptool 5.3.0` et `mklittlefs 4.0.2-db0513a` livrées avec l’installation Arduino testée. Indiquer `-Esptool` et `-Mklittlefs` avec leurs chemins complets si le répertoire Arduino diffère. Pour un port occupé, fermer les applications série. En cas d’échec de connexion, vérifier le port et le mode de téléchargement de la carte. Si LittleFS ne se lit pas, comparer le profil de partition et le fichier de compilation avant de remettre la tablette en service. [Commandes esptool pour ESP32-P4](https://documentation.espressif.com/projects/esptool/en/latest/esp32p4/esptool/basic-commands.html)

Le script affiche les chemins vers `prod-st1.csv` ou `maint-m1.csv` et, s’il existe, le fichier de rotation `*.old.csv`. Ouvrir le fichier dans un éditeur texte pour consulter les événements et les champs. Pour vérifier son intégrité, passer le chemin affiché et saisir la clé HMAC du firmware qui a produit ces lignes.

```powershell
$csv = Read-Host "Chemin du journal CSV extrait"
python firmware/tools/verify_logger.py --ask-key $csv
$LASTEXITCODE
```

Un code `0` signifie que les lignes ont été validées. Consigner le nombre de lignes, la date de l’essai et les événements retenus pour la preuve. Si la clé a changé, vérifier les lignes de chaque période avec la clé correspondante. Conserver les clés à part et communiquer seulement les preuves expurgées.

## Contrôle PC sans tablette

Depuis la racine du dépôt, ces commandes créent une image LittleFS avec le journal d’exemple, l’extraient avec le script livré et vérifient le CSV. Le répertoire temporaire est unique. Adapter le chemin de `mklittlefs.exe` si nécessaire.

```powershell
$outil = "$env:LOCALAPPDATA\Arduino15\packages\m5stack\tools\mklittlefs\4.0.2-db0513a\mklittlefs.exe"
$test = Join-Path $env:TEMP ('cplab-image-' + [guid]::NewGuid().ToString('N'))
$source = New-Item -ItemType Directory -Path (Join-Path $test 'source') -Force
Copy-Item firmware/exemples_csv/prod-st1_exemple_hmac.csv (Join-Path $source.FullName 'prod-st1.csv')
$partitions = Join-Path $test 'partitions.csv'
'spiffs,data,spiffs,0xc90000,0x360000,' | Set-Content -Encoding Ascii $partitions
$image = Join-Path $test 'littlefs.bin'
& $outil -b 4096 -p 256 -s 3538944 -c $source.FullName $image
if ($LASTEXITCODE -ne 0) { throw "Création de l’image de test en échec." }

$sortie = Join-Path $test 'extraction'
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Lire_Journal_TAB5.ps1 -PartitionsCsv $partitions -Image $image -DossierSortie $sortie -Mklittlefs $outil
if ($LASTEXITCODE -ne 0) { throw "Extraction de l’image de test en échec." }
python firmware/tools/verify_logger.py (Join-Path $sortie 'littlefs\prod-st1.csv')
$LASTEXITCODE
```

Résultat observé sur PC avec l’image fictive : quatre lignes valides et code `0`. La lecture USB et la validation avec la clé de la tablette sont les étapes à exécuter sur le banc.
