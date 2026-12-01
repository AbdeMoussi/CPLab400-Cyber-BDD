# Captures Wireshark après sécurisation (équipes SNPI5 + AR4)

Ce dossier contient nos captures, à comparer avec celles du projet d'origine dans [`../wireshark-origine`](../wireshark-origine). Ces dernières viennent d'invethic/WirelessIoT-LAB2 et montrent le MQTT en clair.

## Captures à réaliser

| Fichier prévu | Ce qu'il montre | Filtre Wireshark |
|---|---|---|
| `wss_9443_chiffre.pcapng` / `.png` | Supervision connectée en `wss://` : seul le handshake TLS 1.2 est visible, les identifiants et les payloads sont chiffrés | `tcp.port == 9443` |
| `connect_refuse.png` | CONNECT sans identifiant (ou avec un mauvais mot de passe) sur 9001 : CONNACK avec le code « Not authorized » | `tcp.port == 9001 && mqtt` |
| `acl_refus.png` | Compte `maintenance` qui publie hors de ses droits (ex. `cplab/prod/order`) : le message n'est pas relayé | `mqtt.topic contains "cplab/prod"` |
| `nodered_https.png` | Appel à `/api/festo/historique` : seul TLS est visible, plus aucun `Authorization: Basic` en clair | `tcp.port == 1880` |

## Méthode

1. Sur le PC de supervision, lancez Wireshark sur l'interface Wi-Fi ou Ethernet qui mène au serveur.
2. Appliquez le filtre de la ligne voulue.
3. Faites l'action (connexion à la supervision, publication, appel à l'API).
4. Faites *Fichier → Exporter les paquets spécifiés* en `.pcapng`, puis une capture d'écran en `.png`.
5. Dans le tableau, remplacez « Fichier prévu » par le nom réel du fichier.

> Pour capturer le trafic local du serveur lui-même (127.0.0.1), installez Npcap avec l'option *loopback support* et choisissez l'interface « Adapter for loopback traffic capture ».
