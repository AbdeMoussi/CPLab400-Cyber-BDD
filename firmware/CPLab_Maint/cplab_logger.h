// ============================================================================
// CPLab TAB5 - journal local LittleFS + file d'attente de synchronisation
// Stockage interne : partition Arduino "spiffs" (LittleFS), aucune microSD requise.
// Les evenements restent dans pending.ndjson jusqu'a ACK applicatif du serveur.
//
// Securite v2.2 :
//   - Integrite cryptographique par HMAC-SHA256 (remplace CRC32)
//   - Resolution du blocage tete de ligne (Head-of-Line Blocking) via Dead-Letter Queue (DLQ)
//   - Compaction optimisee par tampon de 512 octets (evite le gel d'affichage)
// ============================================================================
#pragma once

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include <mbedtls/sha256.h>
#include "config.h"

namespace cplog {

static bool ready = false;
static String deviceId, role, historyPath, oldHistoryPath, queuePath, dlqPath;
static uint32_t sequence = 0, bootNumber = 0, lastRetryMs = 0;
static uint32_t pendingOffset = 0, inFlightNextOffset = 0;
static String inFlightId;
static uint8_t inFlightRetries = 0;
static constexpr uint8_t MAX_SYNC_RETRIES = 5; // apres 5 renvois sans ACK (~30s), transfert en DLQ
static uint32_t lastSendMs = 0;
static uint8_t ackSincePersist = 0;
static uint32_t queueDropped = 0;
static uint8_t dropsSincePersist = 0;
static String recent[8];
static uint8_t recentIndex = 0;
static uint8_t recentCount = 0;

// Le profil M5Tab5 par defaut expose une partition SPIFFS d'environ 3,6 Mo.
// La marge garde de la place pour les metadonnees LittleFS et les mises a jour.
static constexpr uint32_t MAX_HISTORY_FILE_BYTES = 520UL * 1024UL;
static constexpr uint32_t MAX_QUEUE_BYTES = 2200UL * 1024UL;
static constexpr uint32_t MAX_QUEUE_TELEMETRY_BYTES = 1650UL * 1024UL;
static constexpr uint32_t MIN_FREE_BYTES = 96UL * 1024UL;

inline String cleanField(String value) {
  value.replace(';', ','); value.replace('\r', ' '); value.replace('\n', ' ');
  value.replace('\t', ' '); value.trim(); return value;
}

// Calcul HMAC-SHA256 conforme RFC 2104 via l'accelerateur materiel mbedTLS
inline String hmacSha256(const String& key, const String& data) {
  uint8_t k[64];
  memset(k, 0, sizeof(k));
  size_t kLen = key.length();
  if (kLen > 64) {
    mbedtls_sha256((const unsigned char*)key.c_str(), kLen, k, 0);
  } else {
    memcpy(k, key.c_str(), kLen);
  }

  uint8_t ipad[64], opad[64];
  for (int i = 0; i < 64; ++i) {
    ipad[i] = k[i] ^ 0x36;
    opad[i] = k[i] ^ 0x5C;
  }

  size_t inLen = 64 + data.length();
  uint8_t* inBuf = (uint8_t*)malloc(inLen);
  if (!inBuf) return String("");
  memcpy(inBuf, ipad, 64);
  memcpy(inBuf + 64, data.c_str(), data.length());

  uint8_t innerHash[32];
  mbedtls_sha256(inBuf, inLen, innerHash, 0);
  free(inBuf);

  uint8_t outBuf[64 + 32];
  memcpy(outBuf, opad, 64);
  memcpy(outBuf + 64, innerHash, 32);

  uint8_t finalHash[32];
  mbedtls_sha256(outBuf, sizeof(outBuf), finalHash, 0);

  static const char hex[] = "0123456789ABCDEF";
  String out;
  out.reserve(64);
  for (uint8_t b : finalHash) {
    out += hex[b >> 4];
    out += hex[b & 0x0F];
  }
  return out;
}

#ifndef LOG_HMAC_KEY
#define LOG_HMAC_KEY ""
#endif
static_assert(sizeof(LOG_HMAC_KEY) > 1, "Configurez LOG_HMAC_KEY dans secrets.h");

inline String getHmacKey() { return String(LOG_HMAC_KEY); }

inline String timestampUtc() {
  time_t now = time(nullptr);
  if (now > 1735689600) {
    struct tm tmUtc;
    if (gmtime_r(&now, &tmUtc)) {
      char b[24];
      snprintf(b, sizeof(b), "%04d-%02d-%02dT%02d:%02d:%02dZ",
               tmUtc.tm_year + 1900, tmUtc.tm_mon + 1, tmUtc.tm_mday,
               tmUtc.tm_hour, tmUtc.tm_min, tmUtc.tm_sec);
      return String(b);
    }
  }
  if (M5.Rtc.isEnabled()) {
    auto dt = M5.Rtc.getDateTime();
    if (dt.date.year >= 2025 && dt.date.year <= 2099 && dt.date.month >= 1 &&
        dt.date.month <= 12 && dt.date.date >= 1 && dt.date.date <= 31 &&
        dt.time.hours <= 23 && dt.time.minutes <= 59 && dt.time.seconds <= 59) {
      char b[24];
      snprintf(b, sizeof(b), "%04d-%02d-%02dT%02d:%02d:%02dZ",
               dt.date.year, dt.date.month, dt.date.date,
               dt.time.hours, dt.time.minutes, dt.time.seconds);
      return String(b);
    }
  }
  return String("UNSYNCED");
}

inline uint64_t totalBytes() { return ready ? LittleFS.totalBytes() : 0; }
inline uint64_t usedBytes()  { return ready ? LittleFS.usedBytes() : 0; }
inline uint64_t freeBytes() {
  if (!ready) return 0;
  uint64_t total = LittleFS.totalBytes(), used = LittleFS.usedBytes();
  return total > used ? total - used : 0;
}
inline uint32_t pendingBytes() {
  if (!ready || !LittleFS.exists(queuePath)) return 0;
  File f = LittleFS.open(queuePath, FILE_READ);
  if (!f) return 0;
  uint32_t n = f.size(); f.close();
  return n > pendingOffset ? n - pendingOffset : 0;
}
inline String fileName() { return historyPath; }
inline String storageName() { return String("FLASH/LittleFS"); }
inline bool isReady() { return ready; }
inline uint32_t currentSequence() { return sequence; }
inline uint32_t currentBoot() { return bootNumber; }
inline uint32_t droppedQueueEvents() { return queueDropped; }

inline void markQueueDropped() {
  queueDropped++;
  if (++dropsSincePersist >= 16) {
    Preferences p; p.begin("cplog", false); p.putUInt("dropped", queueDropped); p.end();
    dropsSincePersist = 0;
  }
}

inline void addRecent(const String& s) {
  recent[recentIndex] = s;
  recentIndex = (recentIndex + 1) % 8;
  if (recentCount < 8) recentCount++;
}
inline uint8_t recentSize() { return recentCount; }
inline String recentAt(uint8_t index) {
  if (index >= recentCount) return String("");
  uint8_t oldest = (recentIndex + 8 - recentCount) % 8;
  return recent[(oldest + index) % 8];
}

inline bool createHistoryFile(const String& p) {
  File f = LittleFS.open(p, FILE_WRITE);
  if (!f) return false;
  f.println("timestamp_utc;uptime_ms;boot;seq;event_id;device;role;event;state;value1;value2;value3;details;hmac_sha256");
  f.flush(); f.close(); return true;
}

inline bool rotateHistoryIfNeeded(size_t extraBytes) {
  if (!LittleFS.exists(historyPath)) return createHistoryFile(historyPath);
  File f = LittleFS.open(historyPath, FILE_READ);
  if (!f) return false;
  uint32_t sz = f.size(); f.close();
  if (sz + extraBytes <= MAX_HISTORY_FILE_BYTES) return true;
  if (LittleFS.exists(oldHistoryPath)) LittleFS.remove(oldHistoryPath);
  if (!LittleFS.rename(historyPath, oldHistoryPath)) return false;
  return createHistoryFile(historyPath);
}

inline bool mountStorage() {
  Preferences fsPrefs;
  fsPrefs.begin("cplog", false);
  bool initialized = fsPrefs.getBool("fsinit", false);
  fsPrefs.end();
  bool mounted = LittleFS.begin(false, "/littlefs", 10, "spiffs");
  if (!mounted && !initialized) {
    mounted = LittleFS.begin(true, "/littlefs", 10, "spiffs");
    if (mounted) {
      fsPrefs.begin("cplog", false);
      fsPrefs.putBool("fsinit", true);
      fsPrefs.end();
    }
  }
  if (!mounted) {
    ready = false;
    return false;
  }
  if (!initialized) {
    fsPrefs.begin("cplog", false);
    fsPrefs.putBool("fsinit", true);
    fsPrefs.end();
  }
  ready = true;
  if (!LittleFS.exists(historyPath) && !createHistoryFile(historyPath)) { ready = false; return false; }
  if (!LittleFS.exists(queuePath)) {
    File q = LittleFS.open(queuePath, FILE_WRITE);
    if (!q) { ready = false; return false; }
    q.close();
  }
  Preferences p;
  p.begin("cplog", true);
  pendingOffset = p.getUInt("ackoff", 0);
  p.end();
  File q = LittleFS.open(queuePath, FILE_READ);
  if (q) {
    if (pendingOffset > q.size()) pendingOffset = 0;
    q.close();
  }
  return true;
}

inline void ensureTrailingNewline(const String& path) {
  File r = LittleFS.open(path, FILE_READ);
  if (!r) return;
  uint32_t size = r.size();
  int last = -1;
  if (size && r.seek(size - 1)) last = r.read();
  r.close();
  if (size && last != '\n') {
    File a = LittleFS.open(path, FILE_APPEND);
    if (a) { a.println(); a.flush(); a.close(); }
  }
}

inline bool appendHistory(const String& row, size_t rowBytes) {
  if (!rotateHistoryIfNeeded(rowBytes)) return false;
  ensureTrailingNewline(historyPath);
  File f = LittleFS.open(historyPath, FILE_APPEND);
  if (!f) return false;
  size_t written = f.print(row);
  size_t lineEnding = f.println();
  f.flush(); f.close();
  return written == rowBytes && lineEnding > 0;
}

inline bool appendQueue(const String& jsonLine, bool critical) {
  if (!ready) return false;
  uint64_t free = freeBytes();
  if (free < MIN_FREE_BYTES) { markQueueDropped(); return false; }
  uint32_t qBytes = pendingBytes();
  if ((!critical && qBytes >= MAX_QUEUE_TELEMETRY_BYTES) || qBytes >= MAX_QUEUE_BYTES) {
    markQueueDropped();
    return false;
  }
  ensureTrailingNewline(queuePath);
  File f = LittleFS.open(queuePath, FILE_APPEND);
  if (!f) { markQueueDropped(); return false; }
  size_t expected = jsonLine.length() + 2;
  size_t written = f.println(jsonLine);
  f.flush(); f.close();
  if (written != expected) { markQueueDropped(); return false; }
  return true;
}

inline bool event(const String& eventName,
                  const String& stateName = String(""),
                  double value1 = 0.0, double value2 = 0.0, double value3 = 0.0,
                  const String& details = String("")) {
  if (!ready) return false;
  ++sequence;
  String ts = timestampUtc();
  String eventId = deviceId + "-" + String(bootNumber) + "-" + String(sequence);
  char n1[24], n2[24], n3[24];
  snprintf(n1, sizeof(n1), "%.3f", value1);
  snprintf(n2, sizeof(n2), "%.3f", value2);
  snprintf(n3, sizeof(n3), "%.3f", value3);

  String base;
  base.reserve(240);
  base += ts; base += ';'; base += String(millis()); base += ';';
  base += String(bootNumber); base += ';'; base += String(sequence); base += ';';
  base += eventId; base += ';'; base += cleanField(deviceId); base += ';';
  base += cleanField(role); base += ';'; base += cleanField(eventName); base += ';';
  base += cleanField(stateName); base += ';'; base += n1; base += ';';
  base += n2; base += ';'; base += n3; base += ';'; base += cleanField(details);
  
  String hmacText = hmacSha256(getHmacKey(), base);
  String csv = base + ";" + hmacText;
  bool historyOk = appendHistory(csv, csv.length());

  JsonDocument d;
  d["event_id"] = eventId;
  d["timestamp_utc"] = ts;
  d["uptime_ms"] = millis();
  d["boot"] = bootNumber;
  d["seq"] = sequence;
  d["device"] = deviceId;
  d["role"] = role;
  d["event"] = eventName;
  d["state"] = stateName;
  d["value1"] = value1;
  d["value2"] = value2;
  d["value3"] = value3;
  d["details"] = details;
  d["hmac"] = hmacText;
  String json; serializeJson(d, json);
  bool critical = eventName != "VIBRATION_SAMPLE" && eventName != "SIMULATION_SAMPLE";
  bool syncDiagnostic = eventName == "SYNC_ACK" || eventName == "SYNC_DLQ";
  bool queueOk = syncDiagnostic || appendQueue(json, critical);

  addRecent(ts.substring(ts.length() >= 8 ? ts.length() - 8 : 0) + " " + eventName + " " + stateName);
  return historyOk && queueOk;
}

inline bool begin(const String& id, const String& roleName) {
  deviceId = cleanField(id); role = cleanField(roleName);
  String safeId = deviceId;
  safeId.replace('/', '_'); safeId.replace(' ', '_');
  historyPath = "/" + safeId + ".csv";
  oldHistoryPath = "/" + safeId + ".old.csv";
  queuePath = "/" + safeId + ".pending.ndjson";
  dlqPath = "/" + safeId + ".dlq.ndjson";

  Preferences p;
  p.begin("cplog", false);
  bootNumber = p.getUInt("boot", 0) + 1;
  queueDropped = p.getUInt("dropped", 0);
  p.putUInt("boot", bootNumber);
  p.end();
  bool ok = mountStorage();
  if (ok) event("BOOT", "START", bootNumber, 0, 0, "littlefs_ready");
  return ok;
}

inline void service() {
  if (ready) return;
  if (millis() - lastRetryMs < 10000) return;
  lastRetryMs = millis();
  if (mountStorage()) event("STORAGE_RECOVERED", "READY", bootNumber, 0, 0, "littlefs_mounted");
}

// Retourne toujours le premier evenement non confirme. Il est renvoye a nouveau
// toutes les 5 s tant que l'ACK applicatif correspondant n'a pas ete recu.
inline bool nextPending(String& id, String& json) {
  if (!ready || inFlightId.length() || !LittleFS.exists(queuePath)) return false;
  File f = LittleFS.open(queuePath, FILE_READ);
  if (!f) return false;
  if (pendingOffset >= f.size()) { f.close(); return false; }
  f.seek(pendingOffset);
  String line = f.readStringUntil('\n');
  inFlightNextOffset = f.position();
  f.close();
  line.trim();
  if (!line.length()) { pendingOffset = inFlightNextOffset; return false; }
  JsonDocument d;
  if (deserializeJson(d, line) || !d["event_id"].is<const char*>()) {
    pendingOffset = inFlightNextOffset;
    return false;
  }
  id = d["event_id"].as<String>();
  json = line;
  inFlightId = id;
  inFlightRetries = 0;
  lastSendMs = millis();
  return true;
}

inline bool resendPending(String& id, String& json) {
  if (!ready || !inFlightId.length() || millis() - lastSendMs < 5000) return false;
  
  inFlightRetries++;
  if (inFlightRetries > MAX_SYNC_RETRIES) {
    // Quarantine le message bloque dans la Dead Letter Queue (DLQ) pour debloquer la file
    File f = LittleFS.open(queuePath, FILE_READ);
    String line = "";
    if (f && f.seek(pendingOffset)) {
      line = f.readStringUntil('\n');
      f.close();
    } else if (f) {
      f.close();
    }
    line.trim();

    bool stored = false;
    if (line.length()) {
      ensureTrailingNewline(dlqPath);
      File dlq = LittleFS.open(dlqPath, FILE_APPEND);
      if (dlq) {
        stored = dlq.println(line) == line.length() + 2;
        dlq.flush();
        dlq.close();
      }
    }

    if (!stored) {
      // Garder l'entree dans la file si la quarantaine n'a pas pu etre ecrite.
      inFlightRetries = MAX_SYNC_RETRIES;
      lastSendMs = millis();
      id = inFlightId;
      json = line;
      return line.length() > 0;
    }

    event("SYNC_DLQ", "RETRY_EXCEEDED", inFlightRetries, 0, 0, inFlightId);

    // On avance pour ne pas bloquer les evenements suivants (anti Head-of-Line Blocking)
    pendingOffset = inFlightNextOffset;
    inFlightId = "";
    inFlightRetries = 0;
    ackSincePersist++;
    if (ackSincePersist >= 10) {
      Preferences p; p.begin("cplog", false); p.putUInt("ackoff", pendingOffset); p.end();
      ackSincePersist = 0;
    }
    return false;
  }

  File f = LittleFS.open(queuePath, FILE_READ);
  if (!f) return false;
  f.seek(pendingOffset);
  json = f.readStringUntil('\n'); f.close(); json.trim();
  if (!json.length()) return false;
  id = inFlightId; lastSendMs = millis();
  return true;
}

inline bool acknowledge(const String& eventId) {
  if (!inFlightId.length() || eventId != inFlightId) return false;
  pendingOffset = inFlightNextOffset;
  inFlightId = "";
  inFlightRetries = 0;
  ackSincePersist++;
  File q = LittleFS.open(queuePath, FILE_READ);
  uint32_t qSize = q ? q.size() : 0;
  if (q) q.close();
  if (pendingOffset >= qSize) {
    if (LittleFS.exists(queuePath)) LittleFS.remove(queuePath);
    File fresh = LittleFS.open(queuePath, FILE_WRITE);
    if (fresh) fresh.close();
    pendingOffset = 0;
    ackSincePersist = 10;
  } else if (pendingOffset > 256UL * 1024UL && pendingOffset > qSize / 2) {
    const String tempPath = queuePath + ".tmp";
    const String backupPath = queuePath + ".bak";
    if (LittleFS.exists(tempPath)) LittleFS.remove(tempPath);
    if (LittleFS.exists(backupPath)) LittleFS.remove(backupPath);
    File src = LittleFS.open(queuePath, FILE_READ);
    File dst = LittleFS.open(tempPath, FILE_WRITE);
    bool copied = false;
    if (src && dst && src.seek(pendingOffset)) {
      uint8_t copyBuf[512];
      while (src.available()) {
        size_t n = src.read(copyBuf, sizeof(copyBuf));
        if (n == 0 || dst.write(copyBuf, n) != n) break;
      }
      dst.flush();
      copied = (dst.size() == qSize - pendingOffset);
    }
    if (src) src.close();
    if (dst) dst.close();
    if (copied && LittleFS.rename(queuePath, backupPath)) {
      if (LittleFS.rename(tempPath, queuePath)) {
        LittleFS.remove(backupPath);
        pendingOffset = 0;
        ackSincePersist = 10;
      } else {
        LittleFS.rename(backupPath, queuePath); // rollback
        if (LittleFS.exists(tempPath)) LittleFS.remove(tempPath);
      }
    } else if (LittleFS.exists(tempPath)) {
      LittleFS.remove(tempPath);
    }
  }
  if (ackSincePersist >= 10) {
    Preferences p; p.begin("cplog", false); p.putUInt("ackoff", pendingOffset); p.end();
    ackSincePersist = 0;
  }
  addRecent(String("ACK ") + eventId);
  return true;
}

} // namespace cplog
