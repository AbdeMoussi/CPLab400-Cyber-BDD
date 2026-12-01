// ==================== CPLab_ColorStation - configuration =====================
// Station 4 (end of line): Hall trigger + Tab5 camera colour classification.
#pragma once

#define WIFI_SSID     "VOTRE_SSID"
#define WIFI_PASS     "VOTRE_MOT_DE_PASSE_WIFI"
#define BROKER_HOST   "192.168.1.10"
#define BROKER_PORT   1883
#define MQTT_USER     ""
#define MQTT_PASS     ""
#define TOPIC_ROOT    "cplab"

#define STATION_NAME  "Controle couleur"

// --- Hall sensor that triggers the capture (same wiring as the other stations)
#define HALL_PIN               53
#define HALL_ACTIVE_LOW        true
#define MIN_PIECE_INTERVAL_MS  400
#define CAPTURE_DELAY_MS       250     // delay between magnet detection and photo

// --- Camera (SC2356 on MIPI-CSI). SCCB shares the Tab5 internal I2C bus.
#define USE_CAMERA     1               // 0 = simulation buttons only
#define CAM_I2C_PORT   1               // internal bus used by M5Unified on Tab5 (verify)
#define CAM_SDA        31
#define CAM_SCL        32
#define ROI_PERCENT    20              // central square analysed (% of image height)

// --- Classification
#define UNKNOWN_DIST   0.22f           // max distance to a reference, else UNKNOWN

#define TAKT_DEFAULT_S 20.0f
