#pragma once

// ============================================================
// RÉSEAU WI-FI
// Utiliser les mêmes valeurs que pour la tablette production
// ============================================================

#define WIFI_SSID "VOTRE_SSID"
#define WIFI_PASS "VOTRE_MOT_DE_PASSE_WIFI"

// Adresse IP du PC sur lequel Mosquitto fonctionne
#define BROKER_HOST "192.168.1.10"
#define BROKER_PORT 1883

// Laisser vide si Mosquitto n'utilise pas d'authentification
#define MQTT_USER "cplab"
#define MQTT_PASS "CHANGE_ME"

// Racine des topics MQTT
#define TOPIC_ROOT "cplab"

// ============================================================
// CONFIGURATION DE LA TABLETTE MAINTENANCE
// ============================================================

// Numéro de la machine surveillée : de 1 à 4
#define MACHINE_NUM 1

// Le nom doit obligatoirement être entre guillemets
#define MACHINE_NAME "Machine 1"

// ============================================================
// CAPTEUR DE VIBRATION
// ============================================================

// GPIO du capteur de vibration
#define VIB_PIN 53

// 1 : le niveau LOW signifie vibration détectée
// 0 : le niveau HIGH signifie vibration détectée
#define VIB_ACTIVE_LOW 1

// Entrée analogique du capteur.
// -1 signifie qu'aucune sortie analogique n'est utilisée.
#define VIB_AO_PIN -1

// ============================================================
// SEUILS DE DÉTECTION
// ============================================================

// En dessous de ce seuil, la machine est considérée arrêtée
#define TH_OFF_DEFAULT 2.0f

// Au-dessus de ce seuil, les vibrations sont excessives
#define TH_HIGH_DEFAULT 20.0f

// Coefficient de variation considéré comme anormal
#define CV_ABNORMAL 0.8f

// Nombre de secondes avant de confirmer un arrêt
#define OFF_CONFIRM_S 3

// Nombre de secondes avant de confirmer une anomalie
#define ABN_CONFIRM_S 3

