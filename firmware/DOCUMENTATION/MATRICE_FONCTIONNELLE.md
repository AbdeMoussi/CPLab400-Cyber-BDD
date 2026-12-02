# Matrice fonctionnelle — CPLab TAB5 v2

| Fonction | Implémentation côté TAB5 | Vérification |
|---|---|---|
| Comptage Hall | Interruption + anti-rebond + compteur NVS | Déclencher le Hall et comparer compteur |
| Surveillance vibration | Acquisition 1 kHz, décision toutes les secondes | Faire fonctionner puis arrêter la machine |
| Journal local sans microSD | LittleFS sur la partition interne `spiffs` | Retirer toute microSD et vérifier `FLASH` vert |
| Continuité hors réseau | Écriture locale indépendante de Wi-Fi/MQTT | Couper le Wi-Fi puis créer des événements |
| Synchronisation différée | File NDJSON, ID unique, retransmission jusqu'à ACK | Rétablir le réseau et vérifier les ACK |
| Déduplication | ID `device-boot-seq`, déduplication attendue du récepteur | Réinjecter le même ID deux fois côté serveur |
| PIN technicien | Apprentissage, clôture d'alerte, reset compteur | PIN correct/incorrect + verrouillage après 5 échecs |
| PIN administrateur | Menu d'administration, simulations | PIN admin obligatoire, PIN tech refusé |
| Veille de sécurité | Pas de verrouillage de session ; contrôle à l'action | L'écran reste consultable, action sensible redemande un PIN |
| Prise en compte alerte | `ALERT_ACK`, sans effacement de l'alerte | Acquitter puis constater que l'alerte reste ouverte |
| Clôture alerte | Technicien, condition disparue et alerte acquittée | Essayer pendant anomalie puis après retour à la normale |
| Réglage local des seuils | PIN technicien, pas de commande distante | Vérifier sauvegarde des seuils et événement THRESHOLDS_CHANGED |
| Apprentissage normal | 10 échantillons, seulement en état RUN réel | Essayer en arrêt/anomalie/simulation puis en RUN |
| Modification IP broker | PIN administrateur depuis l’écran principal | Vérifier PIN avant ouverture du clavier IP |
| Mode démonstration | Menu local admin, panne/arrêt synthétiques | Vérifier bannière DEMO et événements `SIMULATION_*` |
| Journal sur écran | Derniers événements RAM + taille file | Ouvrir Journal après plusieurs événements |
| Intégrité des lignes | CRC32 du CSV | `python tools/verify_logger.py <fichier.csv>` |

Cette matrice ne vaut pas recette matérielle. La compilation et les essais sur les deux TAB5 sont à effectuer avec les versions de bibliothèques et les capteurs réellement installés.
