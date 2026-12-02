// ============================================================================
// CPLab TAB5 - authentification locale par action (technicien / administrateur)
// Le PIN n'ouvre pas une session permanente : chaque action sensible le redemande.
//
// Securite v2.2 :
//   - Zeroisation securisee des PINs en memoire RAM (anti dump RAM)
//   - Validation d'authentification distante pour les actions critiques (ex: reboot)
//   - Hachage SHA-256 avec sel materiel et comparaison en temps constant
// ============================================================================
#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include <mbedtls/sha256.h>
#include "config.h"

#ifndef TECH_PIN
#define TECH_PIN "0000"
#endif
#ifndef ADMIN_PIN
#define ADMIN_PIN "9999"
#endif

namespace auth {
enum Role : uint8_t { TECHNICIAN = 1, ADMINISTRATOR = 2 };
using Callback = void (*)();

static bool opened = false;
static bool configurationError = false;
static String deviceId, enteredPin, actionLabel, errorText;
static Role requiredRole = TECHNICIAN;
static Callback successCallback = nullptr;
static uint8_t failedAttempts = 0;
static uint32_t blockedUntil = 0;
static bool persistedLockout = false;
static constexpr uint8_t MAX_ATTEMPTS = 5;
static constexpr uint32_t LOCKOUT_MS = 60000;

inline bool pinLooksConfigured(const char* pin) {
  if (!pin) return false;
  size_t n = strlen(pin);
  if (n < 4 || n > 8 || strcmp(pin, "A_MODIFIER") == 0 ||
      strcmp(pin, "CHANGE_ME") == 0 || strcmp(pin, "0000") == 0) return false;
  for (size_t i = 0; i < n; ++i) if (pin[i] < '0' || pin[i] > '9') return false;
  return true;
}

inline String digest(const String& pin) {
  String material = String("CPLab-TAB5-LOCAL-AUTH-v1|") + deviceId + "|" + pin;
  uint8_t hash[32];
  mbedtls_sha256((const unsigned char*)material.c_str(), material.length(), hash, 0);
  static const char hex[] = "0123456789ABCDEF";
  String out; out.reserve(64);
  for (uint8_t b : hash) { out += hex[b >> 4]; out += hex[b & 0x0F]; }
  return out;
}

inline bool secureEqual(const String& a, const String& b) {
  if (a.length() != b.length()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.length(); ++i) diff |= (uint8_t)a[i] ^ (uint8_t)b[i];
  return diff == 0;
}

inline void wipeMemory(String& s) {
  if (s.length() > 0) {
    volatile char* p = (volatile char*)s.c_str();
    for (size_t i = 0; i < s.length(); ++i) p[i] = 0;
  }
  s = "";
}

inline void begin(const String& id) {
  deviceId = id;
  configurationError = !pinLooksConfigured(TECH_PIN) || !pinLooksConfigured(ADMIN_PIN) ||
                       secureEqual(digest(String(TECH_PIN)), digest(String(ADMIN_PIN)));
  Preferences p;
  p.begin("auth", false);
  failedAttempts = p.getUChar("fails", 0);
  persistedLockout = p.getBool("lock", false);
  p.end();
  if (persistedLockout) blockedUntil = millis() + LOCKOUT_MS;
  if (configurationError) {
    cplog::event("SECURITY_CONFIG_ERROR", "PIN", 0, 0, 0,
                 "configure_distinct_4_to_8_digit_tech_and_admin_pins_in_secrets_h");
  }

  // Raccordement avec le validateur d'administration a distance de cplab_common.h
  cp::onVerifyAdminCredentials = [](const String& pin, const String& token) -> bool {
#ifdef REMOTE_ACTION_TOKEN
    if (token.length() > 0 && token == REMOTE_ACTION_TOKEN) return true;
#endif
    if (pin.length() >= 4 && pinLooksConfigured(ADMIN_PIN)) {
      String supplied = digest(pin);
      if (secureEqual(supplied, digest(String(ADMIN_PIN)))) return true;
    }
    return false;
  };
}

inline bool isOpen() { return opened; }
inline bool isConfigured() { return !configurationError; }
inline void service() {
  if (blockedUntil && (int32_t)(millis() - blockedUntil) >= 0) {
    blockedUntil = 0; persistedLockout = false;
    Preferences p; p.begin("auth", false); p.putBool("lock", false); p.end();
  }
}

inline void closeDialog() {
  opened = false;
  wipeMemory(enteredPin);
  successCallback = nullptr;
  cp::secureModalOpen = false;
  cp::requestRedraw = true;
}

inline void draw();

inline void request(Role role, const String& label, Callback callback) {
  requiredRole = role;
  actionLabel = label;
  successCallback = callback;
  wipeMemory(enteredPin);
  errorText = "";
  opened = true;
  cp::secureModalOpen = true;
  if (configurationError) errorText = "PIN non configure : modifier TECH_PIN et ADMIN_PIN dans secrets.h";
  if (blockedUntil && (int32_t)(millis() - blockedUntil) < 0)
    errorText = "Clavier bloque temporairement apres 5 echecs";
  draw();
}

inline bool pinAllowed() {
  if (configurationError || (blockedUntil && (int32_t)(millis() - blockedUntil) < 0)) return false;
  String supplied = digest(enteredPin);
  bool techOk = secureEqual(supplied, digest(String(TECH_PIN)));
  bool adminOk = secureEqual(supplied, digest(String(ADMIN_PIN)));
  return requiredRole == TECHNICIAN ? (techOk || adminOk) : adminOk;
}

inline void submit() {
  if (configurationError) { errorText = "Configurer les deux PIN dans secrets.h"; draw(); return; }
  if (blockedUntil && (int32_t)(millis() - blockedUntil) < 0) {
    errorText = "Clavier temporairement bloque"; draw(); return;
  }
  if (!pinAllowed()) {
    failedAttempts++;
    Preferences p; p.begin("auth", false); p.putUChar("fails", failedAttempts); p.end();
    cplog::event("AUTH_FAILURE", requiredRole == ADMINISTRATOR ? "ADMIN" : "TECH", failedAttempts, 0, 0, actionLabel);
    wipeMemory(enteredPin);
    if (failedAttempts >= MAX_ATTEMPTS) {
      blockedUntil = millis() + LOCKOUT_MS;
      failedAttempts = 0; persistedLockout = true;
      Preferences lockPrefs; lockPrefs.begin("auth", false);
      lockPrefs.putUChar("fails", 0); lockPrefs.putBool("lock", true); lockPrefs.end();
      errorText = "5 echecs : acces bloque pendant 60 secondes";
    } else errorText = "PIN incorrect";
    draw(); return;
  }
  cplog::event("AUTH_SUCCESS", requiredRole == ADMINISTRATOR ? "ADMIN" : "TECH", 0, 0, 0, actionLabel);
  failedAttempts = 0;
  Preferences p; p.begin("auth", false); p.putUChar("fails", 0); p.end();
  Callback cb = successCallback;
  closeDialog();
  if (cb) cb();
}

inline void draw() {
  if (!opened) return;
  const int w = 650, h = 570, x = (ui::W - w) / 2, y = (ui::H - h) / 2;
  M5.Display.fillScreen(ui::BG);
  M5.Display.fillRoundRect(x - 5, y - 5, w + 10, h + 10, 16, ui::INK);
  M5.Display.fillRoundRect(x, y, w, h, 14, ui::PANEL);
  M5.Display.fillRoundRect(x, y, w, 72, 14, ui::INK);
  M5.Display.fillRect(x, y + 54, w, 18, ui::INK);
  ui::text(requiredRole == ADMINISTRATOR ? "ACCES ADMINISTRATEUR" : "ACCES TECHNICIEN",
           x + 28, y + 36, &fonts::FreeSansBold18pt7b, ui::WHITE, ui::INK, middle_left);
  ui::text(actionLabel, x + 28, y + 110, &fonts::FreeSansBold12pt7b, ui::INK, ui::PANEL);

  const int fieldX = x + 30, fieldY = y + 145, fieldW = w - 60, fieldH = 58;
  M5.Display.fillRoundRect(fieldX, fieldY, fieldW, fieldH, 8, ui::BG);
  M5.Display.drawRoundRect(fieldX, fieldY, fieldW, fieldH, 8, ui::LINE);
  String masked; for (size_t i = 0; i < enteredPin.length(); ++i) masked += "* ";
  ui::text(masked.length() ? masked : "Saisir le PIN (4 a 8 chiffres)", fieldX + 18,
           fieldY + 29, &fonts::FreeSansBold18pt7b,
           masked.length() ? ui::INK : ui::MUTED, ui::BG, middle_left);

  const char* labels[12] = {"1","2","3","4","5","6","7","8","9","Effacer","0","Valider"};
  const int keyW = 180, keyH = 48, gap = 12;
  const int gridX = x + 30, gridY = y + 222;
  for (int i = 0; i < 12; ++i) {
    int row = i / 3, col = i % 3;
    int bx = gridX + col * (keyW + gap), by = gridY + row * (keyH + 9);
    uint16_t color = i == 11 ? ui::GREEN : i == 9 ? ui::AMBER : ui::GREY;
    M5.Display.fillRoundRect(bx, by, keyW, keyH, 8, color);
    ui::text(labels[i], bx + keyW / 2, by + keyH / 2, &fonts::FreeSansBold12pt7b,
             ui::WHITE, color, middle_center);
  }
  ui::Button cancel{x + 30, y + h - 54, w - 60, 42, "Annuler", ui::RED};
  cancel.draw();
  if (errorText.length()) ui::text(errorText, x + w / 2, y + 205, &fonts::FreeSans9pt7b,
                                   ui::RED, ui::PANEL, middle_center);
  if (blockedUntil && (int32_t)(millis() - blockedUntil) < 0)
    ui::text("Acces temporairement bloque", x + w / 2, y + h - 76,
             &fonts::FreeSans9pt7b, ui::RED, ui::PANEL, middle_center);
}

inline bool handleTouch(int px, int py) {
  if (!opened) return false;
  const int w = 650, h = 570, x = (ui::W - w) / 2, y = (ui::H - h) / 2;
  const int keyW = 180, keyH = 48, gap = 12, gridX = x + 30, gridY = y + 222;
  if (px >= x + 30 && px <= x + w - 30 && py >= y + h - 54 && py <= y + h - 12) {
    closeDialog(); return true;
  }
  for (int i = 0; i < 12; ++i) {
    int row = i / 3, col = i % 3;
    int bx = gridX + col * (keyW + gap), by = gridY + row * (keyH + 9);
    if (px < bx || px >= bx + keyW || py < by || py >= by + keyH) continue;
    if (i <= 8 && enteredPin.length() < 8) enteredPin += char('1' + i);
    else if (i == 10 && enteredPin.length() < 8) enteredPin += '0';
    else if (i == 9) { if (enteredPin.length()) enteredPin.remove(enteredPin.length() - 1); }
    else if (i == 11) { submit(); return true; }
    draw(); return true;
  }
  return true;
}

} // namespace auth
