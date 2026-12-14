#include <Arduino.h>

#define BAT_EN_PIN   25   // Output: drives Q2 (NPN) Base via 10k resistor
#define BAT_ADC_PIN  34   // Input:  ADC1 pin connected to 47k/10k divider midpoint

// Theoretical ratio: (47k + 10k) / 10k = 5.70
// After first run, adjust to: (Multimeter_V / Printed_V) * 5.70
const float DIVIDER_RATIO = 5.70f;

float readBatteryVoltage(float *outAdcMv = nullptr) {
  // 1. Turn ON Q2 -> pulls Q1 Gate LOW -> connects 12V to divider
  digitalWrite(BAT_EN_PIN, HIGH);
  delay(10); // Wait for C1 (100 nF) to charge and stabilize

  // 2. Average 16 calibrated millivolt samples
  uint32_t sumMv = 0;
  const int samples = 16;
  for (int i = 0; i < samples; i++) {
    sumMv += analogReadMilliVolts(BAT_ADC_PIN);
    delay(2);
  }

  // 3. Turn OFF Q2 immediately -> Q1 shuts off -> zero divider drain
  digitalWrite(BAT_EN_PIN, LOW);

  float avgMv = sumMv / (float)samples;
  if (outAdcMv != nullptr) *outAdcMv = avgMv;

  return (avgMv / 1000.0f) * DIVIDER_RATIO;
}

// Rough resting State-of-Charge estimate for a 4S LiFePO4 pack
int estimateLiFePO4Percent(float v) {
  if (v >= 13.60f) return 100;
  if (v >= 13.30f) return 90;
  if (v >= 13.20f) return 70;
  if (v >= 13.10f) return 50;
  if (v >= 13.00f) return 30;
  if (v >= 12.80f) return 20;
  if (v >= 12.00f) return 10;
  return 0;
}

void setup() {
  Serial.begin(115200);

  pinMode(BAT_EN_PIN, OUTPUT);
  digitalWrite(BAT_EN_PIN, LOW); // Keep divider OFF by default

  analogReadResolution(12);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db); // Full ~0-3.1V linear range

  delay(500);
  Serial.println("--- 4S LiFePO4 Switched Battery Monitor ---");
}

void loop() {
  float adcMv = 0;
  float vBat = readBatteryVoltage(&adcMv);
  int pct = estimateLiFePO4Percent(vBat);

  Serial.printf("ADC Pin: %6.1f mV | Battery: %5.2f V | Est. SoC: %3d%%\n",
                adcMv, vBat, pct);

  delay(5000); // Read once every 5 seconds (zero drain in between)
}