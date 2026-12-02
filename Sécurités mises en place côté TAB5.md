Les sécurités mises en place du côté des TAB5 et comment les vérifier :
Yassine Salmi / SNPI5

| PIN technicien et PIN administrateur | L’écran reste consultable. Le PIN technicien protège la remise à zéro du compteur, l’apprentissage, les seuils vibratoires et la clôture d’alerte. Le PIN administrateur protège notamment la simulation et le changement d’adresse du broker. | Sur Maintenance, ouvre les seuils vibratoires. Saisis un faux PIN et montre que l’écran reste fermé. Saisis ensuite le PIN technicien hors projection et montre que l’écran s’ouvre. |


| Blocage après cinq erreurs | Cinq PIN incorrects déclenchent un blocage de 60 secondes. Le blocage est mémorisé et redémarrer la tablette pendant ce délai relance la temporisation. Les succès et les échecs sont journalisés. | Garde ce test pour la fin. Fais cinq essais incorrects, puis montre l’écran bloqué et l’événement AUTH_FAILURE dans le journal |


| Protection des commandes MQTT | Un redémarrage distant exige le PIN administrateur ou un jeton secret. Le firmware refuse aussi certaines actions à distance, dont la modification des seuils vibratoires, qui passe par le PIN local. | Depuis le superviseur de ton banc, envoie {"cmd":"reboot"} sur cplab/cmd/maint-m1/action. Montre que la tablette reste en fonctionnement et que le journal contient SECURITY_ALERT avec l’état UNAUTH_REBOOT. |


| TLS, comptes et droits MQTT | Les firmwares sont configurés pour MQTTS sur le port 8883 et les deux fichiers locaux contiennent un certificat CA. La configuration Mosquitto fournie prévoit des comptes obligatoires et des droits de lecture et d’écriture par topic. | Montre la tablette connectée en MQTTS, puis essaie de te connecter au broker de démo sans identifiant. Le broker doit refuser si la configuration fournie est appliquée. |


| Intégrité des journaux par HMAC-SHA256 | Chaque ligne du CSV porte un code calculé avec une clé partagée. Si une valeur change, le code de la ligne ne correspond plus. Le vérificateur contrôle aussi les ruptures dans la numérotation des événements. | Vérifie le CSV d’exemple, puis modifie une valeur dans une copie et relance exactement la même vérification. La ligne modifiée doit être signalée. |


| Continuité hors ligne et synchronisation | Les événements restent enregistrés dans la mémoire interne. La tablette attend un accusé de réception du superviseur avant de retirer un événement de la file. Après plusieurs tentatives sans réponse, elle isole l’événement en SYNC_DLQ pour laisser passer les suivants. | Sur Production, coupe le Wi-Fi, fais passer une pièce devant le capteur Hall et montre que le compteur avance. Rétablis le Wi-Fi et montre l’événement arriver dans Node-RED si le flux d’acquittement est opérationnel. |


| Clôture contrôlée des alertes | La clôture demande le PIN technicien, un acquittement préalable et la disparition de la condition d’alerte. | Sur une alerte de démonstration, acquitte-la et montre qu’elle reste ouverte. Tente de la clôturer pendant que la condition est encore active, puis montre le refus. |