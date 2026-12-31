#include <ModbusMaster.h>

// Reads all sensors and the battery, then prints them
#define RX2_PIN       16  // RO
#define MAX485_DE_RE  17  // RE + DE
#define TX2_PIN       5   // DI

#define BAT_EN_PIN    25  // turns the battery divider on
#define BAT_ADC_PIN   34

// (47k + 10k) / 10k. If the voltage is off, multiply by multimeter / printed
const float DIVIDER_RATIO = 5.70f;

#define READ_INTERVAL_MS 10000  // DO only updates every 10 s
#define RETRIES          3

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

void printFail(const char *name, uint8_t err) {
  Serial.printf("%-10s: ERROR (Modbus 0x%02X)\n", name, err);
}

void setup() {
  Serial.begin(115200);

  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  pinMode(BAT_EN_PIN, OUTPUT);
  digitalWrite(BAT_EN_PIN, LOW);
  analogReadResolution(12);
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_11db);

  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
  selectBaud(9600);

  Serial.println("--- Water Quality & Battery Monitor: TDS | pH | DO | Turbidity | Bat ---");
}

void loop() {
  uint16_t r[4];
  uint8_t err;

  Serial.println("==================================================");

  float adcMv = 0.0f;
  float vBat = readBatteryVoltage(&adcMv);
  int batPct = estimateLiFePO4Percent(vBat);
  Serial.printf("Battery   : %.2f V (%d%%) | ADC: %.1f mV\n", vBat, batPct, adcMv);

  // Uncomment the sensors that are connected

  // if (readSensor(TDS_ID, TDS_BAUD, 0x0000, 1, r, err))
  //   Serial.printf("TDS       : %u ppm\n", r[0]);
  // else printFail("TDS", err);

  // if (readSensor(DO_ID, DO_BAUD, 0x0011, 4, r, err))
  //   Serial.printf("DO        : %.2f mg/L | Sat: %.2f %% | Temp: %.2f C\n", r[3] / 100.0f, r[1] / 100.0f, r[0] / 100.0f);
  // else printFail("DO", err);

  if (readSensor(PH_ID, PH_BAUD, 0x0000, 2, r, err))
    Serial.printf("pH        : %.2f | Temp: %.1f C\n", r[0] / 100.0f, r[1] / 10.0f);
  else printFail("pH", err);

  // if (readSensor(TURB_ID, TURB_BAUD, 0x0000, 2, r, err))
  //   Serial.printf("Turbidity : %.1f NTU | Temp: %.1f C\n", r[0] / 10.0f, r[1] / 10.0f);
  // else printFail("Turbidity", err);

  Serial.println();
  delay(READ_INTERVAL_MS);
}
