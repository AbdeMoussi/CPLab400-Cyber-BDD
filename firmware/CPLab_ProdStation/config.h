#pragma once
#include "secrets.h"

// Sécurité réseau : 1 = MQTTS (TLS chiffré, port 8883), 0 = MQTT en clair (port 1883)
#ifndef USE_TLS
#define USE_TLS 1
#endif

// Adresse IP du PC qui heberge Mosquitto. Modifiable aussi depuis l'ecran IP.
#define BROKER_HOST "192.168.1.10"

#ifndef BROKER_PORT
#if USE_TLS
#define BROKER_PORT 8883
#else
#define BROKER_PORT 1883
#endif
#endif

#define TOPIC_ROOT "cplab"

// ---------------- Station de production ----------------
#define STATION_NUM 1
#define STATION_NAME "Poste 1"
#define HALL_PIN 53
#define HALL_ACTIVE_LOW 1
#define MIN_PIECE_INTERVAL_MS 500
#define TAKT_DEFAULT_S 10.0f
#define WIP_MAX_DEFAULT 3
