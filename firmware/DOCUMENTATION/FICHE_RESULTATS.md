# Fiche de résultats de la recette TAB5

Copier cette grille pour la séance. Les valeurs d’exemple sont fictives. Les résultats PC décrivent des vérifications effectuées avec des données de démonstration. La [recette TAB5](PROTOCOLE_TEST.md) décrit les manipulations et les preuves à relever sur matériel.

- Date et opérateur
- Commit du clone obtenu avec `git rev-parse HEAD`
- Commit des firmwares téléversés et versions Arduino, Mosquitto et Node-RED utilisées
- Identifiants des deux TAB5 et profil de partition
- Résultat par ligne avec `réussi`, `échoué` ou `à réaliser`, et référence vers la preuve expurgée des secrets

| Essai | Exemple de résultat ou de preuve | Où relever les valeurs du banc |
|---|---|---|
| HMAC sur PC | Observé avec les exemples suivis dans Git. Deux CSV avec 4 lignes valides chacun. Le CSV altéré rend 1 à la ligne 4. | Sortie de `verify_logger.py` et code de sortie. |
| CSV extrait de la TAB5 | Observé sur une image LittleFS fictive : `prod-st1.csv` extrait, 4 lignes validées, code 0. | [Extraction LittleFS](EXTRACTION_JOURNAL_TAB5.md), puis vérification avec la clé utilisée lors de l’écriture. |
| PIN, verrouillage et alerte | Exemple fictif : `AUTH_FAILURE`, puis `AUTH_SUCCESS`. Après acquittement, `ALERT_CLOSE_REJECTED` pendant l’anomalie, puis `ALERT_CLOSED`. | Journal local et résultat affiché. Chronométrer la durée de blocage. Sur Production, relever le compteur avant et après l’annulation de la RAZ. |
| Permissions MQTT | Exemple fictif : refus `UNAUTH_REBOOT` de chaque TAB5, puis contrôles locaux pour les seuils et la simulation sur Maintenance. | Journal local ou sortie Debug du flow d’observation. Relever le rôle testé et la présence du motif de refus. |
| TLS et ACL | Observé sur PC avec Mosquitto 2.1.2 et des comptes fictifs : CA correcte acceptée, CA étrangère refusée, anonyme refusé, écriture hors ACL refusée pour le rôle de supervision Maintenance et le compte embarqué `tab5-maint-m1`. | `Test-NetConnection`, sortie de la démo MQTT, puis heartbeat des tablettes du banc. |
| Coupure et rattrapage | Exemple fictif : compteur `41 → 43`, `prod-st1-7-101` et `prod-st1-7-102` acquittés, un enregistrement par ID, file à `0`. | Écran Production, abonnement MQTT local et journal NDJSON sur le serveur. |
| Quarantaine | Exemple fictif : `prod-st1-7-103` réémis, puis `SYNC_DLQ / RETRY_EXCEEDED`. Après restauration de la liaison ACK, `prod-st1-7-104` acquitté. | Journal local, console MQTT et NDJSON serveur. |
| Synchronisation sur PC | Observé : les tests Node.js passent, dont écriture unique et reprise après erreur. | `node --test nodered/test-sync.js` depuis la racine du clone. |

Le commit `2e4ab80` a été compilé avec le profil M5Tab5 indiqué dans le [README firmware](../README_FR.md) et contrôlé sur PC avec des données de démonstration. Reporter séparément les résultats des étapes physiques pour le commit réellement téléversé.
