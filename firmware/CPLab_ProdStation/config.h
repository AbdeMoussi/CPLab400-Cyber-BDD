#pragma once

// ---------------- Réseau Wi-Fi ----------------
#define WIFI_SSID "VOTRE_SSID"
#define WIFI_PASS "VOTRE_MOT_DE_PASSE_WIFI"

// Adresse IP du PC qui exécute Mosquitto
#define BROKER_HOST "192.168.1.10"
#define BROKER_PORT 1883

// Laisser vide si Mosquitto autorise les connexions anonymes
#define MQTT_USER "cplab"
#define MQTT_PASS "CHANGE_ME"

#define TOPIC_ROOT "cplab"

// ---------------- Station de production ----------------
#define STATION_NUM 1
#define STATION_NAME "Poste 1"

// Entrée du capteur Hall
#define HALL_PIN 53
#define HALL_ACTIVE_LOW 1

// Temps minimal entre deux pièces
#define MIN_PIECE_INTERVAL_MS 500

// Valeurs par défaut
#define TAKT_DEFAULT_S 10.0f
#define WIP_MAX_DEFAULT 3
