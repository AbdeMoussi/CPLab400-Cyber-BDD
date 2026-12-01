#include <M5Unified.h>

constexpr int VIB_PIN = 53;

// Nombre d'impulsions LOW détectées
volatile uint32_t pulseCounter = 0;

void ARDUINO_ISR_ATTR vibrationISR() {
  pulseCounter++;
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);

  Serial.begin(115200);
  delay(1500);

  // Le SW-420 est normalement HIGH au repos et LOW en vibration
  pinMode(VIB_PIN, INPUT_PULLUP);

  // Une vibration doit produire une impulsion descendante
  attachInterrupt(
    digitalPinToInterrupt(VIB_PIN),
    vibrationISR,
    FALLING
  );

  Serial.println();
  Serial.println("=== DIAGNOSTIC SW-420 SUR G53 ===");
  Serial.println("Ouvrir le Serial Plotter a 115200 bauds");
  Serial.println("Au repos : raw=1, low_pct=0, pulses_s=0");
  Serial.println("Pendant un choc : pulses_s et intensity doivent augmenter");
}

void loop() {
  static uint32_t startWindow = millis();
  static uint32_t sampleCount = 0;
  static uint32_t lowCount = 0;
  static float smoothedIntensity = 0;

  int raw = digitalRead(VIB_PIN);

  sampleCount++;

  if (raw == LOW) {
    lowCount++;
  }

  uint32_t now = millis();
  uint32_t elapsed = now - startWindow;

  // Une valeur toutes les 50 ms
  if (elapsed >= 50) {
    noInterrupts();
    uint32_t pulses = pulseCounter;
    pulseCounter = 0;
    interrupts();

    float lowPercent = 0;

    if (sampleCount > 0) {
      lowPercent = 100.0f * lowCount / sampleCount;
    }

    float pulsesPerSecond =
      pulses * 1000.0f / elapsed;

    // Lissage pour faciliter la lecture du graphique
    smoothedIntensity =
      0.80f * smoothedIntensity +
      0.20f * pulsesPerSecond;

    // Format compatible avec le Serial Plotter
    Serial.print("raw:");
    Serial.print(raw);

    Serial.print("\tlow_pct:");
    Serial.print(lowPercent, 2);

    Serial.print("\tpulses_s:");
    Serial.print(pulsesPerSecond, 1);

    Serial.print("\tintensity:");
    Serial.println(smoothedIntensity, 1);

    startWindow = now;
    sampleCount = 0;
    lowCount = 0;
  }

  // Environ 10 000 lectures/s
  delayMicroseconds(100);
}
