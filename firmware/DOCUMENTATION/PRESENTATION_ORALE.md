# Présentation orale — partie tablettes et capteurs (TAB5 v2)

## Architecture locale

Deux terminaux M5Stack TAB5 ont des responsabilités distinctes :
- Production : acquisition du capteur Hall, comptage de pièces, temps de cycle et cadence.
- Maintenance : acquisition vibratoire, calcul d'une activité et détection d'états RUN / OFF / ABNORMAL.

Les deux terminaux journalisent localement dans la Flash interne par LittleFS. Une carte microSD n'est pas nécessaire. La connexion Wi-Fi/MQTT sert à transmettre les événements, mais elle n'est pas nécessaire pour continuer l'acquisition et enregistrer les événements localement.

## Tolérance aux coupures réseau

Lors d'une perte de réseau, les événements s'accumulent dans une file locale. À la reconnexion, la tablette renvoie un événement tant que le serveur n'a pas confirmé sa réception. Chaque événement porte un ID unique. Le serveur doit dédupliquer cet ID et envoyer l'ACK après persistance.

## Contrôle d'accès

L'écran reste consultable sans verrouillage de session. Les actions sensibles demandent leur PIN au moment de l'action : technicien pour apprentissage/clôture/reset compteur, administrateur pour le menu de simulation. Les échecs répétés déclenchent un blocage temporaire.

## Maintenance

L'acquittement confirme que l'alerte a été vue ; il ne la clôture pas. La clôture est une action technicien, possible uniquement après disparition de la condition et acquittement préalable. L'apprentissage calcule une référence à partir de dix secondes d'échantillons lorsque la machine fonctionne normalement.

## Démonstration

Le mode démonstration est caché dans Administration et protégé par PIN administrateur. Les valeurs simulées sont clairement identifiées et ne sont pas présentées comme des mesures réelles. L'acquisition physique continue pendant la simulation.

## Validation nécessaire

La compilation avec le profil M5Tab5 et la recette sur les deux appareils restent à effectuer. La synchronisation complète doit être validée avec le flow Node-RED qui persiste les événements et retourne les ACK.


Les réglages de seuils vibratoires sont réservés au technicien et demandent son PIN ; les commandes MQTT de modification de seuils sont refusées par le terminal. La modification de l'adresse du broker est réservée à l'administrateur.
