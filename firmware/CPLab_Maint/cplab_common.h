// ============================================================================
//  CPLab Tracking - common layer shared by every Tab5 role
//  Festo CP Lab 400 "smartphone cases" line - Production & Maintenance tracking
//
//  Board   : M5Stack Tab5 (ESP32-P4 + ESP32-C6 for Wi-Fi), m5stack esp32 core 3.2.x
//  Libs    : M5Unified, M5GFX, PubSubClient (Nick O'Leary), ArduinoJson 7.x
//
//  This file is IDENTICAL in every sketch folder. Edit it once, copy it everywhere.
//
//  Securite v2.2 :
//    - Support complet MQTTS (TLS chiffré via WiFiClientSecure sur port 8883)
//    - Authentification obligatoire pour la commande remote reboot (PIN ou token)
//    - Synchronisation differee avec detection DLQ (Dead Letter Queue)
//    - Integrite cryptographique des journaux locaux HMAC-SHA256
// ============================================================================
#pragma once
#include <M5Unified.h>
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <WiFi.h>
#include "config.h"
#if USE_TLS
#include <WiFiClientSecure.h>
#endif
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <time.h>
#include "cplab_logger.h"

#ifndef FW_VERSION
#define FW_VERSION "2.2.0"
#endif

// --- Tab5: SDIO link between ESP32-P4 and the ESP32-C6 Wi-Fi co-processor ---
#define SDIO2_CLK GPIO_NUM_12
#define SDIO2_CMD GPIO_NUM_13
#define SDIO2_D0  GPIO_NUM_11
#define SDIO2_D1  GPIO_NUM_10
#define SDIO2_D2  GPIO_NUM_9
#define SDIO2_D3  GPIO_NUM_8
#define SDIO2_RST GPIO_NUM_15

// ============================================================================
//  UI palette & helpers  (no accented characters: GFX free fonts are ASCII)
// ============================================================================
namespace ui {
constexpr uint16_t c565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
constexpr uint16_t BG    = c565(230, 233, 236);  // anodised aluminium
constexpr uint16_t PANEL = c565(255, 255, 255);
constexpr uint16_t INK   = c565(22, 33, 43);
constexpr uint16_t MUTED = c565(96, 108, 118);
constexpr uint16_t LINE  = c565(196, 202, 208);
constexpr uint16_t BLUE  = c565(10, 138, 208);   // Festo-like blue
constexpr uint16_t GREEN = c565(31, 157, 85);
constexpr uint16_t AMBER = c565(232, 163, 23);
constexpr uint16_t RED   = c565(207, 59, 59);
constexpr uint16_t GREY  = c565(140, 150, 159);
constexpr uint16_t WHITE = c565(255, 255, 255);

int W = 1280, H = 720;
constexpr int HEADER_H = 72;

struct Button {
  int x, y, w, h;
  const char* label;
  uint16_t color;
  bool contains(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
  void draw(bool active = false) const {
    uint16_t bg = active ? INK : color;
    M5.Display.fillRoundRect(x, y, w, h, 10, bg);
    M5.Display.setFont(&fonts::FreeSansBold12pt7b);
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(WHITE, bg);
    M5.Display.setTextDatum(middle_center);
    M5.Display.drawString(label, x + w / 2, y + h / 2);
  }
};

inline void panel(int x, int y, int w, int h, const char* title = nullptr) {
  M5.Display.fillRoundRect(x, y, w, h, 8, PANEL);
  M5.Display.drawRoundRect(x, y, w, h, 8, LINE);
  if (title) {
    M5.Display.setFont(&fonts::FreeSans12pt7b);
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(MUTED, PANEL);
    M5.Display.setTextDatum(top_left);
    M5.Display.drawString(title, x + 16, y + 12);
  }
}

inline void text(const String& s, int x, int y, const lgfx::IFont* f, uint16_t fg, uint16_t bg,
                 textdatum_t datum = top_left, float size = 1.0f) {
  M5.Display.setFont(f);
  M5.Display.setTextSize(size);
  M5.Display.setTextColor(fg, bg);
  M5.Display.setTextDatum(datum);
  M5.Display.drawString(s, x, y);
  M5.Display.setTextSize(1);
}
}  // namespace ui

// ============================================================================
//  Network layer
// ============================================================================
namespace cp {

#if USE_TLS
WiFiClientSecure net;
#else
WiFiClient net;
#endif
PubSubClient mqtt(net);

// The connection task owns mqtt and net until it posts its result.
enum class MqttConnectState { Idle, Running, Connected, Failed };
std::atomic<MqttConnectState> mqttConnectState{MqttConnectState::Idle};
bool brokerChangePending = false;

inline bool mqttConnected() {
  return mqttConnectState.load() == MqttConnectState::Idle && mqtt.connected();
}

String devId, devRole, devGroup, devTitle;

// hooks set by each sketch
void (*onMessage)(const String& topic, const String& payload) = nullptr;
void (*onSubscribe)() = nullptr;
void (*onAction)(JsonDocument& d) = nullptr;

// Hook pour verification d'authentification admin a distance (fourni par cplab_security.h)
bool (*onVerifyAdminCredentials)(const String& pin, const String& token) = nullptr;

bool requestRedraw = false;     // sketch must redraw the full screen when true
bool secureModalOpen = false;
bool customModalOpen = false;
uint32_t identifyUntil = 0;

struct Overlay {
  String text, from, level;
  uint32_t until = 0;
  bool visible = false, dirty = false;
} ov;

uint32_t lastWifiTry = 0, lastMqttTry = 0, lastHb = 0;

// ----------------------------------------------------------------------------
//  Broker IP settings - editable from the tablet, persisted in NVS
// ----------------------------------------------------------------------------
Preferences cfgPrefs;
char brokerHost[32];            // configured broker shown in the UI
char activeBrokerHost[32];      // stable while PubSubClient uses this address
bool settingsOpen = false;      // IP settings modal open?
String ipInput;                 // buffer being typed on the on-screen keypad
ui::Button ipSettingsBtn{0, 0, 0, 0, "IP", ui::GREY};
void (*onIpSettingsRequested)() = nullptr; // role sketch must protect this with Admin PIN

inline void loadBrokerHost() {
  cfgPrefs.begin("cplab", true);                       // read-only
  String saved = cfgPrefs.getString("brokerIp", BROKER_HOST);
  cfgPrefs.end();
  saved.toCharArray(brokerHost, sizeof(brokerHost));
}

inline bool isValidIp(const String& s) {
  int parts = 0, val = -1, digits = 0;
  for (size_t i = 0; i <= s.length(); i++) {
    bool atEnd = (i == s.length());
    char ch = atEnd ? '.' : s[i];
    if (ch == '.') {
      if (digits == 0 || digits > 3 || val < 0 || val > 255) return false;
      parts++; val = -1; digits = 0;
    } else if (isDigit(ch)) {
      val = (val < 0 ? 0 : val) * 10 + (ch - '0');
      digits++;
    } else {
      return false;
    }
  }
  return parts == 4;
}

inline void applyBrokerHost(const String& ip) {
  ip.toCharArray(brokerHost, sizeof(brokerHost));
  cfgPrefs.begin("cplab", false);                      // read/write
  cfgPrefs.putString("brokerIp", ip);
  cfgPrefs.end();
  brokerChangePending = true;
}

inline String topic(const String& sub) { return String(TOPIC_ROOT) + "/" + sub; }

inline bool publish(const String& sub, const String& payload, bool retain = false) {
  if (!mqttConnected() || brokerChangePending) return false;
  return mqtt.publish(topic(sub).c_str(), payload.c_str(), retain);
}
inline bool publishJson(const String& sub, JsonDocument& d, bool retain = false) {
  String s;
  serializeJson(d, s);
  return publish(sub, s, retain);
}
inline void subscribe(const String& sub) { mqtt.subscribe(topic(sub).c_str(), 1); }

inline bool canDraw() { return !ov.visible && !settingsOpen && !secureModalOpen && !customModalOpen; }

void heartbeat() {
  JsonDocument d;
  d["id"] = devId;
  d["role"] = devRole;
  d["group"] = devGroup;
  d["title"] = devTitle;
  d["ip"] = WiFi.localIP().toString();
  d["rssi"] = WiFi.RSSI();
  d["up"] = millis() / 1000;
  d["fw"] = FW_VERSION;
  d["tls"] = (USE_TLS != 0);
  d["heap"] = ESP.getFreeHeap();
  d["storage_ok"] = cplog::isReady();
  d["storage"] = cplog::storageName();
  d["log_file"] = cplog::fileName();
  d["log_seq"] = cplog::currentSequence();
  d["storage_free_bytes"] = cplog::freeBytes();
  d["pending_sync_bytes"] = cplog::pendingBytes();
  d["queue_dropped"] = cplog::droppedQueueEvents();
  publishJson("hb/" + devId, d);
}

void callback(char* t, byte* p, unsigned int n) {
  if (n > 1500) {
    cplog::event("MQTT_PAYLOAD_REJECTED", "TOO_LARGE", n, 1500, 0, "callback_limit");
    return;
  }
  String tp(t), pl;
  pl.reserve(n);
  for (unsigned i = 0; i < n; i++) pl += (char)p[i];

  const String cmdPrefix = topic("cmd/");
  if (tp.startsWith(cmdPrefix)) {
    String sub = tp.substring(cmdPrefix.length());
    int slash = sub.indexOf('/');
    if (slash < 0) return;
    String target = sub.substring(0, slash);
    String kind = sub.substring(slash + 1);

    const bool directTarget = (target == devId);
    const bool broadcastMessage = ((target == "all" || target == devGroup) && kind == "msg");
    if (!directTarget && !broadcastMessage) return;

    JsonDocument d;
    bool bad = deserializeJson(d, pl) != DeserializationError::Ok;
    if (kind == "sync_ack" && directTarget && !bad) {
      String eventId = d["event_id"] | "";
      if (eventId.length() && cplog::acknowledge(eventId))
        cplog::event("SYNC_ACK", "CONFIRMED", 0, 0, 0, eventId);
    } else if (kind == "msg") {
      uint32_t dur = 15;
      if (bad) { ov.text = pl; ov.from = "Superviseur"; ov.level = "info"; }
      else {
        ov.text  = d["text"]  | "";
        ov.from  = d["from"]  | "Superviseur";
        ov.level = d["level"] | "info";
        dur      = d["duration"] | 15;
      }
      if (ov.text.length() > 300) ov.text = ov.text.substring(0, 300);
      if (ov.level != "info" && ov.level != "warn" && ov.level != "alarm") ov.level = "info";
      if (dur < 1) dur = 1;
      if (dur > 600) dur = 600;
      ov.until = millis() + dur * 1000UL;
      ov.visible = true;
      ov.dirty = true;
      M5.Speaker.tone(ov.level == "alarm" ? 2600 : 1800, 150);
      JsonDocument a;
      a["id"] = devId;
      a["text"] = ov.text;
      publishJson("ack/" + devId, a);
    } else if (kind == "action" && !bad) {
      String cmd = d["cmd"] | "";
      if (cmd == "reboot") {
        // Commande reboot distante securisee : authentification requise
        String pin = d["pin"] | "";
        String token = d["token"] | "";
        bool authOk = false;
        if (onVerifyAdminCredentials) {
          authOk = onVerifyAdminCredentials(pin, token);
        }
#ifdef REMOTE_ACTION_TOKEN
        if (!authOk && token.length() > 0 && token == REMOTE_ACTION_TOKEN) {
          authOk = true;
        }
#endif
        if (authOk) {
          cplog::event("REMOTE_ACTION", "REBOOT_AUTH", 0, 0, 0, "authorized_by_admin");
          delay(300); ESP.restart();
        } else {
          cplog::event("SECURITY_ALERT", "UNAUTH_REBOOT", 0, 0, 0,
                       (pin.length() || token.length()) ? "bad_credentials" : "missing_credentials");
        }
      }
      else if (cmd == "identify") {
        cplog::event("REMOTE_ACTION", "IDENTIFY", 5, 0, 0, "device_topic");
        identifyUntil = millis() + 5000;
      }
      else if (onAction) onAction(d);
    }
    return;
  }
  if (onMessage) onMessage(tp, pl);
}

void begin(const String& id, const String& role, const String& group, const String& title) {
  devId = id; devRole = role; devGroup = group; devTitle = title;
  WiFi.setPins(SDIO2_CLK, SDIO2_CMD, SDIO2_D0, SDIO2_D1, SDIO2_D2, SDIO2_D3, SDIO2_RST);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  lastWifiTry = millis();
  loadBrokerHost();

#if USE_TLS
  #ifdef ROOT_CA_CERT
  if (strlen(ROOT_CA_CERT) > 50 && strstr(ROOT_CA_CERT, "BEGIN CERTIFICATE")) {
    net.setCACert(ROOT_CA_CERT);
  } else {
    net.setInsecure();
  }
  #else
  net.setInsecure();
  #endif
#endif

  strcpy(activeBrokerHost, brokerHost);
  mqtt.setServer(activeBrokerHost, BROKER_PORT);
  mqtt.setCallback(callback);
  mqtt.setBufferSize(2048);
  mqtt.setKeepAlive(15);
  net.setTimeout(1);
  mqtt.setSocketTimeout(1);
}

void connectMqtt(void*) {
  net.setTimeout(1);
  mqtt.setSocketTimeout(1);
  bool connected;
  {
    String clientId = devId + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    String will = topic("status/" + devId);
    const char* user = MQTT_USER[0] ? MQTT_USER : nullptr;
    const char* password = MQTT_PASS[0] ? MQTT_PASS : nullptr;
    connected = mqtt.connect(clientId.c_str(), user, password,
                                        will.c_str(), 1, true, "offline");
  }
  mqttConnectState.store(connected ? MqttConnectState::Connected : MqttConnectState::Failed);
  vTaskDelete(nullptr);
}

void loop() {
  static bool previousWifi = false;
  static bool previousMqtt = false;
  static bool transitionInitialized = false;
  static bool ntpRequested = false;
  static bool rtcSynced = false;

  const bool wifiNow = (WiFi.status() == WL_CONNECTED);
  const bool mqttNow = mqttConnected();
  if (!transitionInitialized) {
    previousWifi = wifiNow;
    previousMqtt = mqttNow;
    transitionInitialized = true;
  } else {
    if (wifiNow != previousWifi) {
      cplog::event(wifiNow ? "WIFI_CONNECTED" : "WIFI_DISCONNECTED",
                   wifiNow ? "UP" : "DOWN", WiFi.RSSI(), 0, 0,
                   wifiNow ? WiFi.localIP().toString() : "link_lost");
      previousWifi = wifiNow;
    }
    if (mqttNow != previousMqtt) {
      cplog::event(mqttNow ? "MQTT_CONNECTED" : "MQTT_DISCONNECTED",
                   mqttNow ? (USE_TLS ? "UP_TLS" : "UP_PLAINTEXT") : "DOWN",
                   0, 0, 0, String(brokerHost) + ":" + String(BROKER_PORT));
      previousMqtt = mqttNow;
    }
  }

  if (!wifiNow) {
    if (millis() - lastWifiTry > 8000) {
      lastWifiTry = millis();
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
    return;
  }

  if (!ntpRequested) {
    configTime(0, 0, "pool.ntp.org", "time.cloudflare.com", "time.google.com");
    ntpRequested = true;
  }
  if (!rtcSynced) {
    time_t now = time(nullptr);
    if (now > 1735689600) {
      struct tm* utc = gmtime(&now);
      if (utc) {
        M5.Rtc.setDateTime(utc);
        cplog::event("TIME_SYNC", "NTP", now, 0, 0, "rtc_updated_utc");
        rtcSynced = true;
      }
    }
  }

  const auto connectState = mqttConnectState.load();
  if (connectState == MqttConnectState::Running) return;

  if (brokerChangePending) {
    mqtt.disconnect();
    strcpy(activeBrokerHost, brokerHost);
    mqtt.setServer(activeBrokerHost, BROKER_PORT);
    brokerChangePending = false;
    lastMqttTry = millis() - 10001;
  } else if (connectState != MqttConnectState::Idle) {
    lastMqttTry = millis();
    mqttConnectState.store(MqttConnectState::Idle);
    if (connectState == MqttConnectState::Connected && mqttConnected()) {
      net.setTimeout(3);
      mqtt.setSocketTimeout(3);
      mqtt.publish(topic("status/" + devId).c_str(), "online", true);
      subscribe("cmd/all/msg");
      subscribe("cmd/" + devGroup + "/msg");
      subscribe("cmd/" + devId + "/#");
      if (onSubscribe) onSubscribe();
      heartbeat();
      lastHb = millis();
    }
  }
  mqttConnectState.store(MqttConnectState::Idle);

  if (!mqttConnected()) {
    if (millis() - lastMqttTry > 10000) {
      lastMqttTry = millis();
      mqttConnectState.store(MqttConnectState::Running);
      if (xTaskCreate(connectMqtt, "cplab-mqtt", 8192, nullptr, 1, nullptr) != pdPASS) {
        mqttConnectState.store(MqttConnectState::Idle);
      }
    }
    return;
  }
  mqtt.loop();

  static uint32_t lastQueueProbe = 0;
  if (millis() - lastQueueProbe >= 250) {
    lastQueueProbe = millis();
    String eventId, payload;
    bool hasNext = cplog::nextPending(eventId, payload);
    if (!hasNext) hasNext = cplog::resendPending(eventId, payload);
    if (hasNext) publish("sync/" + devId + "/event", payload, false);
  }
  if (millis() - lastHb > 10000) { lastHb = millis(); heartbeat(); }
}

// ----------------------------------------------------------------------------
//  Header with Wi-Fi / MQTT indicators + IP settings button
// ----------------------------------------------------------------------------
int lastLink = -1;
inline int linkState() {
  return (WiFi.status() == WL_CONNECTED ? 1 : 0) |
         (mqttConnected() ? 2 : 0) |
         (cplog::isReady() ? 4 : 0);
}

void drawLink() {
  int s = linkState();
  int x = ui::W - 390;
  M5.Display.fillRect(x, 0, 390, ui::HEADER_H, ui::INK);
  M5.Display.fillCircle(x + 18, 36, 9, (s & 1) ? ui::GREEN : ui::RED);
  ui::text("WiFi", x + 34, 36, &fonts::FreeSans12pt7b, ui::WHITE, ui::INK, middle_left);
  M5.Display.fillCircle(x + 142, 36, 9, (s & 2) ? ui::GREEN : ui::RED);
  ui::text(USE_TLS ? "MQTTS" : "MQTT", x + 158, 36, &fonts::FreeSans12pt7b, ui::WHITE, ui::INK, middle_left);
  M5.Display.fillCircle(x + 272, 36, 9, (s & 4) ? ui::GREEN : ui::RED);
  ui::text("FLASH", x + 288, 36, &fonts::FreeSans12pt7b, ui::WHITE, ui::INK, middle_left);
  lastLink = s;
}

void drawHeader(const String& title, const String& sub) {
  M5.Display.fillRect(0, 0, ui::W, ui::HEADER_H, ui::INK);
  ui::text(title, 24, 36, &fonts::FreeSansBold18pt7b, ui::WHITE, ui::INK, middle_left);
  M5.Display.setFont(&fonts::FreeSansBold18pt7b);
  int tw = M5.Display.textWidth(title);
  ui::text(sub, 24 + tw + 28, 38, &fonts::FreeSans12pt7b, ui::c565(170, 190, 205), ui::INK, middle_left);
  drawLink();
  if (!customModalOpen) {
    ipSettingsBtn = ui::Button{ui::W - 480, 10, 90, 52, "IP", ui::GREY};
    ipSettingsBtn.draw();
  } else {
    ipSettingsBtn = ui::Button{0, 0, 0, 0, "IP", ui::GREY};
  }
}

// ----------------------------------------------------------------------------
//  Supervisor message overlay (tap to close, auto-close after duration)
// ----------------------------------------------------------------------------
void drawOverlay() {
  uint16_t c = ov.level == "alarm" ? ui::RED : ov.level == "warn" ? ui::AMBER : ui::BLUE;
  int w = 900, h = 360, x = (ui::W - w) / 2, y = (ui::H - h) / 2;
  M5.Display.fillRoundRect(x - 6, y - 6, w + 12, h + 12, 16, ui::INK);
  M5.Display.fillRoundRect(x, y, w, h, 12, ui::PANEL);
  M5.Display.fillRoundRect(x, y, w, 56, 12, c);
  M5.Display.fillRect(x, y + 44, w, 12, c);
  ui::text(ov.from, x + 24, y + 28, &fonts::FreeSansBold18pt7b, ui::WHITE, c, middle_left);
  M5.Display.setFont(&fonts::FreeSans12pt7b);
  int tw = M5.Display.textWidth(ov.from);
  ui::text("(" + ov.level + ")", x + 24 + tw + 16, y + 30, &fonts::FreeSans12pt7b, ui::c565(230, 240, 250), c, middle_left);

  M5.Display.setFont(&fonts::FreeSans18pt7b);
  M5.Display.setTextSize(1);
  M5.Display.setTextColor(ui::INK, ui::PANEL);
  M5.Display.setTextDatum(top_left);
  int maxChars = 40;
  int startY = y + 80;
  for (size_t i = 0; i < ov.text.length(); i += maxChars) {
    String line = ov.text.substring(i, min((size_t)(i + maxChars), ov.text.length()));
    M5.Display.drawString(line, x + 24, startY);
    startY += 36;
    if (startY > y + h - 70) break;
  }
  ui::text("Appuyer sur l'ecran pour fermer", x + w / 2, y + h - 28, &fonts::FreeSans12pt7b, ui::MUTED, ui::PANEL, middle_center);
}

inline bool overlayTouch() {
  if (!ov.visible) return false;
  ov.visible = false;
  requestRedraw = true;
  return true;
}

// ----------------------------------------------------------------------------
//  Broker IP settings keypad layout
// ----------------------------------------------------------------------------
struct SettingsLayout {
  int x, y, w, h;
  int fx, fy, fw, fh;
  ui::Button keys[14];
};

inline SettingsLayout computeSettingsLayout() {
  SettingsLayout L;
  L.w = 560; L.h = 580;
  L.x = (ui::W - L.w) / 2;
  L.y = (ui::H - L.h) / 2;
  L.fx = L.x + 24; L.fy = L.y + 74;
  L.fw = L.w - 48; L.fh = 60;

  const int gap = 14;
  int kw = (L.fw - 2 * gap) / 3;
  int kh = 56;
  int ky = L.fy + L.fh + 20;
  static const char* labels[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", "DEL"};
  for (int i = 0; i < 12; i++) {
    int col = i % 3, row = i / 3;
    uint16_t c = (i == 11) ? ui::AMBER : ui::GREY;
    L.keys[i] = ui::Button{L.fx + col * (kw + gap), ky + row * (kh + gap), kw, kh, labels[i], c};
  }
  int by2 = ky + 4 * (kh + gap);
  int bw = (L.fw - gap) / 2;
  L.keys[12] = ui::Button{L.fx, by2, bw, 60, "Valider", ui::GREEN};
  L.keys[13] = ui::Button{L.fx + bw + gap, by2, bw, 60, "Annuler", ui::RED};
  return L;
}

void drawSettingsScreen() {
  SettingsLayout L = computeSettingsLayout();
  M5.Display.fillRoundRect(L.x - 6, L.y - 6, L.w + 12, L.h + 12, 16, ui::INK);
  M5.Display.fillRoundRect(L.x, L.y, L.w, L.h, 12, ui::PANEL);
  M5.Display.fillRoundRect(L.x, L.y, L.w, 56, 12, ui::BLUE);
  M5.Display.fillRect(L.x, L.y + 44, L.w, 12, ui::BLUE);
  ui::text("Adresse IP du broker MQTT", L.x + 24, L.y + 28, &fonts::FreeSansBold18pt7b, ui::WHITE, ui::BLUE, middle_left);

  M5.Display.fillRoundRect(L.fx, L.fy, L.fw, L.fh, 8, ui::BG);
  M5.Display.drawRoundRect(L.fx, L.fy, L.fw, L.fh, 8, ui::LINE);
  bool empty = ipInput.length() == 0;
  String shown = empty ? String("ex: 192.168.1.50") : ipInput;
  ui::text(shown, L.fx + 20, L.fy + L.fh / 2, &fonts::FreeSansBold18pt7b,
            empty ? ui::MUTED : ui::INK, ui::BG, middle_left);

  for (int i = 0; i < 14; i++) L.keys[i].draw();

  ui::text("IP actuelle : " + String(brokerHost), L.x + 24, L.y + L.h - 16,
            &fonts::FreeSans12pt7b, ui::MUTED, ui::PANEL, bottom_left);
}

bool handleSettingsTouch(int px, int py) {
  SettingsLayout L = computeSettingsLayout();
  for (int i = 0; i < 14; i++) {
    if (!L.keys[i].contains(px, py)) continue;
    if (i < 9) {
      if (ipInput.length() < 15) ipInput += L.keys[i].label;
    } else if (i == 9) {
      if (ipInput.length() < 15) ipInput += ".";
    } else if (i == 10) {
      if (ipInput.length() < 15) ipInput += "0";
    } else if (i == 11) {
      if (ipInput.length()) ipInput.remove(ipInput.length() - 1);
    } else if (i == 12) {
      if (isValidIp(ipInput)) {
        applyBrokerHost(ipInput);
        settingsOpen = false;
        requestRedraw = true;
        M5.Speaker.tone(1400, 80);
        return true;
      } else {
        M5.Speaker.tone(300, 200);
      }
    } else {
      settingsOpen = false;
      requestRedraw = true;
      return true;
    }
    break;
  }
  if (settingsOpen) drawSettingsScreen();
  return true;
}

inline bool globalTouch(int px, int py) {
  if (ov.visible) return overlayTouch();
  if (settingsOpen) return handleSettingsTouch(px, py);
  if (ipSettingsBtn.contains(px, py)) {
    if (onIpSettingsRequested) onIpSettingsRequested();
    return true;
  }
  return false;
}

void service() {
  if (ov.visible && ov.dirty) { drawOverlay(); ov.dirty = false; }
  if (ov.visible && millis() > ov.until) { ov.visible = false; requestRedraw = true; }
  static bool idOn = false;
  bool idNow = millis() < identifyUntil;
  if (idNow && canDraw()) {
    uint16_t c = ((millis() / 300) % 2) ? ui::BLUE : ui::AMBER;
    for (int i = 0; i < 8; i++) M5.Display.drawRect(i, ui::HEADER_H + i, ui::W - 2 * i, ui::H - ui::HEADER_H - 2 * i, c);
    idOn = true;
  } else if (idOn && !idNow) { idOn = false; requestRedraw = true; }
  if (linkState() != lastLink && canDraw()) drawLink();
}

void initDisplay() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(3);
  ui::W = M5.Display.width();
  ui::H = M5.Display.height();
  M5.Touch.setHoldThresh(1500);
  M5.Speaker.setVolume(120);
  M5.Display.fillScreen(ui::BG);
}
}  // namespace cp

#include "cplab_security.h"