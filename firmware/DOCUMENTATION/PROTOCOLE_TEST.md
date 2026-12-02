# Recette des deux TAB5

Suivre d’abord le [guide d’installation du banc](../../README.md#refaire-le-tp-de-a-à-z). Les essais sur tablette se font sur le banc de TP, ligne immobilisée pour les manipulations de capteurs et les simulations. Utiliser des données fictives et saisir les PIN et mots de passe hors projection. Copier la [fiche de résultats](FICHE_RESULTATS.md) pour garder le commit, la tablette et la trace observée. Les valeurs d’exemple y sont signalées.

## 1. Contrôles de départ

1. Vérifier la carte `M5Tab5`, le profil de partition contenant `spiffs`, le câblage et les deux comptes MQTT distincts. Renseigner une CA, une clé HMAC différente sur chaque tablette et des PIN de 4 à 8 chiffres distincts.
2. Démarrer Mosquitto puis Node-RED. Vérifier le broker à l’écoute sur 8883, les nœuds MQTT de Node-RED connectés et le flow **CPLab Sync** actif.
3. Démarrer les deux tablettes sans microSD. Sur chacune, vérifier `FLASH` vert et ouvrir `Journal local`. Relever l’espace libre, le dernier `BOOT` et la file en attente.
4. Sortir du journal et vérifier Wi-Fi et MQTTS. Les heartbeats attendus sont `cplab/hb/prod-st1` et `cplab/hb/maint-m1`, avec `tls:true`.
5. Vérifier la télémétrie physique. Après deux détections Hall espacées, contrôler `count`, `cycle_ms` et `cadence` sur `cplab/prod/st1/count`. Vérifier l’état et l’activité de vibration sur `cplab/maint/m1/state`. Les autres stations du tableau de bord peuvent être simulées.

## 2. Essais de sécurité locale et de fonctionnement

| Essai | Manipulation | Résultat et preuve |
|---|---|---|
| PIN technicien | Sur Maintenance, toucher **Seuils**. Entrer un faux PIN puis le PIN technicien. Modifier et enregistrer les seuils en gardant le seuil haut au-dessus du seuil bas. Redémarrer. | Refus puis ouverture, traces `AUTH_FAILURE`, `AUTH_SUCCESS` et `THRESHOLDS_CHANGED`. Les valeurs sont conservées. |
| Permissions | Sur Production, relever un compteur non nul, ouvrir la remise à zéro et annuler au clavier PIN. Vérifier que le compteur garde la même valeur. Sur un compteur de test, autoriser ensuite la remise à zéro avec le PIN technicien. Sur Maintenance, essayer le PIN technicien dans **Administration**, puis saisir le PIN administrateur. Ouvrir **IP** depuis l’écran principal. | Valeur inchangée après annulation, puis remise à zéro autorisée sur le compteur de test. Le PIN technicien est refusé pour Administration. Les écrans Administration et IP requièrent le PIN administrateur. Le bouton IP est absent des sous-écrans. |
| Apprentissage | Sur Maintenance, attendre **EN MARCHE** stable, lancer l’apprentissage avec le PIN technicien et attendre dix secondes. Refaire l’essai à l’arrêt ou en simulation. | `LEARNING_COMPLETE` en fonctionnement réel. Refus hors de ces conditions, avec `LEARNING_REJECTED` et conservation des seuils. |
| Clôture d’alerte | Déclencher une anomalie sur le banc ou démarrer une simulation. Appuyer sur **Prendre en compte**, puis tenter de clôturer pendant l’anomalie. Après retour à une condition normale et stabilisation du capteur, clôturer avec le PIN technicien. | Acquittement `ALERT_ACK`, mais alerte toujours ouverte. Refus tracé par `ALERT_CLOSE_REJECTED` / `CONDITION_ACTIVE` pendant l’anomalie, puis `ALERT_CLOSED` une fois les conditions de clôture remplies. |
| Mode démonstration | Ouvrir **Administration**, démarrer une simulation de panne ou d’arrêt avec une nouvelle saisie du PIN administrateur. Observer les valeurs et attendre environ 20 s ou arrêter avec le PIN administrateur. | Bandeau **MODE DEMONSTRATION**, traces `SIMULATION_START` / `SIMULATION_SAMPLE` / `SIMULATION_END`, télémétrie avec `sim:true` et `demo_mode:true`. L’acquisition physique se poursuit. |
| Verrouillage local | À faire en fin de séance sur la tablette. Commencer par une autorisation valide pour remettre à zéro le compteur d’échecs. Donner cinq faux PIN successifs, tenter le bon PIN pendant le blocage, puis redémarrer pendant celui-ci. Attendre 60 s après redémarrage avant de réessayer. | Blocage au cinquième échec, temporisation relancée au redémarrage, puis accès rétabli. Le journal contient `AUTH_FAILURE` et `AUTH_SUCCESS`, sans PIN saisi. |

Les écrans de consultation restent disponibles. Une action protégée demande une nouvelle autorisation. Le code de la tablette protège les commandes prévues par le firmware. La protection de la machine repose sur les dispositifs de sécurité du banc.

## 3. MQTTS, comptes et commandes distantes

1. Suivre la [démo MQTT](../../docs/demo-securite-mqtt/LISEZMOI.md). Montrer successivement une connexion authentifiée, le refus avec une CA étrangère, le refus sans compte, puis la publication refusée au rôle Maintenance sur le topic inoffensif de la démo.
2. Ouvrir la supervision avec le compte `admin`. Dans **Équipements**, cliquer **Identifier** sur Maintenance : l’identification de la bonne tablette confirme la chaîne de commande. Sur le même équipement, le bouton **Redemarrer** envoie la commande sans PIN ni jeton. Confirmer sur le banc, puis vérifier que la tablette reste en fonctionnement et que son journal contient `SECURITY_ALERT`, état `UNAUTH_REBOOT`. Le message de publication du navigateur confirme uniquement l’envoi MQTT.
3. Répéter le contrôle de redémarrage refusé pour `prod-st1` depuis **Équipements**, puis lire le motif dans le journal Production.
4. Si Wireshark est disponible, comparez les [captures historiques](../../docs/wireshark-securise/README.md) avec votre trafic sur 8883. Le heartbeat `tls:true` décrit la configuration du firmware. La négociation TLS et le refus avec une autre CA démontrent des propriétés différentes et complémentaires.

### Répéter les contrôles avec Node-RED

Dans un onglet de recette du Node-RED du banc, relier un nœud **Inject** à un **MQTT Out**. Sur le serveur, sélectionner le broker `Mosquitto local` livré dans `flows.json`. Depuis un autre PC, utiliser le listener MQTTS et le compte superviseur `admin`. Laisser **Retain** désactivé et l’injection périodique vide. Régler le topic sur `cplab/cmd/maint-m1/action` et le type de `msg.payload` sur **JSON**.

Sur le même broker, relier un **MQTT In** à un **Debug** pour observer `cplab/sync/maint-m1/event`. On peut aussi lire **Journal local** sur la tablette. Déployer, puis déclencher manuellement chaque essai une fois sur la version du firmware livrée.

| Valeur JSON | Trace et contrôle à relever |
|---|---|
| `{"cmd":"reboot"}` | `SECURITY_ALERT / UNAUTH_REBOOT`. La tablette reste en fonctionnement. Répéter pour Production en remplaçant `maint-m1` par `prod-st1` dans les deux topics. |
| `{"cmd":"thresholds"}` | `ACTION_REJECTED / LOCAL_PIN_REQUIRED` sur Maintenance, avec les seuils inchangés. |
| `{"cmd":"sim_fault"}` | `ACTION_REJECTED / LOCAL_ADMIN_REQUIRED` sur Maintenance, sans démarrage de simulation. |

Conserver le motif et l’identifiant d’événement émis par la tablette. La réussite de la publication côté Node-RED confirme seulement l’envoi.

## 4. Intégrité CSV, sans matériel

Depuis la racine du dépôt, sous PowerShell avec Python 3.10 ou plus. Si la commande `python` n’est pas trouvée sur Windows, essayez `py -3`.

```powershell
$verificateur = 'firmware/tools/verify_logger.py'
$exemples = 'firmware/exemples_csv'
python $verificateur "$exemples/prod-st1_exemple_hmac.csv" "$exemples/maint-m1_exemple_hmac.csv"
$LASTEXITCODE  # 0 : quatre lignes valides par fichier
python $verificateur "$exemples/prod-st1_demo_modifie.csv"
$LASTEXITCODE  # 1 : HMAC-SHA256 invalide à la ligne 4
```

Pour isoler le contrôle de séquence sans modifier les signatures, enlever uniquement la troisième ligne du fichier d’exemple dans une copie temporaire. Le vérificateur doit signaler une rupture de séquence et rendre 1.

```powershell
$copie = Join-Path $env:TEMP ('cplab-trou-' + [guid]::NewGuid() + '.csv')
$lignes = Get-Content -Encoding UTF8 "$exemples/prod-st1_exemple_hmac.csv"
$lignes[0..1 + 3..($lignes.Count - 1)] | Set-Content -Encoding UTF8 $copie
python $verificateur $copie
$LASTEXITCODE  # 1
```

Pour récupérer un vrai CSV, suivre l’[extraction de la partition LittleFS](EXTRACTION_JOURNAL_TAB5.md). Une fois le fichier extrait, lancer `python firmware/tools/verify_logger.py --ask-key chemin/vers/journal.csv` et saisir la clé du firmware ayant produit le fichier. L’option exige une signature HMAC et refuse le CRC32 historique. L’écran **Journal local** présente les événements récents. Le firmware ne propose pas de bouton d’export CSV ou DLQ. La démonstration reproductible du HMAC utilise les CSV fournis. Le HMAC authentifie chaque ligne avec la clé partagée. La numérotation détecte les trous visibles dans un même démarrage, avec une limite aux extrémités d’un fichier.

## 5. Continuité hors ligne et ACK, avec les TAB5

Sur le **serveur** Windows, ouvrir une console d’observation depuis PowerShell.

```powershell
$Mosq = 'C:\Program Files\mosquitto'
& "$Mosq\mosquitto_sub.exe" -h 127.0.0.1 -p 1883 -v -t 'cplab/sync/+/event' -t 'cplab/cmd/+/sync_ack'
```

1. Attendre une file vide ou proche de zéro et noter le compteur Production. Arrêter Mosquitto en laissant le Wi-Fi et Node-RED actifs. Attendre l’indication MQTT hors ligne. Faire passer l’aimant deux fois à des intervalles distincts sur Production et provoquer une transition d’état sur Maintenance. Relever le compteur et vérifier un delta de `+2`.
2. Vérifier que le compteur ou la mesure continue et que le tactile reste réactif pendant les tentatives de reconnexion. Ouvrir le journal et vérifier que la file en attente progresse. Redémarrer une tablette encore hors ligne et vérifier la persistance du stockage.
3. Relancer Mosquitto. Vérifier la reconnexion de la console d’observation et des clients Node-RED et TAB5. Retrouver les deux événements `PIECE` et noter leurs `event_id`. Associer chaque `sync_ack` à l’identifiant correspondant. La file se vide et le heartbeat indique `pending_sync_bytes:0`.
4. Dans `C:\Festo\Data\cplab_sync\events-AAAA-MM-JJ.ndjson`, retrouver les mêmes identifiants. Le jour du nom de fichier est le jour UTC de réception. Les mesures de la supervision vont dans SQLite. Pour compter les écritures du journal exactes, relancer le bloc suivant pour chaque identifiant relevé.

```powershell
$eventId = Read-Host "Identifiant PIECE releve sur MQTT"
Get-Content -Path 'C:\Festo\Data\cplab_sync\events-*.ndjson' |
    ForEach-Object { ConvertFrom-Json -InputObject $_ } |
    Where-Object { $_.event_id -ceq $eventId } | Measure-Object
```

Attendu : `Count : 1` pour chacun des deux identifiants.

### Doublon sur le récepteur, sans tablette

Garder la console d’observation ouverte et lancer ceci dans une deuxième console sur le serveur. L’identifiant est propre à chaque exécution.

```powershell
$Mosq = 'C:\Program Files\mosquitto'
$eventId = 'bench-sync-' + [guid]::NewGuid()
$payload = @{ device = 'bench-sync'; event_id = $eventId; event = 'BENCH_TEST' } | ConvertTo-Json -Compress
$payload | & "$Mosq\mosquitto_pub.exe" -h 127.0.0.1 -p 1883 -t 'cplab/sync/bench-sync/event' -q 1 -s
# Attendre l’ACK sur cplab/cmd/bench-sync/sync_ack avant de renvoyer.
$payload | & "$Mosq\mosquitto_pub.exe" -h 127.0.0.1 -p 1883 -t 'cplab/sync/bench-sync/event' -q 1 -s
Get-Content -Path 'C:\Festo\Data\cplab_sync\events-*.ndjson' |
    ForEach-Object { ConvertFrom-Json -InputObject $_ } |
    Where-Object { $_.event_id -ceq $eventId } | Measure-Object
```

Attendu avec le même flow actif : deux ACK identiques et `Count : 1` dans les fichiers NDJSON. Utiliser le répertoire réel si la variable `CPLAB_SYNC_DIR` a été changée.

Sans broker, lancer `node --test nodered/test-sync.js` depuis la racine avec Node.js 24. Ces tests vérifient l’écriture unique en cas de doublon et la reprise après une erreur de stockage.

### Quarantaine DLQ, avec une tablette

1. Sur le Node-RED du banc, exporter une copie de l’onglet **CPLab Sync** comme sauvegarde. Avec Mosquitto toujours actif, retirer temporairement uniquement le fil entre **Dedup + append NDJSON + ACK** et la sortie MQTT **sync_ack**, puis déployer. Garder la console d’observation ouverte. Vérifier que la première réception est écrite dans le NDJSON, tandis qu’aucun ACK ne paraît sur le broker.
2. Déclencher un événement Production. Pour le même `event_id`, relever l’envoi initial, puis jusqu’à cinq renvois espacés d’environ 5 s. Sans ACK, vers 30 s, vérifier `SYNC_DLQ` / `RETRY_EXCEEDED` dans le journal local de la tablette. Le firmware écrit l’événement dans `/<device>.dlq.ndjson` en Flash.
3. Rétablir le fil vers **sync_ack** et déployer. Vérifier l’ACK de l’événement suivant et la reprise de la vidange. Créer un nouvel événement si la file est déjà vide. L’entrée mise en quarantaine ne repart pas automatiquement. Si la Flash ne permet pas l’écriture en quarantaine, l’entrée reste en attente.

## 6. Dépannage par symptôme

| Symptôme | Vérification et correction |
|---|---|
| `secrets.h: No such file`, erreur `ROOT_CA_CERT` ou `LOG_HMAC_KEY` | Copier le modèle dans chaque dossier de sketch. Coller le PEM de la CA (pas la clé privée ni le certificat serveur), conserver les fins de ligne `\n` et renseigner la clé HMAC propre à la tablette. |
| Wi-Fi vert, MQTTS indisponible | Vérifier l’IP mémorisée dans **IP**, le 8883 depuis un autre PC, le SAN du certificat et la CA réellement flashée. Vérifier la date de la tablette, l’accès NTP et les journaux Mosquitto. Un refus MQTT après TLS indique souvent un mauvais compte ou mot de passe. |
| MQTT connecté, mais aucun état ni ACK de la tablette | Vérifier que le compte correspond à la tablette et que son identifiant (`prod-st1` ou `maint-m1`) correspond aux topics de `broker/acl`. Après changement de numéro de station ou de machine, adapter les règles et redémarrer le broker. |
| `FLASH` rouge | Vérifier la carte, le profil contenant une partition `spiffs` et la place restante. Préserver la partition et les journaux avant toute réinitialisation. |
| La file ne se vide pas | Observer les deux topics, vérifier l’onglet **CPLab Sync**, `CPLAB_SYNC_DIR`, les droits d’écriture et le débogage Node-RED. L’ACK doit viser la bonne tablette et reprendre le même identifiant. |
| Échec HMAC sur toutes les lignes | Vérifier la clé utilisée à l’époque de l’enregistrement et garder une copie du CSV avant toute conversion. Après rotation de clé, conserver l’ancienne clé avec la période qu’elle couvre. `UNSYNCED` désigne une date UTC indisponible. |
| Éditeur Node-RED inaccessible | Vérifier le certificat, le fichier `editor-password.hash` dans le répertoire utilisateur Node-RED et l’absence d’extension `.txt`. Générer un nouveau hash avec `node-red admin hash-pw` et redémarrer Node-RED si nécessaire. |
| Historique vide ou inaccessible | Vérifier `mesures` avec le nœud **Vérifier Table**, l’activité MQTT, l’URL HTTPS, la CA, l’ouverture de la page principale en `file://` et le compte admin. Le code 401 vient de l’authentification, 429 du blocage temporaire et 503 de l’absence de configuration de l’API. |
