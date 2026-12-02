# CPLab — TAB5 Production & Maintenance v2.2

Firmware des deux terminaux M5Stack TAB5 : un terminal de comptage de production (capteur Hall) et un terminal de surveillance vibratoire (capteur vibration). Cette livraison porte sur le firmware des tablettes et la gestion locale des capteurs. Elle ne contient pas les flows Node-RED ni l'interface Web.

## 1. Ce qui est intégré

### Sécurité Réseau & Transport (v2.2)

- **MQTTS / TLS natif (port 8883)** via `WiFiClientSecure` : chiffrement complet de la liaison réseau sans passer par le port 1883 en clair.
- Le certificat CA racine (`ROOT_CA_CERT`) est requis en MQTTS pour vérifier l’identité du broker.
- **Protection des commandes distantes critiques** : la commande de redémarrage à distance (`reboot`) exige impérativement un PIN Administrateur ou un jeton secret (`REMOTE_ACTION_TOKEN`). Toute tentative non autorisée est rejetée et auditée.

### Stockage, Intégrité et Continuité (v2.2)

- Journaux locaux dans la Flash interne via LittleFS : aucune carte microSD n'est requise.
- Écriture indépendante de la connexion Wi-Fi/MQTT.
- **Intégrité cryptographique par HMAC-SHA256 (RFC 2104)** : remplace l'ancien CRC32 pour authentifier le contenu de chaque ligne à l’aide d’une clé secrète partagée.
- **Résolution du blocage tête de ligne (Dead-Letter Queue)** : après l’envoi initial et 5 renvois sans ACK, l'événement bloqué est transféré dans un fichier de quarantaine (`.dlq.ndjson`), débloquant instantanément la file de synchronisation.
- Compaction optimisée par tampon de transfert de 512 octets (supprime les gels de l'écran tactile).
- Un CSV local par terminal, avec horodatage UTC (NTP puis RTC), temps depuis démarrage, numéro de démarrage, séquence, identifiant d'événement et signature HMAC-SHA256.
- Rotation du journal local : fichier courant et fichier précédent.
- File d'attente NDJSON des événements à transmettre avec protocole "Store-and-Forward".
- Le curseur de confirmation est persisté par lots de dix pour limiter les écritures NVS. Le récepteur doit dédupliquer avec `event_id`.
- Le firmware ne formate la partition LittleFS qu'au premier montage si le système de fichiers n'existe pas. Si le montage échoue après initialisation, il ne reformate pas automatiquement les données.

### Sécurité locale

- Pas de verrouillage automatique de la session : l'écran reste consultable par l'opérateur.
- PIN demandé au moment de chaque action sensible, sans session ouverte durablement.
- **Zéroïsation sécurisée de la mémoire RAM** : les codes PIN saisis sont effacés de la mémoire après utilisation.
- Niveau opérateur : consultation, journal local en lecture seule, prise en compte d'une alerte.
- Niveau technicien : apprentissage de référence, réglage local des seuils vibratoires, clôture d'une alerte résolue, remise à zéro du compteur de production.
- Niveau administrateur : ouverture du menu Administration, actions du mode démonstration et modification de l'adresse IP du broker.
- Cinq PIN incorrects déclenchent un blocage local de 60 secondes, conservé en mémoire non volatile ; un redémarrage pendant le blocage ne le contourne pas.
- Les PIN doivent être distincts et configurés dans chaque `secrets.h`.

Cette protection est un contrôle d'accès local pour le prototype, pas une frontière inviolable contre un attaquant qui dispose d'un accès physique ou peut extraire le firmware. Les identifiants et ACL du broker contrôlent l’accès aux topics MQTT. Le redémarrage distant exige de plus le PIN administrateur ou le jeton dédié.

### Maintenance et démonstration

- `Prendre en compte` : enregistre que l'opérateur a vu l'alerte. Cela ne signifie pas que la panne est réparée.
- `Clôturer alerte` : nécessite le PIN technicien, une condition d'anomalie disparue (y compris vérification de la mesure courante), un acquittement préalable et une stabilisation initiale du capteur après démarrage.
- `Seuils` : menu technicien protégé par PIN ; le seuil bas se règle par pas de 0,5 et le seuil haut par pas de 1, avec validation `seuil haut > seuil bas`.
- `Apprentissage` : dix secondes d'échantillons, uniquement lorsque la machine est en état RUN réel et qu'aucune simulation n'est active. Les anciens seuils sont conservés si le calcul est invalide ou si la machine quitte l'état RUN.
- `Administration` sur la tablette Maintenance : menu protégé par PIN administrateur. Les simulations de panne ou d'arrêt durent 20 secondes et chaque action redemande le PIN administrateur.
- Le menu affiche clairement `MODE DEMONSTRATION`. Les mesures et événements simulés sont identifiés `SIMULATION_*`; l'acquisition physique continue en parallèle. Le champ `sim` / `demo_mode` est publié dans l'état maintenance.
- Les commandes MQTT `learn`, `thresholds`, `sim_fault`, `sim_stop` et `sim_end` sont refusées côté tablette : l'apprentissage et les réglages de seuils doivent passer par l'interface locale avec PIN technicien ; les simulations demandent un PIN administrateur. L'adresse IP du broker est également protégée par PIN administrateur.

### Interface et diagnostics

- Indicateur `FLASH` : état du stockage interne.
- Écran `Journal local` : derniers événements depuis le démarrage, espace libre et volume en attente de synchronisation.
- Diagnostics administrateur sur la tablette Production.

## 2. Arborescence

- `CPLab_ProdStation/` : firmware complet de la TAB5 Production.
- `CPLab_Maint/` : firmware complet de la TAB5 Maintenance.
- `DOCUMENTATION/` : matrice fonctionnelle, protocole de recette, contrat de synchronisation différée et brochage des capteurs.
- `SECURITE_MQTT/` : exemple d'ACL Mosquitto mis à jour pour la synchronisation.
- `exemples_csv/` : exemples de journaux fictifs.
- `tools/verify_logger.py` : vérification HMAC-SHA256, CRC32 historique et séquences CSV.

Les deux dossiers contiennent leurs propres copies de `cplab_common.h`, `cplab_logger.h` et `cplab_security.h`. Ne pas modifier une seule copie sans répercuter le changement dans l'autre.

## 3. Matériel et environnement

- Deux terminaux M5Stack TAB5 (ESP32-P4 + coprocesseur Wi-Fi ESP32-C6).
- Tab5 Production : capteur Hall sur GPIO 53, selon le câblage actuel du projet.
- Tab5 Maintenance : capteur vibration numérique sur GPIO 53 ; l'entrée analogique reste désactivée (`VIB_AO_PIN -1`) tant qu'elle n'est pas câblée.
- Le détail des signaux, polarités et précautions électriques est dans `DOCUMENTATION/CABLAGE_CAPTEURS.md`.
- Pas de microSD obligatoire. Le slot microSD de la TAB5 reste disponible, mais cette version utilise la Flash interne.
- Arduino IDE avec le package de cartes M5Stack/ESP32 compatible TAB5 (version 3.2.2 ou ultérieure recommandée).
- Carte sélectionnée : `M5Tab5`.
- Configuration compilée pour les deux TAB5 avec Arduino CLI 1.5.1, cœur M5Stack ESP32 3.3.9, M5Unified 0.2.25, M5GFX 0.2.32, PubSubClient 2.8 et ArduinoJson 7.4.3.
- LittleFS et mbedTLS sont fournis par le cœur ESP32 ; aucune bibliothèque LittleFS externe n'est à ajouter.

### Partition Flash

La TAB5 dispose de 16 Mo de Flash et 32 Mo de PSRAM, mais la PSRAM est volatile et ne convient pas au journal persistant. Le profil Arduino `M5Tab5` par défaut doit conserver la partition de données libellée `spiffs` (profil annoncé comme deux applications OTA d'environ 6,5 Mo et 3,6 Mo de données). Le firmware monte cette partition avec LittleFS en utilisant le label `spiffs`.

Ne pas sélectionner un profil de partition sans système de fichiers `spiffs`. En cas de doute, vérifier dans Arduino IDE les options de partition proposées pour `M5Tab5` et choisir le profil par défaut avec SPIFFS. La capacité utilisable réelle sera inférieure à 3,6 Mo à cause des métadonnées et du formatage.

La Flash n'est pas un espace illimité :
- le journal conserve le fichier courant et le précédent, d'environ 520 Ko chacun au maximum ;
- la file d'attente peut atteindre environ 2,2 Mo ;
- les échantillons périodiques de vibration cessent d'être ajoutés à la file lorsque celle-ci dépasse environ 1,65 Mo ;
- les événements critiques peuvent encore être mis en attente jusqu'à la limite de la file ;
- si la file est pleine, le nombre d'événements non mis en file est visible dans le journal local et le heartbeat. La durée hors réseau dépend donc du volume d'événements.

## 4. Configuration avant téléversement

Pour chaque sketch (`CPLab_ProdStation` et `CPLab_Maint`) :

1. Ouvrir le dossier du sketch et copier `secrets.example.h` vers `secrets.h` si nécessaire.
2. Renseigner `WIFI_SSID`, `WIFI_PASS`, `MQTT_USER` et `MQTT_PASS`.
3. Définir `TECH_PIN` et `ADMIN_PIN` avec deux codes numériques différents de 4 à 8 chiffres. Ne pas utiliser `0000`. Le placeholder `A_MODIFIER` désactive volontairement les actions protégées.
4. Configurer `BROKER_HOST` dans `config.h` avec l’IP du serveur. Mettre la CA du broker dans `ROOT_CA_CERT`, définir une clé `LOG_HMAC_KEY` propre à la tablette et laisser `REMOTE_ACTION_TOKEN` vide si le jeton n’est pas utilisé.
5. Vérifier `MACHINE_NUM`, `STATION_NUM` et les broches de capteurs.
6. Ne jamais partager `secrets.h` ni le pousser sur Git.

Les deux terminaux doivent utiliser des identifiants MQTT distincts : `tab5-prod-st1` et `tab5-maint-m1` dans les exemples.

## 5. Compilation et téléversement

Pour la TAB5 Production :

1. Ouvrir `CPLab_ProdStation/CPLab_ProdStation.ino` dans Arduino IDE.
2. Choisir `M5Tab5`, le profil de partition avec système de fichiers `spiffs` et le port série correspondant.
3. Compiler puis téléverser.

Pour la TAB5 Maintenance, répéter avec `CPLab_Maint/CPLab_Maint.ino`.

Après le premier démarrage, la partition interne vierge est initialisée pour LittleFS. Les journaux sont créés automatiquement :
- `/prod-st1.csv` et `/prod-st1.pending.ndjson` ;
- `/maint-m1.csv` et `/maint-m1.pending.ndjson`.

En cas d'erreur de montage après initialisation, le firmware ne formate pas automatiquement la partition : il réessaie périodiquement et garde les données intactes. Vérifier le profil de partition avant de réinstaller.

## 6. Synchronisation différée

Le firmware TAB5 traite les ACK. Le flow **CPLab Sync** est fourni dans [`nodered/flows.json`](../nodered/flows.json).

- La production publie les événements en attente sur `cplab/sync/prod-st1/event`.
- La maintenance publie sur `cplab/sync/maint-m1/event`.
- Après persistance et déduplication d'un événement, Node-RED doit publier `{"event_id":"..."}` sur `cplab/cmd/<deviceId>/sync_ack`.
- Le serveur doit dédupliquer chaque événement via `event_id`, car la livraison est au moins une fois.
- Après l’envoi initial et cinq renvois sans ACK, l’événement est placé en quarantaine si la Flash permet l’écriture.

Le contrat complet et la structure du payload sont dans `DOCUMENTATION/CONTRAT_SYNCHRONISATION_MQTT.md`. L'ACL exemple inclut les permissions nécessaires.

## 7. Événements principaux

### Production

`BOOT`, `PIECE`, `COUNT_RESET`, `COUNT_SET`, `PRODUCTION_STATE`, `ORDER_UPDATE`, transitions Wi-Fi/MQTT, `AUTH_SUCCESS`, `AUTH_FAILURE`, `SYNC_ACK`.

### Maintenance

`BOOT`, `VIBRATION_SAMPLE` (toutes les 30 secondes), `MACHINE_STATE`, `ALERT_RAISED`, `ALERT_ACK`, `ALERT_CONDITION_CLEARED`, `ALERT_CLOSED`, `LEARNING_START`, `LEARNING_COMPLETE`, `LEARNING_REJECTED`, `SIMULATION_START`, `SIMULATION_SAMPLE`, `SIMULATION_END`, `THRESHOLDS_CHANGED`, événements d'authentification et de synchronisation.

### Format CSV

`timestamp_utc;uptime_ms;boot;seq;event_id;device;role;event;state;value1;value2;value3;details;hmac_sha256`

Le HMAC-SHA256 permet de détecter les modifications de ligne sans la clé. Avec la même clé, le firmware et le vérificateur calculent le même HMAC.

## 8. Permissions des actions locales

| Profil | Actions |
|---|---|
| Opérateur | Consulter, ouvrir le journal en lecture seule, prendre en compte une alerte |
| Technicien (PIN) | Apprentissage normal, réglage des seuils vibratoires, clôture d'une alerte résolue, réinitialiser le compteur de production |
| Administrateur (PIN) | Ouvrir Administration, démarrer/arrêter une simulation, modifier l'adresse IP du broker |

Chaque action protégée ouvre sa propre demande de PIN. Il n'y a donc pas de verrouillage automatique de session ni de délai de déconnexion de l'écran. La commande distante de redémarrage comporte une vérification d’identifiants supplémentaire.

## 9. Outils et tests

Vérifier les CSV avec le script d'audit cryptographique et de continuité séquentielle :

```bash
python tools/verify_logger.py exemples_csv/prod-st1_exemple_hmac.csv exemples_csv/maint-m1_exemple_hmac.csv
```

Le script vérifie le HMAC-SHA256 et les ruptures de séquence visibles au sein d’un démarrage. Il accepte aussi les CRC32 historiques quand on vérifie les exemples sans clé. Utiliser `--ask-key` avec un journal du banc pour exiger le HMAC.

Suivre impérativement `DOCUMENTATION/PROTOCOLE_TEST.md` avant la démonstration, notamment le test réseau coupé / rétabli avec ACK Node-RED.

## 10. Limites et honnêteté de validation

- Les deux firmwares ont été compilés avec la configuration ci-dessus et des paramètres de démonstration. La recette matérielle correspond au firmware réellement téléversé. Consigner ce résultat dans la [fiche de résultats](DOCUMENTATION/FICHE_RESULTATS.md).
- La capacité de stockage dépend du profil de partition réellement installé et de l'état de la Flash.
- L'auto-synchronisation nécessite le flow récepteur et les ACL décrits plus haut.
- Le transport réseau utilise désormais MQTTS (port 8883) avec chiffrement TLS. Pour la production, coller le certificat CA du broker dans `secrets.h`.
- Les algorithmes de vibration sont indicatifs et dépendent du capteur/câblage/seuils. Cette surveillance n'est pas un système de sécurité machine certifié et ne remplace pas un arrêt d'urgence, un relais de sécurité ou un interverrouillage.
