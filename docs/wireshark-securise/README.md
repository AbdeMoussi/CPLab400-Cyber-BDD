# Captures Wireshark après sécurisation (équipes SNPI5 + AR4)

Ces captures ont été faites le 02/12/2026 sur le broker CPLab, avec les deux Tab5 connectées (firmware 2.2.0). Elles se comparent aux captures du projet d'origine dans [`../wireshark-origine`](../wireshark-origine), qui viennent d'invethic/WirelessIoT-LAB2.

Les fichiers `.pcapng` s'ouvrent dans Wireshark. Les `.png` sont des rendus de la sortie de `tshark` (la version en ligne de commande de Wireshark) sur ces mêmes fichiers.

## Avant / après sur le même broker

Le même client publie le même message avec le même compte fictif (`demo` / `MotDePasse-Demo`), d'abord sur 1883, puis sur 8883.

| Avant : MQTT 1883 | Après : MQTTS 8883 |
|---|---|
| ![1883 en clair](avant_1883_clair.png) | ![8883 chiffré](apres_8883_tls.png) |
| Identifiant, mot de passe et message (`compteur=42`) lisibles | Seule la négociation TLS 1.3 apparaît, aucun paquet MQTT lisible |

## Captures

| Fichier | Ce qu'il montre | Résultat |
|---|---|---|
| [`comparaison_1883_clair.pcapng`](comparaison_1883_clair.pcapng) | CONNECT + PUBLISH sur 1883 | Mot de passe et message **présents en clair** dans le fichier |
| [`comparaison_8883_tls.pcapng`](comparaison_8883_tls.pcapng) | Même client sur 8883, compte refusé (`not authorised`) | Mot de passe, topic et message **introuvables** dans les octets bruts |
| [`mqtts_8883_tablettes.pcapng`](mqtts_8883_tablettes.pcapng) | 30 s de trafic réel des Tab5 `prod-st1` (10.75.244.89) et `maint-m1` (10.75.244.236) | 81 paquets, uniquement du TLS « Application Data » : aucun topic ni identifiant lisible |
| [`api_https_1880.pcapng`](api_https_1880.pcapng) | Appel à `/api/festo/historique` avec un mauvais mot de passe (réponse 401) | En-tête `Authorization` et URL **introuvables** : tout est chiffré |

![Tablettes en MQTTS](tablettes_mqtts_8883.png)

![API en HTTPS](api_https_1880.png)

## Vérification par recherche dans les octets bruts

Pour chaque fichier, on a cherché directement les chaînes sensibles dans les octets :

| Fichier | Chaînes recherchées | Trouvées ? |
|---|---|---|
| `comparaison_1883_clair.pcapng` | `MotDePasse-Demo`, `compteur=42` | **oui** |
| `comparaison_8883_tls.pcapng` | `MotDePasse-Demo`, `compteur=42`, `cplab/test` | non |
| `api_https_1880.pcapng` | `Authorization`, identifiants en base64, `historique` | non |
| `mqtts_8883_tablettes.pcapng` | `cplab`, `prod-st1`, `maint-m1` | non |

## Reproduire

Filtres utiles : `mqtt` (contenu lisible), `tls` (trafic chiffré), `tcp.port == 8883`.

> Sous Windows, le trafic vers l'IP du PC lui-même passe par l'interface « Adapter for loopback traffic capture » (Npcap). Le trafic des tablettes se capture sur l'interface Wi-Fi.
