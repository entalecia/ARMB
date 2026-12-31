#include <Arduino.h>

#define BAT_EN_PIN   25   // turns the battery divider on
#define BAT_ADC_PIN  34

// (47k + 10k) / 10k. If the voltage is off, multiply by multimeter / printed
const float DIVIDER_RATIO = 5.70f;

float readBatteryVoltage(float *outAdcMv = nullptr) {
  digitalWrite(BAT_EN_PIN, HIGH);
  delay(10); // let the voltage settle

  uint32_t sumMv = 0;
  const int samples = 16;
  for (int i = 0; i < samples; i++) {
    sumMv += analogReadMilliVolts(BAT_ADC_PIN);
    delay(2);
  }

  digitalWrite(BAT_EN_PIN, LOW); // off again to save battery

  float avgMv = sumMv / (float)samples;
  if (outAdcMv != nullptr) *outAdcMv = avgMv;

  return (avgMv / 1000.0f) * DIVIDER_RATIO;
}

// Rough estimate for a 4S LiFePO4 battery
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
  digitalWrite(BAT_EN_PIN, LOW);

  analogReadResolution(12);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);

  delay(500);
  Serial.println("--- 4S LiFePO4 Switched Battery Monitor ---");
}

void loop() {
  float adcMv = 0;
  float vBat = readBatteryVoltage(&adcMv);
  int pct = estimateLiFePO4Percent(vBat);

  Serial.printf("ADC Pin: %6.1f mV | Battery: %5.2f V | Est. SoC: %3d%%\n",
                adcMv, vBat, pct);

  delay(5000);
}
