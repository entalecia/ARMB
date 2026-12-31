#include <ModbusMaster.h>

// Reads TDS, pH, DO, Turbidity (RS485) and 4S LiFePO4 battery voltage, prints one block, waits, repeats.
// RS485 Wiring:   RO -> GPIO16, RE+DE -> GPIO17, DI -> GPIO5, common GND.
// Battery Wiring: Enable (Q2 Base via 10k) -> GPIO25, ADC (47k/10k divider) -> GPIO34.
#define RX2_PIN       16  // RO
#define MAX485_DE_RE  17  // RE & DE (shorted)
#define TX2_PIN       5   // DI

#define BAT_EN_PIN    25  // Output: enables switched battery voltage divider
#define BAT_ADC_PIN   34  // Input:  ADC1 pin reading 47k/10k divider midpoint

// Theoretical ratio: (47k + 10k) / 10k = 5.70
// Adjust after verifying with a multimeter: (Multimeter_V / Printed_V) * 5.70
const float DIVIDER_RATIO = 5.70f;

#define READ_INTERVAL_MS 10000  // delay between full readings (DO sensor itself refreshes every 10 s)
#define RETRIES          3

// Slave IDs and baud rates (sensors on different bauds ignore each other's frames).
#define TDS_ID        1
#define TDS_BAUD      9600
#define PH_ID         2
#define PH_BAUD       4800
#define DO_ID         3
#define DO_BAUD       9600
#define TURB_ID       4
#define TURB_BAUD     4800

ModbusMaster node;
uint32_t currentBaud = 0;

void preTransmission()  { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() {
  Serial2.flush();
  digitalWrite(MAX485_DE_RE, 0);
}

void selectBaud(uint32_t baud) {
  if (baud != currentBaud) {
    Serial2.end();
    Serial2.begin(baud, SERIAL_8N1, RX2_PIN, TX2_PIN);
    currentBaud = baud;
    delay(50);
  }
  while (Serial2.available()) Serial2.read();
}

// Reads `count` holding registers at `reg` from sensor `id`; retries on failure.
bool readSensor(uint8_t id, uint32_t baud, uint16_t reg, uint16_t count, uint16_t *out, uint8_t &err) {
  selectBaud(baud);
  node.begin(id, Serial2);
  for (int attempt = 0; attempt < RETRIES; attempt++) {
    err = node.readHoldingRegisters(reg, count);
    if (err == node.ku8MBSuccess) {
      for (uint16_t i = 0; i < count; i++) out[i] = node.getResponseBuffer(i);
      return true;
    }
    delay(150);
    while (Serial2.available()) Serial2.read();
  }
  return false;
}

float readBatteryVoltage(float *outAdcMv = nullptr) {
  digitalWrite(BAT_EN_PIN, HIGH);
  delay(10); // Wait for C1 (100 nF) to charge and stabilize

  uint32_t sumMv = 0;
  const int samples = 16;
  for (int i = 0; i < samples; i++) {
    sumMv += analogReadMilliVolts(BAT_ADC_PIN);
    delay(2);
  }

  digitalWrite(BAT_EN_PIN, LOW); // Shut off divider immediately (zero idle drain)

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

void printFail(const char *name, uint8_t err) {
  Serial.printf("%-10s: ERROR (Modbus 0x%02X)\n", name, err);
}

void setup() {
  Serial.begin(115200);

  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  pinMode(BAT_EN_PIN, OUTPUT);
  digitalWrite(BAT_EN_PIN, LOW); // Keep battery divider OFF by default
  analogReadResolution(12);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db); // Full ~0-3.1V linear range

  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
  selectBaud(9600);

  Serial.println("--- Water Quality & Battery Monitor: TDS | pH | DO | Turbidity | Bat ---");
}

void loop() {
  uint16_t r[4];
  uint8_t err;

  // 9600-baud sensors first, then 4800-baud sensors, to minimise baud switching.
  Serial.println("==================================================");

  // Battery: switched 47k/10k divider on GPIO25 (EN) / GPIO34 (ADC)
  float adcMv = 0.0f;
  float vBat = readBatteryVoltage(&adcMv);
  int batPct = estimateLiFePO4Percent(vBat);
  Serial.printf("Battery   : %.2f V (%d%%) | ADC: %.1f mV\n", vBat, batPct, adcMv);

  // // TDS: reg0 = TDS (ppm), reg1 = temperature (x0.1 C)
  // if (readSensor(TDS_ID, TDS_BAUD, 0x0000, 2, r, err))
  //   Serial.printf("TDS       : %u ppm | Temp: %.1f C\n", r[0], r[1] / 10.0f);
  // else printFail("TDS", err);

  // // DO: 0x11 temp, 0x12 saturation, 0x14 DO (all x0.01)
  // if (readSensor(DO_ID, DO_BAUD, 0x0011, 4, r, err))
  //   Serial.printf("DO        : %.2f mg/L | Sat: %.2f %% | Temp: %.2f C\n", r[3] / 100.0f, r[1] / 100.0f, r[0] / 100.0f);
  // else printFail("DO", err);

  // pH: reg0 = pH (x0.01), reg1 = temperature (x0.1 C)
  if (readSensor(PH_ID, PH_BAUD, 0x0000, 2, r, err))
    Serial.printf("pH        : %.2f | Temp: %.1f C\n", r[0] / 100.0f, r[1] / 10.0f);
  else printFail("pH", err);

  // // Turbidity: reg0 = turbidity (x0.1 NTU), reg1 = temperature (x0.1 C)
  // if (readSensor(TURB_ID, TURB_BAUD, 0x0000, 2, r, err))
  //   Serial.printf("Turbidity : %.1f NTU | Temp: %.1f C\n", r[0] / 10.0f, r[1] / 10.0f);
  // else printFail("Turbidity", err);

  Serial.println();
  delay(READ_INTERVAL_MS);
}
