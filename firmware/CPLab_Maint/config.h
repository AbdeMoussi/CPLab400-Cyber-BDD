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

// ---------------- Configuration de la tablette maintenance ----------------
#define MACHINE_NUM 1
#define MACHINE_NAME "Machine 1"

// Capteur de vibration
#define VIB_PIN 53
#define VIB_ACTIVE_LOW 1
#define VIB_AO_PIN -1

// Seuils de detection
#define TH_OFF_DEFAULT 2.0f
#define TH_HIGH_DEFAULT 20.0f
#define CV_ABNORMAL 0.8f
#define OFF_CONFIRM_S 3
#define ABN_CONFIRM_S 3
