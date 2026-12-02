# Lit la partition de journal du banc ou ouvre une image LittleFS deja disponible.
[CmdletBinding(DefaultParameterSetName = 'Tablette')]
param(
    [Parameter(Mandatory = $true)]
    [string]$PartitionsCsv,

    [Parameter(Mandatory = $true, ParameterSetName = 'Tablette')]
    [ValidatePattern('^COM[0-9]+$')]
    [string]$Port,

    [Parameter(Mandatory = $true, ParameterSetName = 'Image')]
    [string]$Image,

    [string]$DossierSortie = (Join-Path $env:TEMP ('cplab-journal-' + [guid]::NewGuid().ToString('N'))),
    [string]$Esptool = "$env:LOCALAPPDATA\Arduino15\packages\m5stack\tools\esptool_py\5.3.0\esptool.exe",
    [string]$Mklittlefs = "$env:LOCALAPPDATA\Arduino15\packages\m5stack\tools\mklittlefs\4.0.2-db0513a\mklittlefs.exe"
)

$ErrorActionPreference = 'Stop'
$row = @(Get-Content -LiteralPath $PartitionsCsv | Where-Object { $_ -match '^\s*spiffs\s*,' })
if ($row.Count -ne 1) { throw 'La table doit contenir exactement une partition nommee spiffs.' }
$fields = $row[0].Split(',')
if ($fields.Count -lt 5 -or $fields[1].Trim() -ne 'data') {
    throw 'La partition spiffs doit etre une partition de donnees.'
}
$offset = $fields[3].Trim()
$size = $fields[4].Trim()
$number = '^(0x[0-9a-f]+|[0-9]+)$'
if ($offset -notmatch $number -or $size -notmatch $number -or [int]$offset -le 0 -or [int]$size -le 0) {
    throw 'Adresse ou taille absente ou invalide dans partitions.csv.'
}
$bytes = [int]$size

$unpack = Get-Item -LiteralPath $Mklittlefs
if ($PSCmdlet.ParameterSetName -eq 'Tablette') {
    $serial = Get-Item -LiteralPath $Esptool
}
$destination = New-Item -ItemType Directory -Path $DossierSortie
if ($PSCmdlet.ParameterSetName -eq 'Tablette') {
    $Image = Join-Path $destination.FullName 'littlefs.bin'
    & $serial.FullName --chip esp32p4 --port $Port --baud 115200 --after hard-reset read-flash $offset $size $Image
    if ($LASTEXITCODE -ne 0) { throw "Lecture ESP32-P4 en echec (code $LASTEXITCODE)." }
}
$dump = Get-Item -LiteralPath $Image
if ($dump.Length -ne $bytes) { throw "Taille de l'image inattendue : $($dump.Length) octets, $bytes attendus." }
$csvDir = New-Item -ItemType Directory -Path (Join-Path $destination.FullName 'littlefs')
Push-Location -LiteralPath $destination.FullName
try {
    & $unpack.FullName -b 4096 -p 256 -s $bytes -u $csvDir.Name $dump.FullName
    if ($LASTEXITCODE -ne 0) { throw "Extraction LittleFS en echec (code $LASTEXITCODE)." }
} finally {
    Pop-Location
}

$csv = @(Get-ChildItem -LiteralPath $csvDir.FullName -Filter '*.csv' -File)
if (-not $csv.Count) { throw "Aucun journal CSV trouve dans $($csvDir.FullName)." }
$csv | Select-Object Name, FullName
