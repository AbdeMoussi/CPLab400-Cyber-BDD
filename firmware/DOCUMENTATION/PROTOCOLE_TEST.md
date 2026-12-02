# Protocole de recette — TAB5 v2

Effectuer les essais sur banc, machine immobilisée si nécessaire, et avec un opérateur autorisé.

## 1. Préparation

- Carte M5Tab5 sélectionnée dans Arduino IDE.
- Profil de partition par défaut conservant la partition de données SPIFFS.
- Deux comptes MQTT distincts et ACL adaptées.
- `TECH_PIN` et `ADMIN_PIN` configurés dans le `secrets.h` local de chaque sketch : 4 à 8 chiffres, différents, non triviaux.
- MicroSD retirée pour vérifier que le stockage interne fonctionne.

## 2. Stockage local

1. Démarrer chaque TAB5.
2. Vérifier le voyant `FLASH` vert.
3. Ouvrir le menu `Journal local`.
4. Vérifier un espace libre non nul et des événements récents.
5. Débrancher le Wi-Fi ou arrêter le broker.
6. Produire des pièces sur la station production et provoquer des transitions de maintenance.
7. Vérifier que le compteur/capteur continue de fonctionner et que la file locale augmente.
8. Redémarrer une TAB5 et vérifier que les fichiers locaux et la file de synchronisation persistent.

## 3. Synchronisation après reconnexion

1. Vérifier que Node-RED écoute `cplab/sync/+/event`.
2. Vérifier qu'il persiste les événements, déduplique `event_id`, puis renvoie un ACK sur `cplab/cmd/<device>/sync_ack`.
3. Rétablir le réseau.
4. Vérifier que les événements en attente arrivent dans l'ordre et que la file diminue.
5. Bloquer temporairement l'ACK : l'entrée doit être renvoyée au bout d'environ 5 secondes.
6. Envoyer deux fois le même événement dans le récepteur de test : la base ne doit contenir qu'une seule ligne pour cet ID.

Le test complet nécessite le flow récepteur/ACK. Le code fourni réalise uniquement la partie TAB5.

## 4. PIN et permissions

- PIN technicien : autorise apprentissage, réglage des seuils, clôture d'alerte et remise à zéro du compteur Production.
- PIN administrateur : ouvre Administration, autorise séparément chaque simulation et protège le changement d'adresse IP du broker.
- Un PIN technicien ne doit pas ouvrir Administration.
- Après cinq échecs, l'entrée est bloquée 60 secondes ; redémarrer la tablette pendant le blocage ne doit pas rétablir immédiatement l'accès.
- Aucun verrouillage automatique de l'écran : les écrans de consultation restent visibles, mais chaque action sensible redemande son PIN.

## 5. Maintenance

1. Attendre l'état `EN MARCHE` stable.
2. Démarrer l'apprentissage avec le PIN technicien.
3. Vérifier la collecte de dix secondes, l'enregistrement des seuils et l'événement `LEARNING_COMPLETE`.
4. Refaire l'essai en état arrêt/anomalie ou en simulation : l'apprentissage doit être refusé.
5. Provoquer une anomalie réelle ou simulée.
6. Appuyer sur `Prendre en compte` : l'événement passe à acquitté, mais reste ouvert.
7. Essayer `Clôturer alerte` pendant l'anomalie : refus attendu.
8. Après disparition de la condition, saisir le PIN technicien et clôturer l'alerte.

## 6. Mode démonstration

1. Ouvrir Administration avec le PIN administrateur.
2. Démarrer une simulation de panne ou d'arrêt ; saisir à nouveau le PIN administrateur.
3. Vérifier l'indicateur `MODE DEMONSTRATION` et les événements `SIMULATION_START` / `SIMULATION_SAMPLE`.
4. Arrêter la simulation ou attendre le délai automatique de 20 secondes.
5. Vérifier que les valeurs physiques continuent d'être acquises et que `sim=true` / `demo_mode=true` est publié pendant la simulation.

## 7. Sécurité et intégrité

- Tester un mot de passe invalide et le verrouillage après cinq tentatives.
- Vérifier dans le journal `AUTH_SUCCESS` / `AUTH_FAILURE` sans présence du PIN en clair.
- Vérifier les ACL Mosquitto : les actions reçues par MQTT doivent provenir du compte superviseur prévu.
- Vérifier les CSV fournis ou un CSV extrait séparément de la partition avec `python tools/verify_logger.py chemin\vers\fichier.csv`. Aucun bouton d'export CSV local n'est livré dans ce firmware.

## 8. Limites de la recette

- Le comportement de stockage dépend du profil de partition réel. Le profil Arduino M5Tab5 doit conserver une partition de données labellisée `spiffs`.
- Un test hors réseau complet nécessite le récepteur Node-RED configuré pour persister et ACKer.
- Ce firmware n'est pas un système de sécurité machine certifié et ne remplace pas un arrêt d'urgence, un relais de sécurité ou un interverrouillage.
- Aucune compilation ou vérification électrique sur votre matériel physique n'a été effectuée dans cet environnement.


## Sécurité des seuils et de la configuration réseau

1. Depuis Maintenance, ouvrir `Seuils` : le PIN technicien doit être demandé.
2. Modifier les seuils bas/haut, enregistrer, redémarrer : les valeurs doivent être conservées.
3. Envoyer une commande MQTT `thresholds` : elle doit être refusée et journalisée `LOCAL_PIN_REQUIRED`.
4. Depuis l'écran principal, toucher `IP` : le PIN administrateur doit être demandé avant l'ouverture du clavier réseau.
5. Depuis un écran de journal/administration, vérifier que le bouton IP n'est pas affiché.
