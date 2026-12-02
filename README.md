# CPLab 400 — Suivi de production & maintenance : sécurisation et base de données

Projet **SNPI5 + AR4** basé sur [invethic/WirelessIoT-LAB2](https://github.com/invethic/WirelessIoT-LAB2) (suivi de production et de maintenance d'une ligne Festo CP Lab 400 avec des M5Stack Tab5, un broker Mosquitto, Node-RED et un site web de supervision).

**Notre mission :** améliorer le projet sur deux axes :

1. **Cybersécurité** — le projet d'origine faisait passer tout le MQTT en clair et en anonyme (voir les captures Wireshark d'origine dans [`docs/wireshark-origine`](docs/wireshark-origine), et les nôtres après sécurisation dans [`docs/wireshark-securise`](docs/wireshark-securise)).
2. **Base de données** — historiser les messages MQTT dans une base SQLite et les consulter depuis la supervision web via une API protégée.

```
  Tab5 PRODUCTION ──┐          ┌──────────────── SERVEUR (Windows) ────────────────┐
  CPLab_ProdStation │  Wi-Fi   │  Mosquitto 2.1                                    │
                    ├─────────►│   :8883  MQTTS (TLS) ── login + ACL  (Tab5 v2.2)  │
  Tab5 MAINTENANCE  │  MQTTS   │   :1883  MQTT TCP (Node-RED local)                │
                    │          │   :9001  WebSocket       ── login + ACL           │
  CPLab_Maint ──────┘  :8883   │   :9443  WebSocket TLS   ── login + ACL           │
                               │        │ MQTT                                     │
                               │        ▼                                          │
                               │  Node-RED 5  (HTTPS :1880)                        │
                               │   ├─ Dashboard 2.0  /dashboard                    │
                               │   ├─ Datalogger ──► SQLite C:\Festo\Data\Festo.db │
                               │   ├─ Sync Tab5 ───► cplab_sync\*.ndjson + ACK     │
                               │   └─ API GET /api/festo/historique (auth, scrypt) │
                               └──────▲───────────────▲────────────────▲───────────┘
                                      │ wss:// 9443   │ HTTPS 1880     │ HTTPS 1880
                                      │ (temps réel)  │ /dashboard     │ /api/festo/historique
                               ┌──────┴───────────────┴────────────────┴───────────┐
                               │           PC DE SUPERVISION (navigateur)          │
                               │  Supervision web (web/) : production, maintenance,│
                               │  appareils, onglet Historique SQL (admin)         │
                               │  + accès à la page Node-RED (dashboard / éditeur) │
                               └───────────────────────────────────────────────────┘
```

- **Serveur** : héberge Mosquitto et Node-RED (et la base SQLite). C'est la seule machine à laquelle les Tab5 se connectent (`BROKER_HOST` = IP du serveur).
- **PC de supervision** : machine séparée, simple navigateur. Il ouvre la supervision web (connectée au broker en `wss://<ip-serveur>:9443`), lit l'historique via l'API Node-RED, et peut ouvrir directement la page Node-RED `https://<ip-serveur>:1880/dashboard`.

## Contenu du dépôt

| Dossier | Contenu |
|---|---|
| [`firmware/`](firmware) | Les 2 firmwares des Tab5, **version 2.1 (fonctions v2.2)** : `CPLab_ProdStation` (production) et `CPLab_Maint` (maintenance). Ils sont accompagnés de leur [`README_FR.md`](firmware/README_FR.md), de `DOCUMENTATION/` (contrat de synchronisation, protocole de test, câblage, matrice), de `SECURITE_MQTT/` (exemples de conf et d'ACL en 8883), de `tools/verify_logger.py` (vérification HMAC des journaux), de `exemples_csv/` et de `Test_Capteur_Vibration`. |
| [`broker/`](broker) | `mosquitto.conf` sécurisé (3 listeners), `acl`, modèle de certificat `certs/server.ext.example`. `mosquitto.original.conf` = version d'origine pour comparaison. |
| [`nodered/`](nodered) | `flows.json` (nos flows), `settings.js` (HTTPS + middleware d'auth), `api-auth.js`, `set-api-password.js`, `package.json` (nœuds à installer). `cplab_flows.original.json` = flows d'origine. |
| [`database/`](database) | `schema.sql` (table `mesures`) et `requetes_utiles.sql`. |
| [`web/supervision-https/`](web/supervision-https) | Supervision servie en HTTPS (`serve-https.js`, port 8443), connexion forcée en `wss://` sur 9443. |
| [`web/supervision-historique/`](web/supervision-historique) | **Page principale** (`supervision_festo_historique_admin`) : supervision + onglet **Historique SQL** réservé à admin (graphiques, tableau, export CSV). |
| [`scripts/`](scripts) | `generate-certs.sh` (CA + certificat serveur), `create-mqtt-users.ps1` (comptes Mosquitto), **`Lancer_CPLab.bat` / `Arreter_CPLab.bat`** (démarre ou arrête Mosquitto, Node-RED et le site HTTPS en un double-clic). |
| [`docs/wireshark-origine/`](docs/wireshark-origine) | Captures du projet d'origine (invethic) : MQTT en clair, CONNECT et PUBLISH lisibles. |
| [`docs/wireshark-securise/`](docs/wireshark-securise) | Nos captures du 02/12/2026 : avant/après 1883 → 8883, trafic réel des 2 Tab5 en MQTTS, API en HTTPS (`.pcapng` + images). |
| [`docs/demo-securite-mqtt/`](docs/demo-securite-mqtt) | Démo en 3 essais pour l'oral : TLS accepté (et refusé avec une autre CA), connexion anonyme refusée, publication bloquée par l'ACL. |

## Ce que nous avons ajouté

### Cybersécurité

| Problème dans le projet d'origine | Notre amélioration | Où |
|---|---|---|
| Broker 100 % anonyme | Comptes `admin`, `cplab`, `maintenance` (mots de passe hachés par `mosquitto_passwd`) sur les listeners WebSocket | `broker/mosquitto.conf` |
| Tout client peut tout publier | ACL par rôle : `admin` lecture/écriture `cplab/#` ; `maintenance` en lecture + écriture limitée à `cplab/maint/+/ack` et `cplab/maint/+/plan/set` | `broker/acl` |
| Supervision web en clair (`ws://`) | Listener **wss:// 9443** en TLS 1.2 avec une CA locale ; page servie en HTTPS (8443) qui refuse le `ws://` | `broker/`, `web/supervision-https/` |
| Interface Node-RED en HTTP | Node-RED en **HTTPS** + `requireHttps: true` | `nodered/settings.js` |
| — | API historique protégée : **auth HTTP Basic**, mots de passe stockés en **hash scrypt** (jamais en clair), comparaison à temps constant, **anti brute force** (5 échecs → blocage 60 s par IP), CORS restreint, méthode GET uniquement | `nodered/api-auth.js`, `set-api-password.js` |
| — | Interface web à **rôles** (admin / production / maintenance) : onglets et actions filtrés selon le compte | `web/*/index.html` |
| — | API en lecture seule, requête SQL **préparée** et `limit` borné à 1..500 (pas d'injection SQL) | flow « APi Historique SQL » |
| Tab5 en MQTT clair sur 1883 | **MQTTS (TLS) sur 8883** via `WiFiClientSecure`, avec validation par le certificat de la CA (`ROOT_CA_CERT`) | `firmware/*/config.h`, `secrets.h` |
| Actions locales sans contrôle | **PIN technicien / administrateur** pour chaque action sensible (apprentissage, seuils, clôture d'alerte, RAZ compteur, simulation, IP broker), blocage de 60 s après 5 échecs (conservé en NVS), effacement des PIN en RAM | `cplab_security.h` |
| `reboot` distant sans contrôle | Le reboot exige le PIN admin ou un jeton secret ; une tentative non autorisée déclenche `SECURITY_ALERT` | `.ino` |
| Aucune trace sur la tablette | **Journal local signé HMAC-SHA256** (LittleFS, sans microSD), rotation, file *store-and-forward* avec quarantaine (Dead-Letter Queue) après 5 envois sans ACK | `cplab_logger.h`, `tools/verify_logger.py` |
| — | Synchronisation TAB5 → Node-RED fiable : dédoublonnage par `event_id`, persistance sur disque **avant** l'ACK (`cplab/cmd/<dev>/sync_ack`), contrôle de cohérence `device`/topic | flow « CPLab Sync » |

### Base de données (SQLite)

- Flow **Datalogger Festo** : abonné à `cplab/#`, garde uniquement `cplab/prod/*` et `cplab/maint/*`, et insère chaque message dans la table `mesures` de `C:\Festo\Data\Festo.db` (requête préparée).
- Flow **APi Historique SQL** : `GET /api/festo/historique?limit=N` renvoie les N dernières mesures en JSON (lecture seule).
- Onglet **Historique SQL** de la supervision : compteurs, graphique des `count` de production, graphique de l'`activity` maintenance, tableau, filtre par équipement, export CSV.

Schéma :

```sql
CREATE TABLE mesures (
    id          INTEGER PRIMARY KEY AUTOINCREMENT,
    date_heure  TEXT NOT NULL,   -- ISO 8601 UTC
    equipement  TEXT NOT NULL,   -- 'production' | 'maintenance'
    topic_mqtt  TEXT NOT NULL,
    donnees     TEXT NOT NULL    -- payload JSON brut
);
```

## Installation

Deux machines : le **serveur** (étapes 1 à 3) et le **PC de supervision** (étape 4). Les Tab5 sont flashées à l'étape 5.

Versions utilisées : Windows 11, **Mosquitto 2.1.2**, **Node.js 24**, **Node-RED 5.0.7**, OpenSSL (fourni avec Git for Windows), Arduino IDE 2.

Sur le serveur, clonez le dépôt dans `D:\CPLab400-Cyber-BDD` (sinon adaptez les chemins dans `broker/mosquitto.conf`).

### 1. Certificats TLS (serveur)

```bash
# Git Bash, à la racine du dépôt
cp broker/certs/server.ext.example broker/certs/server.ext
# éditez server.ext : mettez le nom du serveur et son IP dans subjectAltName
bash scripts/generate-certs.sh
```

Le script crée `ca.crt`/`ca.key`, `server.crt`/`server.key` dans `broker/certs/` et copie le certificat dans `%USERPROFILE%\.node-red\certs\` (`cert.pem`, `privkey.pem`) pour Node-RED.
Importez ensuite `broker/certs/ca.crt` dans les **Autorités de certification racines de confiance** (`certmgr.msc`) du PC de supervision, sinon le navigateur refusera le `wss://`.

### 2. Mosquitto (serveur)

1. Installez Mosquitto (https://mosquitto.org/download/).
2. Créez les comptes : `.\scripts\create-mqtt-users.ps1` (PowerShell) → génère `broker/passwd`.
3. Copiez `broker/mosquitto.conf`, `broker/acl` et `broker/passwd` dans `C:\Program Files\mosquitto\`, vérifiez les chemins `cafile/certfile/keyfile`, puis redémarrez le service **Mosquitto Broker** (ou en test : `mosquitto -c mosquitto.conf -v`).
4. Ouvrez les ports dans le pare-feu Windows du serveur. Ouvrez PowerShell **en administrateur** et lancez :
   ```powershell
   netsh advfirewall firewall add rule name="CPLab - MQTT et supervision" dir=in action=allow protocol=TCP localport=1883,8883,9001,9443,1880,8443 profile=any
   ```
   C'est indispensable : sur un réseau classé « Public » (partage de connexion d'un téléphone), la règle par programme créée par Windows pour `mosquitto.exe` ne suffisait pas. Les Tab5 envoyaient leurs demandes de connexion sans jamais recevoir de réponse (vérifié avec Wireshark).

Test rapide :

```powershell
mosquitto_sub -h localhost -p 1883 -t "cplab/#" -v
```

### 3. Node-RED (serveur)

```powershell
npm install -g --unsafe-perm node-red
cd $env:USERPROFILE\.node-red          # créé au premier lancement de node-red
# copier dans ce dossier : flows.json, settings.js, api-auth.js, set-api-password.js, package.json
npm install                              # @flowfuse/node-red-dashboard, node-red-node-sqlite, node-red-dashboard
node set-api-password.js admin           # même mot de passe que le compte MQTT admin
mkdir C:\Festo\Data                      # dossier de la base SQLite et des fichiers de sync
node-red
```

- Sur le serveur — éditeur : `https://localhost:1880` — Dashboard : `https://localhost:1880/dashboard`
- Dans le flow **Datalogger Festo**, cliquez sur l'inject **« Créer table mesures »** une fois (ou `sqlite3 C:\Festo\Data\Festo.db < database/schema.sql`).
- Le chemin des fichiers de sync est la variable d'environnement `CPLAB_SYNC_DIR` de l'onglet **CPLab Sync** (`C:/Festo/Data/cplab_sync` par défaut).
- Test de l'API : `curl -k -u admin https://localhost:1880/api/festo/historique?limit=5`

### 4. PC de supervision

Copiez le dossier `web/` et `broker/certs/ca.crt` sur le PC de supervision, puis importez `ca.crt` (voir l'étape 1).

**Page principale : `web/supervision-historique/index.html`** (c'est `supervision_festo_historique_admin` du projet). Ouvrez-la par **double-clic** (`file://`) : c'est la seule origine acceptée par l'API historique (CORS `null` dans `api-auth.js`).

1. Ouvrez d'abord `https://<ip-serveur>:1880/dashboard` et acceptez le certificat de Node-RED. Sans ça, l'onglet Historique SQL ne peut pas joindre l'API.
2. Dans la page, broker `ws://<ip-serveur>:9001` (ou `wss://<ip-serveur>:9443` si `ca.crt` est importé), puis un compte `admin`, `cplab` ou `maintenance`.
3. Avec `admin`, l'onglet **Historique SQL** utilise l'adresse `https://<ip-serveur>:1880/api/festo/historique`.

`web/supervision-https/` est une variante servie en HTTPS (`node serve-https.js`, port 8443) qui impose `wss://`. Elle n'a pas l'onglet Historique SQL.

### 5. Firmware des Tab5 (production et maintenance)

Le détail complet se trouve dans [`firmware/README_FR.md`](firmware/README_FR.md).

1. Arduino IDE → carte **M5Tab5** (core m5stack esp32 3.2.2 ou plus), **profil de partition contenant `spiffs`** (journal LittleFS). Bibliothèques : M5Unified ≥ 0.2.23, M5GFX ≥ 0.2.30, PubSubClient, ArduinoJson 7.
2. Dans chaque dossier, copiez `secrets.example.h` en **`secrets.h`** (exclu de Git). Remplissez le Wi-Fi, le compte MQTT, `TECH_PIN` / `ADMIN_PIN` (deux codes différents), `LOG_HMAC_KEY` et `REMOTE_ACTION_TOKEN`, puis collez le contenu de `broker/certs/ca.crt` dans `ROOT_CA_CERT`.
3. Dans `config.h` : `BROKER_HOST` (IP du serveur), `USE_TLS 1` (port 8883), puis le numéro de station ou de machine.
4. `cplab_common.h`, `cplab_logger.h` et `cplab_security.h` existent en double, un exemplaire par dossier. Si vous en modifiez un, reportez la modification dans l'autre.
5. `firmware/Test_Capteur_Vibration` : petit sketch pour valider seul le câblage du capteur de vibration.
6. Pour vérifier un journal récupéré sur une tablette : `python firmware/tools/verify_logger.py <fichier.csv>`.
   Démo d'inviolabilité : `firmware/exemples_csv/prod-st1_demo_modifie.csv` est un journal volontairement modifié. L'outil le rejette (« HMAC-SHA256 invalide » à la ligne 4), alors que `prod-st1_exemple_hmac.csv` passe.

Sans la ligne physique : onglet **CPLab Simulator** de Node-RED → « Start simulation ».

### Lancement rapide (serveur Windows)

Après l'installation, `scripts\Lancer_CPLab.bat` démarre Mosquitto (avec `broker\mosquitto.conf`) et Node-RED, chacun dans sa fenêtre. Il ouvre ensuite le dashboard et la page principale `web\supervision-historique\index.html`. Si Mosquitto n'est pas dans `C:\Program Files\mosquitto`, modifiez la variable `MOSQ` en haut du fichier. Le service Windows « mosquitto » doit être arrêté. `scripts\Arreter_CPLab.bat` arrête tout.

## Topics MQTT

Identiques au projet d'origine (voir le [README d'origine](https://github.com/invethic/WirelessIoT-LAB2#mqtt-topic-map-topic_root--cplab)), plus :

| Topic | Sens | Rôle |
|---|---|---|
| `cplab/sync/<devId>/event` | Tab5 → Node-RED | événement horodaté `{event_id, device, seq, event, state, …, hmac}` |
| `cplab/cmd/<devId>/sync_ack` | Node-RED → Tab5 | accusé de réception `{event_id}` après écriture disque |
| `cplab/status/nodered` | Node-RED (birth/LWT) | `online` / `offline` |

## Limites connues / pistes

- Le listener **1883 reste anonyme et en clair** pour Node-RED, qui tourne en local sur le serveur. À durcir avec `listener 1883 127.0.0.1` ou avec un compte dédié (`nodered-supervisor` dans `firmware/SECURITE_MQTT/acl.example`).
- Firmware 2.2.0 validé en MQTTS sur les deux Tab5 le 02/12/2026 (voir `docs/wireshark-securise`). La recette complète reste à finir avec `firmware/DOCUMENTATION/PROTOCOLE_TEST.md`.
- La signature HMAC des événements `cplab/sync/…` n'est pas encore vérifiée côté Node-RED : elle est seulement stockée dans le `.ndjson`.
- Les Tab5 utilisent encore le compte partagé `cplab`. L'ACL d'exemple prévoit un compte par tablette (`tab5-prod-st1`, `tab5-maint-m1`).
- `/api/festo/historique` n'a qu'un compte (`admin`) ; l'auth Basic n'est sûre qu'en HTTPS (d'où `requireHttps`).
- La base n'a pas de purge automatique (requête fournie dans `database/requetes_utiles.sql`).

## Dépannage : les Tab5 ont le Wi-Fi mais pas MQTT

1. **IP du broker :** un partage de connexion change de plage d'adresses à chaque activation. L'IP saisie sur la tablette (écran IP, PIN admin) passe avant `BROKER_HOST` : reflasher ne suffit pas.
2. **Certificat :** l'IP du serveur doit figurer dans le `subjectAltName` de `server.crt`. Sinon, régénérez-le avec la même CA : rien ne change côté tablettes.
3. **Pare-feu :** lancez `tshark -i <Wi-Fi> -f "tcp port 8883"`. Si les SYN des tablettes arrivent sans réponse du PC, c'est le pare-feu : ajoutez la règle de l'étape 2.4.

## Secrets (non versionnés)

Volontairement exclus via `.gitignore` : `broker/passwd`, clés/certificats (`*.key`, `*.crt`, `*.pem`), `nodered/api-users.json`, `flows_cred.json`, la base `*.db` et les journaux `*.ndjson`. Côté firmware, seuls les `secrets.example.h` sont versionnés : les `secrets.h` (Wi-Fi, MQTT, PIN, clé HMAC, jeton) sont exclus.

## Crédits

Projet de base : [invethic/WirelessIoT-LAB2](https://github.com/invethic/WirelessIoT-LAB2). Améliorations cybersécurité et base de données : équipes SNPI5 + AR4.
