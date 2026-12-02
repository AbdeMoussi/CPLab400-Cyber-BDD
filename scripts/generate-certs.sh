#!/usr/bin/env bash
# Genere une autorite de certification locale + le certificat serveur
# utilises par Mosquitto (wss:// 9443), la supervision HTTPS (8443) et Node-RED (1880).
#
# Usage (Git Bash sous Windows, ou Linux) depuis la racine du depot :
#   cp broker/certs/server.ext.example broker/certs/server.ext   # puis mettre VOTRE nom de PC / IP
#   bash scripts/generate-certs.sh
set -euo pipefail
# Git Bash convertit "/CN=..." en chemin Windows : on desactive cette conversion
export MSYS_NO_PATHCONV=1
cd "$(dirname "$0")/../broker/certs"
[ -f server.ext ] || { echo "Creez d'abord broker/certs/server.ext (voir server.ext.example)"; exit 1; }

# 1. Conserver la CA deja installee sur les tablettes et les PC.
if [[ ! -e ca.key && ! -e ca.crt ]]; then
    openssl genrsa -out ca.key 4096
    openssl req -x509 -new -key ca.key -sha256 -days 3650 -subj "/CN=CPLab Local CA" -out ca.crt
elif [[ ! -f ca.key || ! -f ca.crt ]]; then
    echo 'CA incomplete : restaurez ca.key et ca.crt avant de continuer.' >&2
    exit 1
fi

# 2. Certificat serveur signe par la CA (~27 mois, limite acceptee par les navigateurs)
if [[ ! -f server.key ]]; then
    openssl genrsa -out server.key 2048
fi
openssl req -new -key server.key -subj "/CN=${CERT_CN:-$(hostname)}" -out server.csr
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial \
        -days 825 -sha256 -extfile server.ext -out server.crt
rm -f server.csr

# 3. Copie pour Node-RED (settings.js lit ~/.node-red/certs/privkey.pem et cert.pem)
NR="${NODE_RED_DIR:-$HOME/.node-red}"
mkdir -p "$NR/certs"
cp server.key "$NR/certs/privkey.pem"
cp server.crt "$NR/certs/cert.pem"

echo
echo "OK. Importez broker/certs/ca.crt dans les 'Autorites de certification racines de confiance'"
echo "de chaque PC/navigateur client (certmgr.msc sous Windows) pour eviter les alertes."
openssl x509 -in server.crt -noout -subject -ext subjectAltName
