# Sécurité MQTT et Architecture de Confiance TAB5 v2.2

Cette version 2.2 apporte des améliorations majeures de sécurité au projet :

1. **Chiffrement du transport (MQTTS / TLS port 8883)** : fini le port 1883 en clair.
2. **Authentification des commandes distantes critiques** : le reboot distant exige désormais un PIN Administrateur ou un jeton secret.
3. **Inviolabilité des journaux locaux par HMAC-SHA256** : protection cryptographique contre toute falsification des logs.
4. **Résilience de la synchronisation différée (Dead-Letter Queue)** : protection contre le blocage tête de ligne si un ACK n'arrive jamais.

---

## 1. Mise en place de Mosquitto en TLS (port 8883)

### A. Génération des certificats avec OpenSSL (sur le PC Broker)

```bash
# 1. Créer une autorité de certification (CA racine)
openssl req -new -x509 -days 3650 -extensions v3_ca -keyout ca.key -out ca.crt -subj "/CN=CPLab-RootCA"

# 2. Créer la clé privée du broker Mosquitto et la demande de signature (CSR)
openssl genrsa -out server.key 2048
openssl req -new -out server.csr -key server.key -subj "/CN=10.59.98.65"

# 3. Signer le certificat du broker avec la CA racine
openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial -out server.crt -days 3650
```

Placer `ca.crt`, `server.crt` et `server.key` dans le dossier de configuration Mosquitto (ex: `C:/mosquitto/certs/`).

### B. Configuration de `mosquitto.conf`

Copier `mosquitto.conf.example` vers votre fichier de configuration Mosquitto.

### C. Injection du certificat côté tablettes

* **Mode production (recommandé)** : Ouvrir `secrets.h` de chaque sketch et coller le texte de `ca.crt` dans la macro `ROOT_CA_CERT`.
* **Mode banc d'essai/TP rapide** : Si `ROOT_CA_CERT` est laissé vide `""`, la tablette active automatiquement `WiFiClientSecure::setInsecure()` : les trames réseau sont intégralement chiffrées en TLSv1.2/1.3, évitant l'écoute passive sur le Wi-Fi.

---

## 2. Authentification des commandes distantes (Reboot)

Auparavant, la réception de `{"cmd":"reboot"}` sur `cplab/cmd/<devId>/action` redémarrait immédiatement l'appareil sans contrôle.

Désormais, le firmware applique une vérification stricte :
* Via PIN Administrateur : `{"cmd":"reboot", "pin":"<ADMIN_PIN>"}`
* Via Jeton secret : `{"cmd":"reboot", "token":"<REMOTE_ACTION_TOKEN>"}`

Toute tentative sans informations d'authentification valides est refusée, et un événement de sécurité `SECURITY_ALERT` (`UNAUTH_REBOOT`) est consigné dans le journal d'audit local et transmis au superviseur.

---

## 3. Intégrité des logs par HMAC-SHA256

Chaque ligne de journal CSV est désormais signée à l'aide d'un code d'authentification de message HMAC-SHA256 (64 caractères hexadécimaux) calculé avec l'accélérateur matériel mbedTLS de l'ESP32.

Pour vérifier l'intégrité et la continuité séquentielle :
```bash
python tools/verify_logger.py exemples_csv/prod-st1_exemple_hmac.csv
```
Optionnellement avec une clé secrète personnalisée :
```bash
python tools/verify_logger.py mon_journal.csv --key "MaCleSecrete123"
```

Le script vérifie automatiquement :
1. La signature cryptographique HMAC-SHA256 (ou le CRC32 historique si ancien fichier).
2. L'absence de rupture dans la séquence `seq` (détection d'entrées supprimées ou injectées).
3. La cohérence temporelle chronologique.

---

## 4. Résolution du blocage tête de ligne (Dead-Letter Queue)

Si un événement transmis sur `cplab/sync/<devId>/event` ne reçoit jamais d'ACK (Node-RED arrêté ou payload rejeté), le firmware réessaie 5 fois (environ 30 secondes).

Au-delà, pour ne pas paralyser la synchronisation des événements suivants, l'événement non acquitté est déplacé dans la file d'attente morte (DLQ : `/<deviceId>.dlq.ndjson`) et consigné sous l'événement d'audit `SYNC_DLQ` (`RETRY_EXCEEDED`). La file principale se débloque immédiatement.
