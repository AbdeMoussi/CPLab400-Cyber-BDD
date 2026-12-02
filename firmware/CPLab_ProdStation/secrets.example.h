#pragma once
// A REMPLIR localement. Ne jamais publier ce fichier dans Git.
// Reprendre les identifiants de votre configuration locale existante.
#define WIFI_SSID "A_REMPLIR"
#define WIFI_PASS "A_REMPLIR"

// Creer de preference un compte MQTT specifique a chaque tablette.
#define MQTT_USER "tab5-prod-st1"
#define MQTT_PASS "A_REMPLIR"

// PIN locaux : 4 a 8 chiffres, differents. A modifier avant televersement.
#define TECH_PIN "A_MODIFIER"
#define ADMIN_PIN "A_MODIFIER"

// --- Sécurité cryptographique et réseau v2.2 ---
// Certificat CA racine du broker Mosquitto (format PEM).
// Si laisse vide ou "INSECURE", le chiffrement TLS s'active en mode setInsecure()
// (chiffrement complet sans verification d'autorite pour banc d'essai de TP).
#define ROOT_CA_CERT ""

// Clé secrète pour le calcul du HMAC-SHA256 des journaux d'audit locaux (inviolabilité)
#define LOG_HMAC_KEY "CPLab-Secret-HMAC-Key-v2.1"

// Token secret pour les commandes d'administration distantes (ex: reboot authentifié)
#define REMOTE_ACTION_TOKEN "CPLab-Admin-Token-2026"
