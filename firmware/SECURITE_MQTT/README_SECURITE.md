# Sécurité MQTT et journaux des TAB5

Pour le banc complet, utiliser la [configuration Mosquitto du dépôt](../../broker/mosquitto.conf), le [guide d’installation](../../README.md#refaire-le-tp-de-a-à-z) et les [essais TAB5](../DOCUMENTATION/PROTOCOLE_TEST.md). Les fichiers `acl.example` et `mosquitto.conf.example` sont des modèles pour une installation autonome du firmware.

- **Transport.** Les tablettes utilisent MQTTS sur 8883. Le PEM de `broker/certs/ca.crt` est requis dans `ROOT_CA_CERT` pour identifier le broker. Le SAN de `server.crt` doit contenir l’adresse utilisée. Les comptes des tablettes sont séparés et l’ACL restreint leurs publications et abonnements aux topics nécessaires.
- **Commandes.** Le redémarrage distant exige un PIN administrateur valide ou, si configuré, un jeton secret distinct. Un refus produit `SECURITY_ALERT` / `UNAUTH_REBOOT`. Les seuils vibratoires, l’apprentissage et les simulations passent par les contrôles d’accès de la tablette.
- **Journal.** Chaque tablette possède sa propre clé `LOG_HMAC_KEY`. Les exemples versionnés utilisent une clé de démonstration. Sur un CSV du banc, utiliser `python firmware/tools/verify_logger.py --ask-key chemin/vers/journal.csv` depuis la racine.
- **Synchronisation.** Après l’envoi initial et jusqu’à cinq renvois espacés d’environ cinq secondes, un événement resté sans ACK peut passer dans la file de quarantaine `/<device>.dlq.ndjson`. Le détail du [contrat d’ACK](../DOCUMENTATION/CONTRAT_SYNCHRONISATION_MQTT.md) explique le lien entre le journal et le flow Node-RED.
