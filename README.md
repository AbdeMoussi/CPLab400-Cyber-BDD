# CPLab 400 — Suivi de production & maintenance : sécurisation et base de données

Projet AR4 basé sur [invethic/WirelessIoT-LAB2](https://github.com/invethic/WirelessIoT-LAB2) (suivi de production et de maintenance d'une ligne Festo CP Lab 400 avec des M5Stack Tab5, un broker Mosquitto, Node-RED et un site web de supervision).

**Notre mission :** améliorer le projet sur deux axes :

1. **Cybersécurité** — le projet d'origine faisait passer tout le MQTT en clair et en anonyme (voir les captures Wireshark dans [`docs/wireshark`](docs/wireshark)).
2. **Base de données** — historiser les messages MQTT dans une base SQLite et les consulter depuis la supervision web via une API protégée.

```
                       ┌──────────────────────────── PC (Windows) ──────────────────────────────┐
 Tab5 production ─┐    │  Mosquitto 2.1                                                          │
 (st1..st3, color,├───►│   :1883  MQTT TCP (Tab5 + Node-RED)                                     │
  hmi)            │    │   :9001  WebSocket  ── login + ACL                                      │
 Tab5 maintenance ┘    │   :9443  WebSocket TLS (wss://) ── login + ACL          ◄──── Navigateur │
 (m1..m4)              │        │                                                 supervision     │
                       │        ▼                                                 HTTPS :8443     │
                       │  Node-RED 5 (HTTPS :1880)                                       │        │
                       │   ├─ Dashboard 2.0  /dashboard                                  │        │
                       │   ├─ Datalogger ──► SQLite  C:\Festo\Data\Festo.db              │        │
                       │   ├─ Sync TAB5 ───► C:\Festo\Data\cplab_sync\*.ndjson + ACK     │        │
                       │   └─ API GET /api/festo/historique  (auth Basic, scrypt) ◄──────┘        │
                       └─────────────────────────────────────────────────────────────────────────┘
```

## Contenu du dépôt

| Dossier | Contenu |
|---|---|
| [`firmware/`](firmware) | Sketchs Arduino des Tab5 (`CPLab_ProdStation`, `CPLab_ColorStation`, `CPLab_HMI`, `CPLab_Maint` + `Test_Capteur_Vibration`). `CPLab_ProdStation` et `CPLab_Maint` contiennent nos `config.h` (compte MQTT `cplab`). |
| [`broker/`](broker) | `mosquitto.conf` sécurisé (3 listeners), `acl`, modèle de certificat `certs/server.ext.example`. `mosquitto.original.conf` = version d'origine pour comparaison. |
| [`nodered/`](nodered) | `flows.json` (nos flows), `settings.js` (HTTPS + middleware d'auth), `api-auth.js`, `set-api-password.js`, `package.json` (nœuds à installer). `cplab_flows.original.json` = flows d'origine. |
| [`database/`](database) | `schema.sql` (table `mesures`) et `requetes_utiles.sql`. |
| [`web/supervision-https/`](web/supervision-https) | Supervision servie en HTTPS (`serve-https.js`, port 8443), connexion forcée en `wss://` sur 9443. |
| [`web/supervision-historique/`](web/supervision-historique) | Supervision avec l'onglet **Historique SQL** (réservé au rôle admin) : graphiques, tableau, export CSV. |
| [`scripts/`](scripts) | `generate-certs.sh` (CA + certificat serveur), `create-mqtt-users.ps1` (comptes Mosquitto). |
| [`docs/wireshark/`](docs/wireshark) | Captures montrant le MQTT en clair du projet d'origine (CONNECT et PUBLISH lisibles). |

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

## Installation (reproduire le projet sur un PC Windows)

Versions utilisées : Windows 11, **Mosquitto 2.1.2**, **Node.js 24**, **Node-RED 5.0.7**, OpenSSL (fourni avec Git for Windows), Arduino IDE 2.

Clonez le dépôt dans `D:\CPLab400-Cyber-BDD` (sinon adaptez les chemins dans `broker/mosquitto.conf`).

### 1. Certificats TLS

```bash
# Git Bash, à la racine du dépôt
cp broker/certs/server.ext.example broker/certs/server.ext
# éditez server.ext : mettez le nom de votre PC et son IP dans subjectAltName
bash scripts/generate-certs.sh
```

Le script crée `ca.crt`/`ca.key`, `server.crt`/`server.key` dans `broker/certs/` et copie le certificat dans `%USERPROFILE%\.node-red\certs\` (`cert.pem`, `privkey.pem`) pour Node-RED.
Importez ensuite `broker/certs/ca.crt` dans les **Autorités de certification racines de confiance** (`certmgr.msc`) de chaque PC client, sinon le navigateur refusera le `wss://`.

### 2. Mosquitto

1. Installez Mosquitto (https://mosquitto.org/download/).
2. Créez les comptes : `.\scripts\create-mqtt-users.ps1` (PowerShell) → génère `broker/passwd`.
3. Copiez `broker/mosquitto.conf`, `broker/acl` et `broker/passwd` dans `C:\Program Files\mosquitto\`, vérifiez les chemins `cafile/certfile/keyfile`, puis redémarrez le service **Mosquitto Broker** (ou en test : `mosquitto -c mosquitto.conf -v`).
4. Ouvrez les ports **1883, 9001, 9443** (et 1880, 8443) dans le pare-feu Windows.

Test rapide :

```powershell
mosquitto_sub -h localhost -p 1883 -t "cplab/#" -v
```

### 3. Node-RED

```powershell
npm install -g --unsafe-perm node-red
cd $env:USERPROFILE\.node-red          # créé au premier lancement de node-red
# copier dans ce dossier : flows.json, settings.js, api-auth.js, set-api-password.js, package.json
npm install                              # @flowfuse/node-red-dashboard, node-red-node-sqlite, node-red-dashboard
node set-api-password.js admin           # même mot de passe que le compte MQTT admin
mkdir C:\Festo\Data                      # dossier de la base SQLite et des fichiers de sync
node-red
```

- Éditeur : `https://localhost:1880` — Dashboard : `https://localhost:1880/dashboard`
- Dans le flow **Datalogger Festo**, cliquez sur l'inject **« Créer table mesures »** une fois (ou `sqlite3 C:\Festo\Data\Festo.db < database/schema.sql`).
- Le chemin des fichiers de sync est la variable d'environnement `CPLAB_SYNC_DIR` de l'onglet **CPLab Sync** (`C:/Festo/Data/cplab_sync` par défaut).
- Test de l'API : `curl -k -u admin https://localhost:1880/api/festo/historique?limit=5`

### 4. Supervision web

**Version HTTPS / wss (recommandée)**

```powershell
cd web\supervision-https
node serve-https.js        # → https://localhost:8443
```

Se connecter avec `wss://<ip-du-pc>:9443` et un compte `admin`, `cplab` ou `maintenance`.

**Version avec historique SQL** : ouvrir `web/supervision-historique/index.html` (double-clic), broker `ws://<ip-du-pc>:9001`, compte `admin`, puis onglet **Historique SQL** avec l'adresse `https://<ip-du-pc>:1880/api/festo/historique`. La page ouverte en `file://` a l'origine `null`, seule origine autorisée par le CORS de `api-auth.js`.

### 5. Firmware des Tab5

1. Arduino IDE → carte **M5Tab5** (core m5stack esp32 3.2.x), PSRAM activée. Bibliothèques : M5Unified, M5GFX, PubSubClient, ArduinoJson 7.
2. Dans chaque `config.h` : `WIFI_SSID`, `WIFI_PASS`, `BROKER_HOST` (IP du PC), `MQTT_USER`/`MQTT_PASS`, numéro de station/machine.
3. `cplab_common.h` est identique dans chaque dossier : modifiez la copie de `firmware/` puis recopiez-la.
4. `firmware/CPLab_Maint/Test_Capteur_Vibration` : petit sketch pour valider le câblage du capteur de vibration seul.

Sans la ligne physique : onglet **CPLab Simulator** de Node-RED → « Start simulation ».

## Topics MQTT

Identiques au projet d'origine (voir le [README d'origine](https://github.com/invethic/WirelessIoT-LAB2#mqtt-topic-map-topic_root--cplab)), plus :

| Topic | Sens | Rôle |
|---|---|---|
| `cplab/sync/<devId>/event` | Tab5 → Node-RED | événement horodaté `{event_id, device, seq, event, state, …, hmac}` |
| `cplab/cmd/<devId>/sync_ack` | Node-RED → Tab5 | accusé de réception `{event_id}` après écriture disque |
| `cplab/status/nodered` | Node-RED (birth/LWT) | `online` / `offline` |

## Limites connues / pistes

- Le listener **1883 reste anonyme et en clair** : les Tab5 (PubSubClient) ne font pas encore de TLS. Étape suivante : `allow_anonymous false` + `password_file` + `acl_file` sur 1883, puis `WiFiClientSecure` sur l'ESP32 (port 8883).
- Le firmware qui publie sur `cplab/sync/…` (avec `event_id` et `hmac`) n'est pas dans ce dépôt ; seul le côté Node-RED (réception, dédoublonnage, ACK) l'est. La vérification de la signature HMAC côté Node-RED reste à ajouter.
- `/api/festo/historique` n'a qu'un compte (`admin`) ; l'auth Basic n'est sûre qu'en HTTPS (d'où `requireHttps`).
- La base n'a pas de purge automatique (requête fournie dans `database/requetes_utiles.sql`).

## Secrets (non versionnés)

Volontairement exclus via `.gitignore` : `broker/passwd`, clés/certificats (`*.key`, `*.crt`, `*.pem`), `nodered/api-users.json`, `flows_cred.json`, la base `*.db` et les journaux `*.ndjson`. Les `config.h` contiennent des valeurs d'exemple (`VOTRE_SSID`, `CHANGE_ME`) à remplacer.

## Crédits

Projet de base : [invethic/WirelessIoT-LAB2](https://github.com/invethic/WirelessIoT-LAB2). Améliorations cybersécurité et base de données : équipe AR4.
