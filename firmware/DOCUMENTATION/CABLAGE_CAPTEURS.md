# Câblage des capteurs — TAB5 Production et Maintenance

Ce document reprend les broches réellement définies dans les `config.h` livrés. Vérifier le repérage sur le connecteur utilisé et la documentation du module capteur avant de brancher.

## TAB5 Production — capteur Hall

| Signal capteur | TAB5 | Configuration firmware |
|---|---|---|
| Sortie numérique DO | GPIO 53 | `HALL_PIN 53` |
| GND | GND | Masse commune obligatoire |
| Alimentation | Selon le module | Ne pas appliquer de sortie 5 V sur une entrée GPIO |

Le firmware configure GPIO 53 en `INPUT_PULLUP`, détecte le front actif (par défaut `HALL_ACTIVE_LOW 1`) et applique un intervalle anti-rebond de 500 ms (`MIN_PIECE_INTERVAL_MS`). Adapter le front si le module Hall utilisé délivre une logique différente.

## TAB5 Maintenance — capteur de vibration

| Signal capteur | TAB5 | Configuration firmware |
|---|---|---|
| Sortie numérique DO | GPIO 53 | `VIB_PIN 53` |
| Sortie analogique AO | Non raccordée dans ce profil | `VIB_AO_PIN -1` |
| GND | GND | Masse commune obligatoire |
| Alimentation | Selon le module | Vérifier la compatibilité électrique du module |

Le profil livré utilise le signal numérique DO, lu à 1 kHz. L'entrée analogique AO est volontairement désactivée. Ne renseigner `VIB_AO_PIN` qu'après avoir choisi et vérifié une entrée analogique réellement disponible sur votre câblage.

## Précautions

- Vérifier la tension de sortie du module ; les GPIO de l'ESP32-P4 ne doivent pas recevoir directement un signal logique 5 V.
- Ne jamais alimenter un capteur à partir d'une broche GPIO.
- Faire un test capteur débranché / branché et contrôler la valeur brute avant la mise en production.
- La surveillance vibratoire fournie est un indicateur de projet ; elle ne remplace pas un capteur industriel étalonné ni une fonction de sécurité machine.
