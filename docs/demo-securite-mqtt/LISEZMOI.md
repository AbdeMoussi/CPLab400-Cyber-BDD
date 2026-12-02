# Démo sécurité MQTT : 3 essais (CPLab 400)

## Contenu du kit

| Élément | Rôle |
|---|---|
| `Lancer_Demo.bat` | Double-clic : lance la démo |
| `Demo_Securite_MQTT.ps1` | Script des essais. Les réglages sont en haut du fichier |
| `outils\` | `mosquitto_sub.exe`, `mosquitto_pub.exe` et leurs DLL (aucune installation nécessaire) |
| `certs\ca.crt` | CA publique CPLab (« CPLab Local CA »), utilisée pour vérifier le broker |
| `certs\autre_ca.crt` | CA indépendante, sans rapport avec le projet : sert à montrer le refus TLS |

Copiez tout le dossier sur le PC de démo, qui doit être sur le même Wi-Fi que les tablettes.

> **Dans le dépôt**, seuls le script et ce mémo sont versionnés. Pour reconstituer le kit, créez `outils\` avec `mosquitto_sub.exe`, `mosquitto_pub.exe`, `mosquitto.dll`, `mosquitto_common.dll`, `libssl-3-x64.dll`, `libcrypto-3-x64.dll`, `cjson.dll` et `pthreadVC3.dll`, copiés depuis le dossier d'installation de Mosquitto. Créez aussi `certs\` avec votre `ca.crt` et une CA quelconque nommée `autre_ca.crt` (par exemple `openssl req -x509 -newkey rsa:2048 -nodes -keyout NUL -subj "/CN=Autre CA" -out autre_ca.crt`).

## Avant la soutenance (hors projection)

1. Vérifiez en haut du script : `$broker` (IP réelle du PC broker, `10.75.244.65` le 02/12), `$superviseur = "admin"`, `$maintenance = "maintenance"`.
2. Vérifiez que Mosquitto tourne et que les deux Tab5 sont « online » : le test 1 attend un heartbeat de `maint-m1`, envoyé toutes les 10 s.
3. Lancez `Lancer_Demo.bat` et saisissez les deux mots de passe **avant** de projeter. Ils ne s'affichent jamais : les commandes montrent `-P ********`.

## Ce qu'il faut montrer, dans l'ordre

| # | Essai | Résultat attendu (vérifié le 02/12) | Phrase à dire |
|---|---|---|---|
| 1 | TLS + CA CPLab + compte `admin` | `CONNACK (0)` en vert, puis le heartbeat réel de `maint-m1` | « Le client a vérifié le certificat du broker et s'est authentifié : la connexion est acceptée. » |
| 1b | Même commande avec `autre_ca.crt` | `certificate verify failed` en rouge, avant tout échange MQTT | « Avec une autre CA, le client refuse le broker : impossible de se faire passer pour lui. » |
| 2 | Même connexion TLS, **sans compte** | `CONNACK (135)` / `Not authorized` | « La CA prouve l'identité du broker ; le compte prouve celle du client. Sans compte, le broker refuse. » |
| 3 | Compte `maintenance` publie sur `cplab/demo/acl-check` | `CONNACK (0)` puis `PUBACK (… RC:135)` = Not authorized | « Le compte est bien connecté, mais l'ACL lui interdit d'écrire sur ce topic. » |
| 3b | Même compte, lecture du heartbeat | `CONNACK (0)` puis le heartbeat | « Il peut lire, et n'écrire que sur ack et plan : droits limités. » |

Droits du compte `maintenance` (fichier `acl` du broker) : lecture de `cplab/#`, écriture seulement sur `cplab/maint/+/ack` et `cplab/maint/+/plan/set`. Le topic `cplab/demo/acl-check` n'est lu par aucune tablette : l'essai 3 est sans effet sur la ligne.

## Si un essai ne se passe pas comme prévu

- **Aucune réponse, puis délai dépassé :** l'IP du broker a changé, ou le pare-feu bloque. Voir la section « Dépannage » du README du projet.
- **`certificate verify failed` à l'essai 1 :** l'IP du broker ne figure pas dans son certificat. Régénérez `server.crt` avec la nouvelle IP, toujours avec la même CA.
- **Essai 1 sans heartbeat :** la Tab5 Maintenance n'est pas connectée. Le `CONNACK (0)` suffit à prouver la connexion.
