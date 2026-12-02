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
                    │          │   :9001  WebSocket local ── login + ACL           │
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

**Pour reconstruire le banc, suivez [Refaire le TP de A à Z](#refaire-le-tp-de-a-à-z). Pour les essais TAB5, ouvrez le [protocole de recette](firmware/DOCUMENTATION/PROTOCOLE_TEST.md).**

## Contenu du dépôt

| Dossier | Contenu |
|---|---|
| [`firmware/`](firmware) | Les 2 firmwares des Tab5, **version 2.2** : `CPLab_ProdStation` (production) et `CPLab_Maint` (maintenance). Ils sont accompagnés de leur [`README_FR.md`](firmware/README_FR.md), de `DOCUMENTATION/` (contrat de synchronisation, protocole de test, câblage, matrice), de `SECURITE_MQTT/` (exemples de conf et d'ACL en 8883), de `tools/verify_logger.py` (vérification HMAC des journaux), de `exemples_csv/` et de `Test_Capteur_Vibration`. |
| [`broker/`](broker) | `mosquitto.conf` (4 listeners, dont 2 locaux), `acl`, modèle de certificat `certs/server.ext.example`. `mosquitto.original.conf` = version d'origine pour comparaison. |
| [`nodered/`](nodered) | `flows.json` (nos flows), `settings.js` (HTTPS + middleware d'auth), `api-auth.js`, `set-api-password.js`, `package.json` (nœuds à installer). `cplab_flows.original.json` = flows d'origine. |
| [`database/`](database) | `schema.sql` (table `mesures`) et `requetes_utiles.sql`. |
| [`web/supervision-https/`](web/supervision-https) | Supervision servie en HTTPS (`serve-https.js`, port 8443), connexion forcée en `wss://` sur 9443. |
| [`web/supervision-historique/`](web/supervision-historique) | **Page principale** (`supervision_festo_historique_admin`) : supervision + onglet **Historique SQL** réservé à admin (graphiques, tableau, export CSV). |
| [`scripts/`](scripts) | `generate-certs.sh` (CA + certificat serveur), `create-mqtt-users.ps1` (comptes Mosquitto), **`Lancer_CPLab.bat`** (démarre Mosquitto et Node-RED et ouvre la supervision). |
| [`docs/wireshark-origine/`](docs/wireshark-origine) | Captures du projet d'origine (invethic) : MQTT en clair, CONNECT et PUBLISH lisibles. |
| [`docs/wireshark-securise/`](docs/wireshark-securise) | Nos captures du 02/12/2026 : avant/après 1883 → 8883, trafic réel des 2 Tab5 en MQTTS, API en HTTPS (`.pcapng` + images). |
| [`docs/demo-securite-mqtt/`](docs/demo-securite-mqtt) | Démo en 3 essais pour l'oral : TLS accepté (et refusé avec une autre CA), connexion anonyme refusée, publication bloquée par l'ACL. |

## Ce que nous avons ajouté

### Cybersécurité

| Problème dans le projet d'origine | Notre amélioration | Où |
|---|---|---|
| Broker 100 % anonyme | Comptes de supervision et comptes propres aux TAB5, avec mots de passe hachés par `mosquitto_passwd` | `broker/mosquitto.conf` |
| Tout client peut tout publier | ACL par rôle et par tablette. La supervision admin peut administrer les topics ; chaque TAB5 écrit uniquement ses propres messages | `broker/acl` |
| Supervision web en clair (`ws://`) | Listener **wss:// 9443** en TLS 1.2 avec une CA locale ; page servie en HTTPS (8443) qui refuse le `ws://` | `broker/`, `web/supervision-https/` |
| Interface Node-RED en HTTP | Node-RED en **HTTPS** + accès à l’éditeur protégé par `adminAuth` | `nodered/settings.js` |
| — | API historique protégée : **auth HTTP Basic**, mots de passe stockés en **hash scrypt** (jamais en clair), comparaison à temps constant, **anti brute force** (5 échecs → blocage 60 s par IP), CORS restreint, méthode GET uniquement | `nodered/api-auth.js`, `set-api-password.js` |
| — | Interface web à **rôles** (admin / production / maintenance) : onglets et actions filtrés selon le compte | `web/*/index.html` |
| — | API en lecture seule, requête SQL **préparée** et `limit` borné à 1..500 (pas d'injection SQL) | flow « APi Historique SQL » |
| Tab5 en MQTT clair sur 1883 | **MQTTS (TLS) sur 8883** via `WiFiClientSecure`, avec validation par le certificat de la CA (`ROOT_CA_CERT`) | `firmware/*/config.h`, `secrets.h` |
| Actions locales sans contrôle | **PIN technicien / administrateur** pour chaque action sensible (apprentissage, seuils, clôture d'alerte, RAZ compteur, simulation, IP broker), blocage de 60 s après 5 échecs (conservé en NVS), effacement des PIN en RAM | `cplab_security.h` |
| `reboot` distant sans contrôle | Le reboot exige le PIN admin ou un jeton secret ; une tentative non autorisée déclenche `SECURITY_ALERT` | `.ino` |
| Aucune trace sur la tablette | **Journal local signé HMAC-SHA256** (LittleFS, sans microSD), rotation, file *store-and-forward* avec quarantaine (Dead-Letter Queue) après l’envoi initial et 5 renvois sans ACK | `cplab_logger.h`, `tools/verify_logger.py` |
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

## Refaire le TP de A à Z

Ce guide part d'un PC vierge et va jusqu'à la démonstration. Faites les étapes dans l'ordre : chacune se termine par une vérification. Ne passez pas à la suivante tant que celle-ci ne donne pas le résultat attendu.

| Étape | Où | Résultat |
|---|---|---|
| [0. Matériel et logiciels](#0-matériel-et-logiciels) | — | tout est installé |
| [1. Récupérer le dépôt](#1-récupérer-le-dépôt) | serveur | dossier `CPLab400-Cyber-BDD` |
| [2. Réseau et IP du serveur](#2-réseau-et-ip-du-serveur) | serveur | IP du serveur notée |
| [3. Certificats TLS](#3-certificats-tls) | serveur | CA + certificat serveur |
| [4. Mosquitto](#4-mosquitto) | serveur | broker sur 1883, 8883, 9001, 9443 |
| [5. Pare-feu Windows](#5-pare-feu-windows) | serveur | ports joignables depuis le Wi-Fi |
| [6. Node-RED](#6-node-red) | serveur | Node-RED en HTTPS, flows chargés |
| [7. Base de données SQLite](#7-base-de-données-sqlite) | serveur | table `mesures` + API protégée |
| [8. Firmware des Tab5](#8-firmware-des-tab5) | PC avec Arduino IDE | 2 Tab5 en MQTTS |
| [9. PC de supervision](#9-pc-de-supervision) | PC de supervision | page web connectée |
| [10. Recette : vérifier la sécurité](#10-recette--vérifier-la-sécurité) | les deux | chaque protection prouvée |
| [11. Chaque séance / jour de la démo](#11-chaque-séance--jour-de-la-démo) | serveur | tout relancé en 2 minutes |

### 0. Matériel et logiciels

**Matériel**

- 2 **M5Stack Tab5** et leurs câbles USB-C : une pour la production (`CPLab_ProdStation`, capteur à effet Hall), une pour la maintenance (`CPLab_Maint`, capteur de vibration). Le câblage est décrit dans [`firmware/DOCUMENTATION/CABLAGE_CAPTEURS.md`](firmware/DOCUMENTATION/CABLAGE_CAPTEURS.md).
- 1 **PC serveur** sous Windows 10/11 : il héberge Mosquitto, Node-RED et la base.
- 1 **PC de supervision** avec un navigateur. Pour un premier essai, le serveur peut jouer les deux rôles.
- 1 **réseau Wi-Fi 2,4 GHz** commun aux Tab5 et au serveur. Nous avons utilisé le partage de connexion d’un téléphone. Pour la validation des certificats, prévoir un accès NTP depuis les TAB5 si leur heure système est incorrecte.

**Logiciels (sur le serveur)**

| Logiciel | Version testée | Sert à |
|---|---|---|
| [Git for Windows](https://git-scm.com/download/win) | 2.x | cloner le dépôt ; fournit **Git Bash** et **OpenSSL** |
| [Mosquitto](https://mosquitto.org/download/) | 2.1.2 (64 bits), dans `C:\Program Files\mosquitto` | broker MQTT |
| [Node.js](https://nodejs.org/) | 24 LTS | Node-RED |
| Node-RED | 5.0.7 (installé à l'étape 6) | flows, datalogger, API |
| [Arduino IDE](https://www.arduino.cc/en/software) | 2.x | flasher les Tab5 (peut être sur un autre PC) |
| [Python](https://www.python.org/downloads/) | 3.10 ou plus | vérifier les journaux signés des Tab5 |
| [Wireshark](https://www.wireshark.org/download.html) | 4.x (facultatif) | captures avant/après chiffrement |
| [DB Browser for SQLite](https://sqlitebrowser.org/) ou `sqlite3` | facultatif | ouvrir la base |

### 1. Récupérer le dépôt

```powershell
git clone https://github.com/AbdeMoussi/CPLab400-Cyber-BDD.git
cd CPLab400-Cyber-BDD
```

Si le dépôt est privé, utilisez un compte GitHub invité. Démarrez Mosquitto depuis le dossier `broker` pour que ses chemins relatifs soient résolus.

### 2. Réseau et IP du serveur

1. Connectez le serveur au Wi-Fi qui sera utilisé par les Tab5.
2. Dans PowerShell : `ipconfig`. Notez l'**adresse IPv4** de la carte Wi-Fi, par exemple `10.75.244.65`. Dans la suite, on l'appelle **`<IP-serveur>`**.
3. Notez aussi le nom du PC (`hostname`).

Cette IP apparaît dans le certificat (étape 3), dans le firmware (étape 8) et dans la page de supervision (étape 9). Un partage de connexion de téléphone change de plage d'adresses à chaque activation : vérifiez-la au début de chaque séance (étape 11).

### 3. Certificats TLS

Dans **Git Bash**, à la racine du dépôt :

```bash
cp broker/certs/server.ext.example broker/certs/server.ext
notepad broker/certs/server.ext
```

Dans `server.ext`, mettez votre nom de PC et l'IP du serveur dans `subjectAltName`. Vous pouvez ajouter plusieurs IP (par exemple celles des différents partages de connexion) :

```
subjectAltName=DNS:localhost,DNS:<NOM-DU-PC>,IP:127.0.0.1,IP:<IP-serveur>
```

Puis :

```bash
bash scripts/generate-certs.sh
```

Le script crée dans `broker/certs/` :

- `ca.crt` / `ca.key` : l'autorité de certification « CPLab Local CA ». **`ca.key` ne doit jamais sortir du serveur.**
- `server.crt` / `server.key` : le certificat du broker et de Node-RED, signé par cette CA.

Il copie aussi le certificat dans `%USERPROFILE%\.node-red\certs\` (`cert.pem`, `privkey.pem`), où Node-RED le lit.

**Vérification :** la dernière ligne affichée liste `subjectAltName` avec votre IP.

Le script réutilise la CA existante pour signer le certificat serveur. Conservez `ca.crt` et `ca.key` ensemble si vous réinstallez le banc. Une nouvelle CA doit être distribuée aux PC et aux TAB5.

### 4. Mosquitto

1. Installez Mosquitto dans `C:\Program Files\mosquitto` (chemin par défaut).
2. L'installeur crée un **service Windows** « Mosquitto Broker » qui démarre avec une configuration vide. Arrêtez-le et passez-le en manuel, dans PowerShell **administrateur** :
   ```powershell
   Stop-Service mosquitto
   Set-Service mosquitto -StartupType Manual
   ```
   Le lanceur `Lancer_CPLab.bat` refuse de démarrer tant que ce service tourne.
3. Créez les comptes MQTT (PowerShell, à la racine du dépôt) :
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\scripts\create-mqtt-users.ps1
   ```
   Le script demande un mot de passe pour chacun des 5 comptes et écrit leurs hash dans `broker/passwd`. Notez ces mots de passe dans un gestionnaire, pas dans le dépôt.

   | Compte | Utilisé par | Droits (fichier [`broker/acl`](broker/acl)) |
   |---|---|---|
   | `admin` | supervision (profil admin) et API historique | lecture et écriture sur `cplab/#` |
   | `cplab` | supervision Production | lecture de `cplab/#`, écriture de l’ordre de fabrication |
   | `tab5-prod-st1` | TAB5 Production | écrit ses compteurs, états, heartbeats et événements de synchronisation ; lit ses commandes et les données de production nécessaires |
   | `tab5-maint-m1` | TAB5 Maintenance | écrit ses états, heartbeats, acquittements et événements de synchronisation ; lit ses commandes et statistiques |
   | `maintenance` | supervision (profil maintenance), démo ACL | lecture `cplab/#` ; écriture seulement sur `cplab/maint/+/ack` et `cplab/maint/+/plan/set` |

   Pour reprendre une installation existante, ajoutez les deux comptes TAB5 et reflashez chaque tablette avec son propre compte. Les tablettes configurées avec l’ancien compte partagé peuvent se connecter, mais leurs publications sont refusées par la nouvelle ACL. Renouvelez toute clé HMAC ou tout jeton repris d’un ancien modèle.

4. Premier démarrage, à la main, pour voir les erreurs :
   ```powershell
   cd broker
   & "C:\Program Files\mosquitto\mosquitto.exe" -c mosquitto.conf -v
   ```

**Vérification :** la console affiche `Opening ipv4 listen socket on port 1883`, puis la même chose pour `8883`, `9001` et `9443`, sans erreur. Une erreur `Unable to load ... .crt` signale un mauvais chemin dans `mosquitto.conf`. Dans une deuxième fenêtre :

```powershell
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -p 1883 -t "cplab/#" -v
```

La commande doit rester en attente, sans erreur. Laissez Mosquitto tourner pour la suite.

### 5. Pare-feu Windows

Dans PowerShell **administrateur** :

```powershell
netsh advfirewall firewall add rule name="CPLab - MQTT et supervision" dir=in action=allow protocol=TCP localport=8883,9443,1880 profile=any remoteip=LocalSubnet
```

Autorisez ces ports sur le réseau de TP, y compris si Windows le classe « Public ». Les ports 1883 et 9001 écoutent uniquement sur le serveur. Ajoutez 8443 à la règle si vous servez la variante Web HTTPS sur le réseau.

### 6. Node-RED

Revenez à la racine du dépôt dans PowerShell, puis exécutez :

```powershell
npm install -g --unsafe-perm node-red@5.0.7
$NR = "$env:USERPROFILE\.node-red"
New-Item -ItemType Directory -Force $NR, C:\Festo\Data\cplab_sync | Out-Null
Copy-Item nodered\flows.json, nodered\settings.js, nodered\api-auth.js, nodered\set-api-password.js, nodered\package.json $NR
cd $NR
npm install                      # @flowfuse/node-red-dashboard, node-red-dashboard, node-red-node-sqlite
node set-api-password.js admin   # mot de passe de l'API : le même que le compte MQTT admin
node-red admin hash-pw           # saisissez le mot de passe propre à l'éditeur Node-RED
$editorHash = Read-Host "Collez le hash bcrypt affiché juste au-dessus"
Set-Content -LiteralPath editor-password.hash -Value $editorHash -Encoding Ascii
node-red
```

- `settings.js` active le **HTTPS** avec les certificats de l'étape 3 (`%USERPROFILE%\.node-red\certs\`) et branche `api-auth.js` devant les routes HTTP.
- `set-api-password.js` enregistre le hash scrypt de l’API dans `api-users.json`. L’éditeur utilise le hash bcrypt local dans `editor-password.hash`. Enregistrez ce fichier sous ce nom exact, sans extension `.txt`.
- `C:\Festo\Data` reçoit la base SQLite. `C:\Festo\Data\cplab_sync` reçoit les événements synchronisés. Si Windows refuse ce dossier, choisissez un dossier accessible et adaptez le chemin du nœud SQLite et la variable `CPLAB_SYNC_DIR` de l’onglet **CPLab Sync**, puis déployez.

**Vérification :**

- Ouvrez `https://localhost:1880` et connectez-vous comme `admin` avec le mot de passe de l’éditeur. Pour valider le certificat, importez la CA comme à l’étape 9.
- Les onglets sont : CPLab Production, CPLab Maintenance, CPLab Supervision, CPLab Simulator, CPLab Sync, Datalogger Festo, APi Historique SQL.
- Les nœuds MQTT affichent **« connected »** en vert : Node-RED est relié à Mosquitto sur `127.0.0.1:1883`.
- `https://localhost:1880/dashboard` ouvre le dashboard.

### 7. Base de données SQLite

1. Dans l'onglet **Datalogger Festo**, cliquez sur le bouton de l'inject **« Créer table mesures »**, puis sur **« Vérifier Table »**.
   Depuis la racine du dépôt, l’équivalent PowerShell est `Get-Content -Raw database/schema.sql | sqlite3 C:\Festo\Data\Festo.db`.
2. Pour avoir des données sans les tablettes : onglet **CPLab Simulator** → « Start simulation ».

**Vérification (depuis la racine du dépôt) :**

```powershell
sqlite3 C:\Festo\Data\Festo.db "SELECT COUNT(*) FROM mesures;"     # augmente quand des messages arrivent
curl.exe --cacert broker/certs/ca.crt "https://localhost:1880/api/festo/historique?limit=5"           # sans compte : 401
curl.exe --cacert broker/certs/ca.crt -u admin "https://localhost:1880/api/festo/historique?limit=5"  # avec compte : JSON des 5 dernières mesures
```

Sous PowerShell, écrivez bien `curl.exe` : `curl` seul est un alias d'une autre commande. D'autres requêtes utiles sont dans [`database/requetes_utiles.sql`](database/requetes_utiles.sql).

### 8. Firmware des Tab5

Le détail du firmware est dans [`firmware/README_FR.md`](firmware/README_FR.md).

**Préparer Arduino IDE (une seule fois)**

1. *Fichier → Préférences → URL de gestionnaire de cartes supplémentaires* : `https://static-cdn.m5stack.com/resource/arduino/package_m5stack_index.json`
2. *Gestionnaire de cartes* : installez **M5Stack ESP32 3.3.9**, la version utilisée pour la compilation de référence.
3. *Gestionnaire de bibliothèques* : **M5Unified**, **M5GFX**, **PubSubClient**, **ArduinoJson**. Pour reproduire la compilation réussie, reprendre les [versions testées](firmware/README_FR.md#3-matériel-et-environnement).

**Pour chaque tablette** (`firmware/CPLab_ProdStation` puis `firmware/CPLab_Maint`) :

1. Ouvrez le `.ino` du dossier.
2. Copiez `secrets.example.h` en **`secrets.h`**, dans le même dossier. Ce fichier est exclu de Git. Remplissez-le :

   | Constante | Valeur |
   |---|---|
   | `WIFI_SSID`, `WIFI_PASS` | le Wi-Fi de l'étape 2 |
   | `MQTT_USER`, `MQTT_PASS` | `tab5-prod-st1` pour Production, `tab5-maint-m1` pour Maintenance, et leurs mots de passe de l’étape 4 |
   | `TECH_PIN`, `ADMIN_PIN` | deux codes différents, de 4 à 8 chiffres |
   | `LOG_HMAC_KEY` | clé HMAC propre à la tablette. Générez-la avec `openssl rand -hex 32` et conservez-la pour `verify_logger.py --ask-key` |
   | `REMOTE_ACTION_TOKEN` | laisser vide pour désactiver le jeton, ou générer un secret distinct avec `openssl rand -hex 32` |
   | `ROOT_CA_CERT` | le contenu de **`broker/certs/ca.crt`** (la CA, pas `server.crt`), au format ci-dessous |

   Format attendu pour `ROOT_CA_CERT` : une ligne du PEM par chaîne C. La dernière chaîne termine la macro sans barre oblique inverse. Pour le générer automatiquement, lancez dans Git Bash : `sed -e 's/\r$//' -e 's/.*/"&\\n" \\/' -e '$ s/ \\$//' broker/certs/ca.crt`.

   ```c
   #define ROOT_CA_CERT \
   "-----BEGIN CERTIFICATE-----\n" \
   "MIIFFzCCAv+gAwIBAgIU...\n" \
   "...\n" \
   "-----END CERTIFICATE-----\n"
   ```

3. Dans `config.h` : `BROKER_HOST` = `<IP-serveur>` et `USE_TLS 1` (port 8883). Réglez aussi `STATION_NUM` (production) ou `MACHINE_NUM` (maintenance).
4. *Outils* : carte **M5Tab5**, schéma de partition **avec `spiffs`** (celui par défaut, utilisé pour le journal LittleFS), puis le port COM de la tablette. Téléversez.
5. Au démarrage, la tablette se connecte au Wi-Fi, puis au broker en MQTTS.

Les fichiers `cplab_common.h`, `cplab_logger.h` et `cplab_security.h` existent en deux exemplaires, un par dossier. Si vous en modifiez un, reportez la modification dans l'autre.

**Vérification (sur le serveur) :**

```powershell
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -p 1883 -t "cplab/status/#" -t "cplab/hb/#" -v
```

Le résultat attendu est `cplab/status/prod-st1 online`, `cplab/status/maint-m1 online`, puis un heartbeat toutes les 10 s contenant `"tls":true`. Si les tablettes ont le Wi-Fi mais pas MQTT, voir [Dépannage](#dépannage--les-tab5-ont-le-wi-fi-mais-pas-mqtt).

> L'IP du broker se change aussi depuis la tablette (écran IP, PIN admin). Elle est alors mémorisée et **passe avant `BROKER_HOST`** : si l'IP du serveur change, changez-la sur la tablette, il est inutile de reflasher.

`firmware/Test_Capteur_Vibration` est un petit sketch pour tester seul le câblage du capteur de vibration.

### 9. PC de supervision

1. Copiez sur ce PC le dossier `web/` et le fichier `broker/certs/ca.crt` (**jamais `ca.key`**).
2. Importez `ca.crt` : double-clic → *Installer le certificat* → *Ordinateur local* → *Autorités de certification racines de confiance*. Redémarrez le navigateur.
3. Ouvrez `https://<IP-serveur>:1880/dashboard`. Il doit s'ouvrir sans alerte. Sans cette étape, l'onglet Historique SQL ne peut pas joindre l'API.
4. Ouvrez la **page principale `web/supervision-historique/index.html` par double-clic** (`file://`). C'est `supervision_festo_historique_admin`. Le mode `file://` est la seule origine acceptée par l'API (CORS `null` dans `api-auth.js`).
5. Dans la page, broker `wss://<IP-serveur>:9443`, puis connectez-vous avec un compte MQTT :
   - `admin` : tous les onglets, dont **Historique SQL** (API `https://<IP-serveur>:1880/api/festo/historique`) ;
   - `cplab` : vue production ;
   - `maintenance` : vue maintenance.

**Vérification :** les tablettes apparaissent en ligne, les compteurs bougent, et l'onglet Historique SQL affiche le tableau, les graphiques et l'export CSV.

`web/supervision-https/` est une variante servie en HTTPS (`node serve-https.js`, port 8443) qui impose `wss://`. Elle n'a pas l'onglet Historique SQL.

### 10. Recette : vérifier la sécurité

Chaque ligne prouve une protection. Les résultats que nous avons obtenus le 02/12/2026 sont dans [`docs/wireshark-securise`](docs/wireshark-securise).

| Ce qu'on prouve | Comment | Résultat attendu |
|---|---|---|
| Tab5 chiffrées | heartbeat (étape 8) | `"tls":true` |
| Trafic illisible | Wireshark sur la carte Wi-Fi, filtre `tcp.port == 8883` | négociation TLS puis données applicatives chiffrées, sans topic ni mot de passe lisible ; comparez avec la capture de référence en clair |
| Broker authentifié par la CA, client par son compte, droits par l'ACL | [`docs/demo-securite-mqtt`](docs/demo-securite-mqtt) (`Lancer_Demo.bat`, depuis le PC serveur par défaut) | 1 : `CONNACK (0)` ; 1b (autre CA) : `certificate verify failed` ; 2 (sans compte) : `Not authorized` ; 3 (`maintenance` hors ACL) : `PUBACK RC:135` |
| API protégée | `curl.exe` de l'étape 7 | 401 sans compte, JSON avec. Bloquée 60 s après 5 mauvais mots de passe |
| Historisation | `SELECT COUNT(*) FROM mesures` | le nombre augmente avec l'activité |
| Intégrité du journal CSV | `python firmware/tools/verify_logger.py firmware/exemples_csv/prod-st1_exemple_hmac.csv` puis `.../prod-st1_demo_modifie.csv` | le premier passe ; le second est rejeté : « HMAC-SHA256 invalide » à la ligne 4 |
| PIN, blocage, reboot distant refusé, clôture d'alerte | voir [Sécurités mises en place côté TAB5](S%C3%A9curit%C3%A9s%20mises%20en%20place%20c%C3%B4t%C3%A9%20TAB5.md) | faux PIN refusé ; 60 s de blocage après 5 essais ; `SECURITY_ALERT` / `UNAUTH_REBOOT` dans le journal |
| Continuité hors ligne | arrêtez Mosquitto, faites passer 2 ou 3 pièces devant le capteur Hall, puis relancez Mosquitto | le compteur de la Tab5 avance pendant la coupure ; au retour, les événements arrivent sur `cplab/sync/prod-st1/event`, chacun suivi d'un `sync_ack`, et `pending_sync_bytes` revient à 0. Les lignes sont dans `C:\Festo\Data\cplab_sync\` |

Le [protocole complet](firmware/DOCUMENTATION/PROTOCOLE_TEST.md) donne les étapes et les traces à relever pour chaque essai TAB5. La [fiche de résultats](firmware/DOCUMENTATION/FICHE_RESULTATS.md) fournit des exemples fictifs, et la [procédure LittleFS](firmware/DOCUMENTATION/EXTRACTION_JOURNAL_TAB5.md) explique comment récupérer un journal réel.

### 11. Chaque séance / jour de la démo

1. Activez le partage de connexion, puis connectez le serveur et les Tab5.
2. `ipconfig` : l'IP du serveur a-t-elle changé ?
   - **Non** : passez au point 3.
   - **Oui** : ajoutez la nouvelle IP dans `broker/certs/server.ext`, arrêtez les services CPLab et relancez `bash scripts/generate-certs.sh` depuis la racine du dépôt. Le script réutilise la CA existante. Sur chaque TAB5, saisissez la nouvelle IP dans l’écran IP (PIN admin) et mettez à jour l’adresse dans la supervision.
3. Double-cliquez sur **`scripts\Lancer_CPLab.bat`**. Il démarre Mosquitto (avec `broker\mosquitto.conf`) et Node-RED dans leurs fenêtres, affiche les IP du PC, puis ouvre le dashboard et la page principale. Si Mosquitto est installé dans un autre dossier, adaptez le chemin de l’étape 4, l’option `-MosquittoDir` et la variable `MOSQ` du lanceur.
4. Vérifiez que les deux tablettes sont « online » (étape 8).
5. En fin de séance, arrêter Node-RED puis Mosquitto avec **Ctrl+C** dans leurs fenêtres pour terminer les écritures.

## Topics MQTT

Identiques au projet d'origine (voir le [README d'origine](https://github.com/invethic/WirelessIoT-LAB2#mqtt-topic-map-topic_root--cplab)), plus :

| Topic | Sens | Rôle |
|---|---|---|
| `cplab/sync/<devId>/event` | Tab5 → Node-RED | événement horodaté `{event_id, device, seq, event, state, …, hmac}` |
| `cplab/cmd/<devId>/sync_ack` | Node-RED → Tab5 | accusé de réception `{event_id}` après écriture disque |
| `cplab/status/nodered` | Node-RED (birth/LWT) | `online` / `offline` |

## Limites connues / pistes

- Le listener **1883** est réservé à la boucle locale IPv4 pour Node-RED et les outils du serveur. L’accès à l’éditeur Node-RED est protégé séparément de l’API ; le dashboard reste destiné au réseau de TP.
- Firmware 2.2.0 validé en MQTTS sur les deux Tab5 le 02/12/2026 (voir `docs/wireshark-securise`). La recette complète reste à finir avec `firmware/DOCUMENTATION/PROTOCOLE_TEST.md`.
- La signature HMAC des événements `cplab/sync/…` n'est pas encore vérifiée côté Node-RED : elle est seulement stockée dans le `.ndjson`.
- Le récepteur de synchronisation conserve en cache les 5 000 derniers identifiants par appareil. Un arrêt brutal entre l’écriture et la sauvegarde du cache ou une reprise au-delà de cette fenêtre peut produire un doublon.
- `/api/festo/historique` n'a qu'un compte (`admin`) ; l'auth Basic n'est sûre qu'en HTTPS (d'où `requireHttps`).
- La base n'a pas de purge automatique (requête fournie dans `database/requetes_utiles.sql`).

## Dépannage : les Tab5 ont le Wi-Fi mais pas MQTT

1. **IP du broker :** un partage de connexion change de plage d'adresses à chaque activation. L'IP saisie sur la tablette (écran IP, PIN admin) passe avant `BROKER_HOST` : reflasher ne suffit pas.
2. **Certificat :** l'IP du serveur doit figurer dans le `subjectAltName` de `server.crt`. Sinon, régénérez-le avec la même CA : rien ne change côté tablettes.
3. **Pare-feu :** lancez `tshark -i <Wi-Fi> -f "tcp port 8883"`. Si les SYN des tablettes arrivent sans réponse du PC, vérifiez d’abord l’écoute sur 8883, puis la règle de l’[étape 5](#5-pare-feu-windows) et l’isolation éventuelle des clients Wi-Fi.

## Secrets (non versionnés)

Volontairement exclus via `.gitignore` : `broker/passwd`, clés/certificats (`*.key`, `*.crt`, `*.pem`), `nodered/api-users.json`, `editor-password.hash`, `flows_cred.json`, la base `*.db` et les journaux `*.ndjson`. Côté firmware, seuls les `secrets.example.h` sont versionnés : les `secrets.h` (Wi-Fi, MQTT, PIN, clé HMAC, jeton) sont exclus.

## Crédits

Projet de base : [invethic/WirelessIoT-LAB2](https://github.com/invethic/WirelessIoT-LAB2). Améliorations cybersécurité et base de données : équipes SNPI5 + AR4.
