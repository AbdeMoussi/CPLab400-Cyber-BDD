#pragma once
// A REMPLIR localement. Ne jamais publier ce fichier dans Git.
// Reprendre les identifiants de votre configuration locale existante.
#define WIFI_SSID "A_REMPLIR"
#define WIFI_PASS "A_REMPLIR"

// Creer de preference un compte MQTT specifique a chaque tablette.
#define MQTT_USER "tab5-maint-m1"
#define MQTT_PASS "A_REMPLIR"

// PIN locaux : 4 a 8 chiffres, differents. A modifier avant televersement.
#define TECH_PIN "A_MODIFIER"
#define ADMIN_PIN "A_MODIFIER"

// --- Sécurité cryptographique et réseau v2.2 ---
// Certificat CA racine du broker Mosquitto (format PEM).
// Obligatoire en MQTTS. Coller le contenu de broker/certs/ca.crt au format PEM.
#define ROOT_CA_CERT ""

// Remplacer par une cle aleatoire propre a cette tablette avant televersement.
#define LOG_HMAC_KEY ""

// Laisser vide pour desactiver l'option du jeton de redemarrage distant.
#define REMOTE_ACTION_TOKEN ""
