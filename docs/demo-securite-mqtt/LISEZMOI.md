# Démo de sécurité MQTT

Ce dossier utilise les clients installés avec [Mosquitto](https://mosquitto.org/download/) et la CA générée à l’[étape 3 du guide](../../README.md#3-certificats-tls). Sur le PC serveur, aucun exécutable ni certificat n’est à recopier dans le dossier de la démo.

## Préparation

Dans **Git Bash**, depuis la racine du dépôt, générer une seconde CA pour l’essai de refus.

```bash
export MSYS_NO_PATHCONV=1
openssl req -x509 -newkey rsa:2048 -nodes -days 7 -subj "/CN=CPLab CA de test distincte" \
  -keyout broker/certs/autre_ca.key -out broker/certs/autre_ca.crt
rm broker/certs/autre_ca.key
```

Démarrer Mosquitto, puis lancer `Lancer_Demo.bat` sur le PC serveur. Le script utilise l’adresse `127.0.0.1` du certificat et les fichiers `broker/certs/ca.crt` et `broker/certs/autre_ca.crt`. Pour une autre adresse ou installation, passer les paramètres depuis PowerShell.

```powershell
.\docs\demo-securite-mqtt\Lancer_Demo.bat -Broker 192.168.1.10 -MosquittoDir 'C:\Program Files\mosquitto'
```

Remplacer l’IP par celle inscrite dans le SAN du certificat. Sur le PC de supervision, relever le résultat TCP avant le test TLS avec `Test-NetConnection <IP-serveur> -Port 8883` (remplacer le paramètre par l’adresse réelle). Un résultat `TcpTestSucceeded: True` établit que le port est joignable. Sur un PC de supervision, installer les clients Mosquitto et fournir les deux certificats publics avec `-Ca` et `-AutreCa` si les fichiers se trouvent ailleurs. Saisir les mots de passe des comptes `admin` et `maintenance` hors projection.

Pour tester aussi les droits du compte **embarqué** Maintenance, lancer le même script avec `-TesterCompteTablette`. Le script demande en plus le mot de passe de `tab5-maint-m1`. Le topic de démo est sans effet sur la ligne.

```powershell
.\docs\demo-securite-mqtt\Lancer_Demo.bat -TesterCompteTablette
```

## Résultats à observer

| Essai | Résultat attendu |
|---|---|
| CA du banc et compte `admin` | `CONNACK (0)`, puis heartbeat de Maintenance si elle est en ligne. |
| CA étrangère | Refus TLS avant la connexion MQTT. Le texte peut dépendre de la version OpenSSL. |
| CA du banc, sans compte | Refus MQTT, souvent `Not authorized` (135). |
| Compte Maintenance et écriture sur `cplab/demo/acl-check` | Connexion réussie, puis refus de publication dans `PUBACK` (135). Aucune tablette n’écoute ce topic de test. |
| Compte Maintenance et lecture du heartbeat | Connexion réussie et lecture du heartbeat si la tablette est active. |
| Compte embarqué `tab5-maint-m1` et écriture sur `cplab/demo/acl-check` | Avec `-TesterCompteTablette`, connexion réussie puis écriture refusée (`PUBACK` 135). |

En l’absence de tablette, les connexions peuvent afficher un délai de lecture après `CONNACK (0)`. Pour montrer la réception d’un heartbeat réel, laissez la TAB5 Maintenance en ligne pendant l’essai. Si la connexion TLS échoue avec la bonne CA, revoir le SAN, la CA et le port dans le [dépannage du dépôt](../../README.md#dépannage--les-tab5-ont-le-wi-fi-mais-pas-mqtt).
