// ============================================================================
//  CPLab_Maint  -  Tab5 maintenance node (M1..M4)
//
//  Vibration sensor sampled at 1 kHz (esp_timer). Every second:
//    activity = max(transitions/s, % time active)   (digital DO)
//    or RMS of the AC part of the signal            (analog AO, if wired)
//  State machine with confirmation delays:
//    OFF       activity < th_off
//    ABNORMAL  activity > th_high   (excessive)  or  std/mean > CV_ABNORMAL (irregular)
//    RUN       otherwise
//  Publishes   cplab/maint/mN/state  (retained, on change + every 5 s)
//              cplab/maint/mN/ack    (operator acknowledgement)
//  Listens     cplab/maint/mN/stats  (from Node-RED: breakdowns 24 h / 7 days,
//                                     MTBF/MTTR, next preventive / curative action)
//  Remote      cplab/cmd/maint-mN/action {"cmd":"learn"|"thresholds"|"sim_fault"|"sim_stop"|"sim_end"}
// ============================================================================
#include "cplab_common.h"
#include "esp_timer.h"

// Declared before the first function (Arduino auto-prototypes are inserted there)
enum State { S_RUN, S_OFF, S_ABN };

const String KEY = "m" + String(MACHINE_NUM);
const String DEV = "maint-" + KEY;

// ---------------------------------------------------------------- sampling -
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t sEdges = 0, sActive = 0, sTotal = 0;
volatile double sSum = 0, sSum2 = 0;
volatile int lastLevel = 0;

void sampleCb(void*) {          // esp_timer task context
  int lv = digitalRead(VIB_PIN);
  int active = VIB_ACTIVE_LOW ? !lv : lv;
  int a = (VIB_AO_PIN >= 0) ? analogRead(VIB_AO_PIN) : 0;
  portENTER_CRITICAL(&mux);
  if (lv != lastLevel) { sEdges++; lastLevel = lv; }
  sActive += active;
  sTotal++;
  sSum += a; sSum2 += (double)a * a;
  portEXIT_CRITICAL(&mux);
}

// ---------------------------------------------------------------- state ----
const char* ST_CODE[3] = {"RUN", "OFF", "ABNORMAL"};
const char* ST_FR[3]   = {"EN MARCHE", "ARRET", "ANOMALIE"};
const uint16_t ST_COL[3] = {ui::GREEN, ui::GREY, ui::RED};

State state = S_OFF, pending = S_OFF;
int pendingCnt = 0;
String reason = "";
uint32_t sinceMs = 0, abnBoot = 0;
float activity = 0, ratio = 0, cv = 0;
float hist[60] = {0}; int histI = 0;
float thOff = TH_OFF_DEFAULT, thHigh = TH_HIGH_DEFAULT;

int simMode = 0; uint32_t simUntil = 0;           // 1 = panne simulee, 2 = arret simule
int learnLeft = 0; float learnBuf[10];
bool alertPending = false, alertAcknowledged = false, alertConditionActive = false;
bool alertSimulated = false;
uint32_t sensorReadyAt = 0;
bool adminOpen = false, journalOpen = false, thresholdOpen = false;
float draftThOff = TH_OFF_DEFAULT, draftThHigh = TH_HIGH_DEFAULT;

// stats from Node-RED
int bDay = -1, bWeek = -1;
float mtbf = -1, mttr = -1;
String prevDate, prevTask, curDate, curTask;

Preferences prefs;
uint32_t lastPub = 0;

void publishState() {
  JsonDocument d;
  d["m"] = MACHINE_NUM; d["id"] = KEY; d["name"] = MACHINE_NAME;
  d["state"] = ST_CODE[state];
  d["reason"] = reason;
  d["activity"] = roundf(activity * 10) / 10.0f;
  d["ratio"] = roundf(ratio * 100) / 100.0f;
  d["cv"] = roundf(cv * 100) / 100.0f;
  d["th_off"] = thOff; d["th_high"] = thHigh;
  d["since_s"] = (millis() - sinceMs) / 1000;
  d["abn_boot"] = abnBoot;
  d["sim"] = simMode != 0;
  d["alert_pending"] = alertPending;
  d["alert_acknowledged"] = alertAcknowledged;
  d["alert_simulated"] = alertSimulated;
  d["demo_mode"] = simMode != 0;
  cp::publishJson("maint/" + KEY + "/state", d, true);
  lastPub = millis();
}

void setState(State s, const String& why) {
  State oldState = state;
  state = s; reason = why; sinceMs = millis();
  if (learnLeft > 0 && s != S_RUN) {
    learnLeft = 0;
    cplog::event("LEARNING_ABORTED", "STATE_CHANGED", activity, thOff, thHigh,
                 "learning_stopped_because_machine_left_run_state");
  }
  if (s == S_ABN && oldState != S_ABN) {
    if (!simMode) abnBoot++;
    alertConditionActive = true;
    if (!alertPending) {
      alertPending = true; alertAcknowledged = false; alertSimulated = (simMode != 0);
      prefs.putBool("alertPend", true); prefs.putBool("alertAck", false);
      prefs.putBool("alertSim", alertSimulated);
      cplog::event("ALERT_RAISED", simMode ? "SIMULATION" : "REAL", activity, thOff, thHigh,
                   simMode ? "source=demo" : "source=sensor");
    } else {
      cplog::event("ALERT_REACTIVATED", simMode ? "SIMULATION" : "REAL", activity, thOff, thHigh,
                   "previous_alert_still_open");
    }
    M5.Speaker.tone(2600, 300);
  } else if (oldState == S_ABN && s != S_ABN) {
    alertConditionActive = false;
    cplog::event("ALERT_CONDITION_CLEARED", simMode ? "SIMULATION" : "REAL", activity, thOff, thHigh,
                 "condition_no_longer_detected;alert_still_requires_closure");
  }
  cplog::event("MACHINE_STATE", ST_CODE[s], activity, thOff, thHigh,
               "from=" + String(ST_CODE[oldState]) + ",reason=" + why + (simMode ? ",source=simulation" : ",source=sensor"));
  publishState();
}

void evaluate() {                 // called every second
  uint32_t e, a, n; double sum, sum2;
  portENTER_CRITICAL(&mux);
  e = sEdges; a = sActive; n = sTotal; sum = sSum; sum2 = sSum2;
  sEdges = sActive = sTotal = 0; sSum = sSum2 = 0;
  portEXIT_CRITICAL(&mux);
  if (!n) return;

  ratio = (float)a / n;
  if (VIB_AO_PIN >= 0) {
    double mean = sum / n;
    activity = sqrt(fmax(0.0, sum2 / n - mean * mean)) / 10.0;      // AC RMS (ADC counts / 10)
  } else {
    float tps = e * 1000.0f / n;                                      // transitions per second
    activity = fmaxf(tps, ratio * 100.0f);
  }
  const float realActivity = activity;
  // Le mode demo injecte une valeur virtuelle sans modifier l'acquisition physique.
  if (simMode && millis() > simUntil) {
    cplog::event("SIMULATION_END", "TIMEOUT", simMode, 0, 0, "automatic_timeout");
    simMode = 0;
    publishState();
    cp::requestRedraw = true;
  }
  if (simMode == 1) activity = thHigh * (1.4f + random(0, 60) / 100.0f);
  if (simMode == 2) activity = 0;

  hist[histI] = activity; histI = (histI + 1) % 60;

  // irregularity over the last 10 s
  float m = 0, v = 0;
  for (int i = 1; i <= 10; i++) m += hist[(histI - i + 60) % 60];
  m /= 10;
  for (int i = 1; i <= 10; i++) { float d = hist[(histI - i + 60) % 60] - m; v += d * d; }
  cv = m > 0.01f ? sqrtf(v / 10) / m : 0;

  // Apprentissage strict : interrompre des le premier echantillon qui sort
  // de la plage normale, en cas de simulation ou si l'etat n'est plus RUN.
  if (learnLeft > 0) {
    if (simMode != 0 || state != S_RUN || activity < thOff || activity > thHigh || cv > CV_ABNORMAL) {
      int remaining = learnLeft;
      learnLeft = 0;
      cplog::event("LEARNING_ABORTED", "SAMPLE_OUT_OF_RANGE", activity, thOff, thHigh,
                   "remaining_samples=" + String(remaining) + ";previous_thresholds_kept");
      cp::requestRedraw = true;
    } else {
      learnBuf[10 - learnLeft] = activity;
      if (--learnLeft == 0) {
      float mm = 0, sd = 0;
      for (float x : learnBuf) mm += x;
      mm /= 10;
      for (float x : learnBuf) sd += (x - mm) * (x - mm);
      sd = sqrtf(sd / 10);
      float proposedOff = fmaxf(0.5f, 0.25f * mm);
      float proposedHigh = fmaxf(mm + 5.0f, 2.0f * mm + 3.0f * sd);
      if (isfinite(proposedOff) && isfinite(proposedHigh) && proposedHigh > proposedOff && proposedHigh <= 10000.0f) {
        thOff = proposedOff; thHigh = proposedHigh;
        prefs.putFloat("thOff", thOff); prefs.putFloat("thHigh", thHigh);
        cplog::event("LEARNING_COMPLETE", "CONFIG", mm, thOff, thHigh,
                     "10_samples;old_thresholds_replaced;run_state_verified_before_start");
      } else {
        cplog::event("LEARNING_REJECTED", "INVALID_RESULT", mm, proposedOff, proposedHigh,
                     "previous_thresholds_kept");
      }
      cp::requestRedraw = true;
      }
    }
  }

  // candidate state
  State cand; String why;
  if (activity < thOff) { cand = S_OFF; why = ""; }
  else if (activity > thHigh) { cand = S_ABN; why = "Vibrations excessives"; }
  else if (cv > CV_ABNORMAL && m > thOff) { cand = S_ABN; why = "Vibrations irregulieres"; }
  else { cand = S_RUN; why = ""; }

  static uint32_t lastSampleLog = 0;
  const uint32_t sampleLogPeriod = simMode ? 1000UL : 30000UL;
  if (millis() - lastSampleLog >= sampleLogPeriod) {
    lastSampleLog = millis();
    cplog::event(simMode ? "SIMULATION_SAMPLE" : "VIBRATION_SAMPLE",
                 ST_CODE[state], activity, realActivity, cv,
                 "virtual_activity=" + String(activity, 2) + ",real_activity=" + String(realActivity, 2) +
                 ",th_off=" + String(thOff, 2) + ",th_high=" + String(thHigh, 2));
  }

  if (cand == state) { pendingCnt = 0; return; }
  if (cand != pending) { pending = cand; pendingCnt = 0; }
  pendingCnt++;
  int need = cand == S_OFF ? OFF_CONFIRM_S : cand == S_ABN ? ABN_CONFIRM_S : 2;
  if (pendingCnt >= need) { pendingCnt = 0; setState(cand, why); }
}

// ---------------------------------------------------------------- MQTT -----
void onMsg(const String& t, const String& p) {
  if (t != cp::topic("maint/" + KEY + "/stats")) return;
  JsonDocument d;
  if (deserializeJson(d, p)) return;
  bDay = d["day"] | -1;
  bWeek = d["week"] | -1;
  mtbf = d["mtbf_h"].isNull() ? -1 : d["mtbf_h"].as<float>();
  mttr = d["mttr_min"].isNull() ? -1 : d["mttr_min"].as<float>();
  prevDate = (const char*)(d["next_prev"]["date"] | "");
  prevTask = (const char*)(d["next_prev"]["task"] | "");
  curDate = (const char*)(d["next_cur"]["date"] | "");
  curTask = (const char*)(d["next_cur"]["task"] | "");
}
void onSub() { cp::subscribe("maint/" + KEY + "/stats"); publishState(); }
void onAct(JsonDocument& d) {
  String c = d["cmd"] | "";
  if (c == "learn") {
    cplog::event("ACTION_REJECTED", "LOCAL_PIN_REQUIRED", 0, 0, 0,
                 "learning_must_be_started_locally_by_technician");
  }
  else if (c == "thresholds") {
    cplog::event("ACTION_REJECTED", "LOCAL_PIN_REQUIRED", 0, 0, 0,
                 "threshold_changes_must_be_confirmed_locally_by_technician");
  }
  else if (c == "sim_fault" || c == "sim_stop" || c == "sim_end") {
    cplog::event("ACTION_REJECTED", "LOCAL_ADMIN_REQUIRED", 0, 0, 0,
                 "simulation_is_available_only_from_local_admin_menu");
  }
  else cplog::event("UNKNOWN_ACTION", "REJECTED", 0, 0, 0, c);
}

void acknowledge() {
  if (!alertPending || alertAcknowledged) {
    cplog::event("ACTION_REJECTED", "ACK_NOT_AVAILABLE", activity, cv, 0, "no_unacknowledged_alert");
    return;
  }
  alertAcknowledged = true;
  prefs.putBool("alertAck", true);
  cplog::event("ALERT_ACK", ST_CODE[state], activity, cv, abnBoot, "operator_took_notice;not_a_repair");
  JsonDocument d;
  d["id"] = KEY; d["by"] = "operateur"; d["state"] = ST_CODE[state];
  d["alert_pending"] = true; d["acknowledged"] = true;
  cp::publishJson("maint/" + KEY + "/ack", d);
  M5.Speaker.tone(1600, 80);
  cp::requestRedraw = true;
}

void closeAlert() {
  if (!alertPending) {
    cplog::event("ACTION_REJECTED", "CLOSE_NO_ALERT", activity, 0, 0, "no_open_alert");
    return;
  }
  if ((int32_t)(millis() - sensorReadyAt) < 0) {
    cplog::event("ALERT_CLOSE_REJECTED", "SENSOR_STARTUP", 0, 0, 0,
                 "wait_for_sensor_state_to_stabilize_after_boot");
    return;
  }
  const bool conditionStillPresent = alertConditionActive || state == S_ABN ||
      activity > thHigh || (cv > CV_ABNORMAL && activity > thOff);
  if (conditionStillPresent) {
    cplog::event("ALERT_CLOSE_REJECTED", "CONDITION_ACTIVE", activity, thHigh, 0,
                 "technician_must_wait_for_condition_clear");
    M5.Speaker.tone(500, 180);
    return;
  }
  if (!alertAcknowledged) {
    cplog::event("ALERT_CLOSE_REJECTED", "NOT_ACKNOWLEDGED", activity, 0, 0,
                 "acknowledge_before_closure");
    M5.Speaker.tone(500, 180);
    return;
  }
  alertPending = false;
  alertAcknowledged = false;
  alertSimulated = false;
  prefs.putBool("alertPend", false); prefs.putBool("alertAck", false); prefs.putBool("alertSim", false);
  cplog::event("ALERT_CLOSED", "TECHNICIAN_CLOSED", activity, 0, 0,
               "condition_clear_and_acknowledged;local_technician");
  cp::requestRedraw = true;
}

void startLearning() {
  if (simMode != 0 || state != S_RUN || activity < thOff || activity > thHigh) {
    cplog::event("LEARNING_REJECTED", "MACHINE_NOT_KNOWN_NORMAL", activity, thOff, thHigh,
                 "require_run_state_without_simulation");
    M5.Speaker.tone(500, 180);
    return;
  }
  learnLeft = 10;
  cplog::event("LEARNING_START", "TECHNICIAN", 10, thOff, thHigh, "10_seconds_normal_operation_sampling");
  cp::requestRedraw = true;
}

void startSimulation(int mode) {
  if (mode != 1 && mode != 2) return;
  if (alertPending && !alertSimulated) {
    cplog::event("SIMULATION_REJECTED", "REAL_ALERT_OPEN", mode, 0, 0,
                 "close_or_resolve_real_alert_before_demo");
    M5.Speaker.tone(450, 180);
    return;
  }
  if (simMode) endSimulation();
  simMode = mode;
  simUntil = millis() + 20000UL;
  learnLeft = 0;
  cplog::event("SIMULATION_START", simMode == 1 ? "FAULT" : "STOP", 20, 0, 0,
               "local_admin_menu;virtual_measurements_only;20_seconds");
  publishState();
  cp::requestRedraw = true;
}

void endSimulation() {
  if (!simMode) return;
  int previous = simMode;
  simMode = 0;
  cplog::event("SIMULATION_END", "ADMIN_STOP", previous, 0, 0, "local_admin_menu");
  publishState();
  cp::requestRedraw = true;
}

// ---------------------------------------------------------------- UI -------
ui::Button bAck     = {20, 612, 190, 88, "Prendre en compte", ui::BLUE};
ui::Button bLearn   = {220, 612, 190, 88, "Apprentissage", ui::MUTED};
ui::Button bThreshold = {420, 612, 170, 88, "Seuils", ui::GREY};
ui::Button bClose   = {600, 612, 190, 88, "Cloturer alerte", ui::GREY};
ui::Button bJournal = {800, 612, 180, 88, "Journal", ui::GREY};
ui::Button bAdmin   = {990, 612, 270, 88, "Administration", ui::INK};
ui::Button bOffMinus = {270, 255, 200, 70, "Bas -0.5", ui::GREY};
ui::Button bOffPlus  = {510, 255, 200, 70, "Bas +0.5", ui::BLUE};
ui::Button bHighMinus= {270, 395, 200, 70, "Haut -1", ui::GREY};
ui::Button bHighPlus = {510, 395, 200, 70, "Haut +1", ui::BLUE};
ui::Button bThSave   = {350, 535, 250, 65, "Enregistrer", ui::GREEN};
ui::Button bThCancel = {660, 535, 250, 65, "Annuler", ui::RED};
ui::Button bSimFault{80, 260, 330, 90, "Simuler panne (20 s)", ui::RED};
ui::Button bSimStop {475, 260, 330, 90, "Simuler arret (20 s)", ui::AMBER};
ui::Button bSimEnd  {870, 260, 330, 90, "Terminer simulation", ui::GREY};
ui::Button bAdminBack{440, 590, 400, 70, "Retour", ui::BLUE};
ui::Button bJournalBack{440, 630, 400, 60, "Retour", ui::BLUE};
String sigS, sigG, sigR;

String dur(uint32_t s) {
  char b[32];
  if (s < 3600) snprintf(b, sizeof b, "%u min %02u s", (unsigned)(s / 60), (unsigned)(s % 60));
  else snprintf(b, sizeof b, "%u h %02u min", (unsigned)(s / 3600), (unsigned)((s % 3600) / 60));
  return String(b);
}

void drawStatic() {
  M5.Display.fillScreen(ui::BG);
  cp::drawHeader("Machine " + String(MACHINE_NUM) + " - " MACHINE_NAME, "Maintenance");
  ui::panel(20, 348, 600, 244, "Niveau vibratoire (60 s)");
  ui::panel(640, 92, 620, 500, "Historique et plan de maintenance");
  bAck.draw(); bLearn.draw(); bThreshold.draw(); bClose.draw(); bJournal.draw(); bAdmin.draw();
  sigS = sigG = sigR = "";
}

void drawThresholdScreen() {
  M5.Display.fillScreen(ui::BG);
  cp::drawHeader("Reglage des seuils", "Technicien - PIN valide");
  ui::panel(40, 100, 1200, 500, "Seuils de surveillance vibratoire");
  ui::text("Seuil bas : machine consideree a l'arret en dessous de cette valeur",
           90, 175, &fonts::FreeSans12pt7b, ui::INK, ui::PANEL);
  ui::text("Seuil bas = " + String(draftThOff, 1), 640, 225,
           &fonts::FreeSansBold18pt7b, ui::BLUE, ui::PANEL, middle_center);
  bOffMinus.draw(); bOffPlus.draw();
  ui::text("Seuil haut : declenchement d'une anomalie au-dessus de cette valeur",
           90, 350, &fonts::FreeSans12pt7b, ui::INK, ui::PANEL);
  ui::text("Seuil haut = " + String(draftThHigh, 1), 640, 365,
           &fonts::FreeSansBold18pt7b, ui::RED, ui::PANEL, middle_center);
  bHighMinus.draw(); bHighPlus.draw();
  bThSave.draw(); bThCancel.draw();
}

void openThresholdScreen() {
  draftThOff = thOff; draftThHigh = thHigh;
  adminOpen = false; journalOpen = false; thresholdOpen = true;
  cp::customModalOpen = true;
  drawThresholdScreen();
}

void closeCustomScreen();

void saveThresholds() {
  if (!isfinite(draftThOff) || !isfinite(draftThHigh) || draftThOff < 0.0f ||
      draftThHigh <= draftThOff || draftThHigh > 10000.0f) {
    M5.Speaker.tone(400, 180);
    return;
  }
  float oldOff = thOff, oldHigh = thHigh;
  thOff = draftThOff; thHigh = draftThHigh;
  prefs.putFloat("thOff", thOff); prefs.putFloat("thHigh", thHigh);
  cplog::event("THRESHOLDS_CHANGED", "TECHNICIAN_LOCAL", thOff, thHigh, 0,
               "old_off=" + String(oldOff, 2) + ",old_high=" + String(oldHigh, 2));
  publishState();
  closeCustomScreen();
}

void openAdminMenu() {
  adminOpen = true; journalOpen = false; thresholdOpen = false; cp::customModalOpen = true;
  M5.Display.fillScreen(ui::BG);
  cp::drawHeader("Administration", "Mode demonstration");
  ui::panel(40, 100, 1200, 450, "Les valeurs ci-dessous sont simulees, pas des mesures reelles");
  ui::text("MODE DEMONSTRATION - les evenements sont marques SIMULATION dans les journaux",
           640, 180, &fonts::FreeSansBold18pt7b, ui::RED, ui::PANEL, middle_center);
  ui::text(simMode ? (simMode == 1 ? "Simulation active : vibration anormale" : "Simulation active : machine a l'arret") : "Aucune simulation active",
           640, 220, &fonts::FreeSans12pt7b, ui::INK, ui::PANEL, middle_center);
  bSimFault.draw(); bSimStop.draw(); bSimEnd.draw(); bAdminBack.draw();
}

void openJournal() {
  journalOpen = true; adminOpen = false; thresholdOpen = false; cp::customModalOpen = true;
  M5.Display.fillScreen(ui::BG);
  cp::drawHeader("Journal local", "Derniers evenements depuis le demarrage");
  ui::panel(40, 100, 1200, 500, "Evenements recents");
  ui::text("Stockage : " + cplog::storageName() + "   Libre : " + String((unsigned long)(cplog::freeBytes()/1024)) + " Ko",
           70, 145, &fonts::FreeSans12pt7b, ui::INK, ui::PANEL);
  ui::text("A synchroniser : " + String(cplog::pendingBytes()/1024) + " Ko   Evenements non mis en file : " + String(cplog::droppedQueueEvents()),
           70, 180, &fonts::FreeSans12pt7b, ui::INK, ui::PANEL);
  for (uint8_t i = 0; i < cplog::recentSize(); ++i) {
    ui::text(cplog::recentAt(i), 80, 235 + i * 42, &fonts::FreeSans12pt7b, ui::INK, ui::PANEL);
  }
  bJournalBack.draw();
}

void closeCustomScreen() {
  adminOpen = false; journalOpen = false; thresholdOpen = false; cp::customModalOpen = false;
  cp::requestRedraw = true;
}

void drawStatus() {
  uint32_t s = (millis() - sinceMs) / 1000;
  String sig = String(state) + reason + s + simMode + learnLeft;
  if (sig == sigS) return;
  sigS = sig;
  uint16_t c = ST_COL[state];
  M5.Display.fillRoundRect(20, 92, 600, 240, 10, c);
  ui::text(ST_FR[state], 320, 170, &fonts::FreeSansBold24pt7b, ui::WHITE, c, middle_center, 1.5f);
  ui::text("depuis " + dur(s), 320, 240, &fonts::FreeSansBold12pt7b, ui::WHITE, c, middle_center);
  String info = reason;
  if (simMode) info = "MODE DEMONSTRATION - " + String(simMode == 1 ? "panne simulee" : "arret simule");
  else if (learnLeft) info = "Apprentissage... " + String(learnLeft) + " s";
  else if (alertPending) info = (alertSimulated ? "Alerte DEMO - " : "Alerte - ") +
      String(alertAcknowledged ? "prise en compte - cloture requise" : "en attente de prise en compte");
  if (info.length()) ui::text(info, 320, 290, &fonts::FreeSans12pt7b,
                               simMode ? ui::WHITE : (alertPending ? ui::RED : ui::WHITE), c, middle_center);
}

void drawGauge() {
  String sig = String(histI) + thOff + thHigh;
  if (sig == sigG) return;
  sigG = sig;
  int gx = 40, gy = 400, gw = 560, gh = 140;
  M5.Display.fillRect(gx - 10, gy - 10, gw + 20, gh + 50, ui::PANEL);
  float vmax = fmaxf(thHigh * 1.6f, 1.0f);
  for (int i = 0; i < 60; i++) if (hist[i] * 1.0f > vmax) vmax = hist[i];
  auto Y = [&](float v) { return gy + gh - (int)(v / vmax * gh); };
  M5.Display.fillRect(gx, Y(vmax), gw, Y(thHigh) - Y(vmax), ui::c565(250, 225, 225));
  M5.Display.drawFastHLine(gx, Y(thHigh), gw, ui::RED);
  M5.Display.drawFastHLine(gx, Y(thOff), gw, ui::GREY);
  M5.Display.drawRect(gx, gy, gw, gh, ui::LINE);
  int px = -1, py = 0;
  for (int i = 0; i < 60; i++) {
    float v = hist[(histI + i) % 60];
    int x = gx + i * gw / 59, y = Y(v);
    if (px >= 0) { M5.Display.drawLine(px, py, x, y, ui::BLUE); M5.Display.drawLine(px, py + 1, x, y + 1, ui::BLUE); }
    px = x; py = y;
  }
  char b[64];
  snprintf(b, sizeof b, "Activite %.1f   seuils %.1f / %.1f   irreg. %.2f", activity, thOff, thHigh, cv);
  ui::text(b, gx, gy + gh + 12, &fonts::FreeSans9pt7b, ui::INK, ui::PANEL);
}

void drawRight() {
  String sig = String(bDay) + bWeek + mtbf + mttr + prevDate + prevTask + curDate + curTask + abnBoot + alertPending + alertAcknowledged;
  if (sig == sigR) return;
  sigR = sig;
  int x = 660, y = 140;
  M5.Display.fillRect(650, 136, 600, 446, ui::PANEL);
  // two big counters
  const char* lab[2] = {"Pannes 24 h", "Pannes 7 jours"};
  int val[2] = {bDay, bWeek};
  for (int i = 0; i < 2; i++) {
    int bx = x + i * 295;
    M5.Display.fillRoundRect(bx, y, 280, 130, 10, ui::BG);
    ui::text(lab[i], bx + 16, y + 14, &fonts::FreeSans12pt7b, ui::MUTED, ui::BG);
    uint16_t c = val[i] > 0 ? ui::RED : ui::INK;
    ui::text(val[i] < 0 ? String("--") : String(val[i]), bx + 140, y + 82, &fonts::Font7, c, ui::BG, middle_center, 1.2f);
  }
  y += 150;
  char b[64];
  snprintf(b, sizeof b, "MTBF %s   MTTR %s   (anomalies depuis demarrage: %u)",
           mtbf < 0 ? "--" : (String(mtbf, 1) + " h").c_str(), mttr < 0 ? "--" : (String(mttr, 1) + " min").c_str(), (unsigned)abnBoot);
  ui::text(b, x, y, &fonts::FreeSans9pt7b, ui::MUTED, ui::PANEL);
  y += 36;
  // planned actions
  M5.Display.fillRoundRect(x, y, 575, 110, 10, ui::c565(225, 240, 250));
  ui::text("Prochaine action preventive", x + 16, y + 12, &fonts::FreeSans12pt7b, ui::BLUE, ui::c565(225, 240, 250));
  ui::text(prevDate.length() ? prevDate : String("non planifiee"), x + 16, y + 46, &fonts::FreeSansBold12pt7b, ui::INK, ui::c565(225, 240, 250));
  ui::text(prevTask, x + 16, y + 78, &fonts::FreeSans12pt7b, ui::INK, ui::c565(225, 240, 250));
  y += 126;
  M5.Display.fillRoundRect(x, y, 575, 110, 10, ui::c565(252, 236, 220));
  ui::text("Prochaine action curative", x + 16, y + 12, &fonts::FreeSans12pt7b, ui::c565(170, 90, 10), ui::c565(252, 236, 220));
  ui::text(curDate.length() ? curDate : String("aucune"), x + 16, y + 46, &fonts::FreeSansBold12pt7b, ui::INK, ui::c565(252, 236, 220));
  ui::text(curTask, x + 16, y + 78, &fonts::FreeSans12pt7b, ui::INK, ui::c565(252, 236, 220));
}

void drawAll() { drawStatic(); drawStatus(); drawGauge(); drawRight(); }

// ---------------------------------------------------------------- setup ----
void setup() {
  cp::initDisplay();
  cplog::begin(DEV, "maintenance");
  auth::begin(DEV);
  prefs.begin("cplab", false);
  thOff = prefs.getFloat("thOff", TH_OFF_DEFAULT);
  thHigh = prefs.getFloat("thHigh", TH_HIGH_DEFAULT);
  alertPending = prefs.getBool("alertPend", false);
  alertAcknowledged = prefs.getBool("alertAck", false);
  alertSimulated = prefs.getBool("alertSim", false);
  alertConditionActive = false; // l'etat de la machine sera re-evalue par les mesures reelles

  pinMode(VIB_PIN, INPUT_PULLUP);
  lastLevel = digitalRead(VIB_PIN);
  if (VIB_AO_PIN >= 0) pinMode(VIB_AO_PIN, INPUT);
  esp_timer_create_args_t ta = {};
  ta.callback = sampleCb;
  ta.name = "vib";
  esp_timer_handle_t th;
  esp_timer_create(&ta, &th);
  esp_timer_start_periodic(th, 1000);           // 1 kHz
  sinceMs = millis();
  sensorReadyAt = millis() + 5000UL;

  cp::onMessage = onMsg; cp::onSubscribe = onSub; cp::onAction = onAct;
  cp::onIpSettingsRequested = [](){ auth::request(auth::ADMINISTRATOR, "Modifier l'adresse IP du broker MQTT", [](){ cp::ipInput = String(cp::brokerHost); cp::settingsOpen = true; cp::drawSettingsScreen(); }); };
  cp::begin(DEV, "maint", "maint", "Machine " + String(MACHINE_NUM) + " " MACHINE_NAME);
  drawAll();
}

void loop() {
  M5.update();
  cp::loop();

  static uint32_t lastEval = 0;
  if (millis() - lastEval >= 1000) { lastEval = millis(); evaluate(); }
  if (millis() - lastPub > 5000) publishState();
  cplog::service();

  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    if (auth::handleTouch(t.x, t.y)) {}
    else if (cp::globalTouch(t.x, t.y)) {}
    else if (thresholdOpen) {
      if (bOffMinus.contains(t.x, t.y)) { draftThOff = fmaxf(0.0f, draftThOff - 0.5f); if (draftThOff >= draftThHigh) draftThOff = draftThHigh - 0.5f; drawThresholdScreen(); }
      else if (bOffPlus.contains(t.x, t.y)) { draftThOff = fminf(draftThHigh - 0.5f, draftThOff + 0.5f); drawThresholdScreen(); }
      else if (bHighMinus.contains(t.x, t.y)) { draftThHigh = fmaxf(draftThOff + 0.5f, draftThHigh - 1.0f); drawThresholdScreen(); }
      else if (bHighPlus.contains(t.x, t.y)) { draftThHigh = fminf(10000.0f, draftThHigh + 1.0f); drawThresholdScreen(); }
      else if (bThSave.contains(t.x, t.y)) saveThresholds();
      else if (bThCancel.contains(t.x, t.y)) closeCustomScreen();
    }
    else if (adminOpen) {
      if (bAdminBack.contains(t.x, t.y)) closeCustomScreen();
      else if (bSimFault.contains(t.x, t.y)) auth::request(auth::ADMINISTRATOR, "Simuler une panne", [](){ startSimulation(1); openAdminMenu(); });
      else if (bSimStop.contains(t.x, t.y)) auth::request(auth::ADMINISTRATOR, "Simuler un arret", [](){ startSimulation(2); openAdminMenu(); });
      else if (bSimEnd.contains(t.x, t.y)) auth::request(auth::ADMINISTRATOR, "Terminer la simulation", [](){ endSimulation(); openAdminMenu(); });
    }
    else if (journalOpen) {
      if (bJournalBack.contains(t.x, t.y)) closeCustomScreen();
    }
    else if (bAck.contains(t.x, t.y)) acknowledge();
    else if (bLearn.contains(t.x, t.y)) auth::request(auth::TECHNICIAN, "Apprendre le fonctionnement normal", startLearning);
    else if (bThreshold.contains(t.x, t.y)) auth::request(auth::TECHNICIAN, "Modifier les seuils vibratoires", openThresholdScreen);
    else if (bClose.contains(t.x, t.y)) auth::request(auth::TECHNICIAN, "Cloturer une alerte resolue", closeAlert);
    else if (bJournal.contains(t.x, t.y)) openJournal();
    else if (bAdmin.contains(t.x, t.y)) auth::request(auth::ADMINISTRATOR, "Ouvrir l'administration", openAdminMenu);
  }

  cp::service();
  auth::service();
  static uint32_t lastMaintJournalSeq = 0;
  if (journalOpen) {
    uint32_t curSeq = cplog::currentSequence();
    if (curSeq != lastMaintJournalSeq) {
      lastMaintJournalSeq = curSeq;
      openJournal();
    }
  } else {
    lastMaintJournalSeq = cplog::currentSequence();
  }
  if (cp::requestRedraw && !auth::isOpen() && cp::customModalOpen) {
    cp::requestRedraw = false;
    if (thresholdOpen) drawThresholdScreen();
    else if (adminOpen) openAdminMenu();
    else if (journalOpen) openJournal();
  }
  if (cp::requestRedraw && cp::canDraw()) { cp::requestRedraw = false; drawAll(); }
  static uint32_t lastUi = 0;
  if (cp::canDraw() && millis() - lastUi > 500) { lastUi = millis(); drawStatus(); drawGauge(); drawRight(); }
}
