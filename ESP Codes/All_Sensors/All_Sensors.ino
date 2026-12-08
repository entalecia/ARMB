#include <ModbusMaster.h>

// Reads TDS, pH, DO and Turbidity sensors on one shared RS485 bus, prints one block, waits, repeats.
// Wiring: RO->GPIO16 (via 10k/20k divider), DI->GPIO17, DE+RE->GPIO4, common GND.
#define MAX485_DE_RE 4
#define RX2_PIN      16
#define TX2_PIN      17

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

void printFail(const char *name, uint8_t err) {
  Serial.printf("%-10s: ERROR (Modbus 0x%02X)\n", name, err);
}

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
  selectBaud(9600);

  Serial.println("--- Water Quality Monitor: TDS | pH | DO | Turbidity ---");
}

void loop() {
  uint16_t r[4];
  uint8_t err;

  // 9600-baud sensors first, then 4800-baud sensors, to minimise baud switching.
  Serial.println("==================================================");

  // TDS: reg0 = TDS (ppm), reg1 = temperature (x0.1 C)
  if (readSensor(TDS_ID, TDS_BAUD, 0x0000, 2, r, err))
    Serial.printf("TDS       : %u ppm | Temp: %.1f C\n", r[0], r[1] / 10.0f);
  else printFail("TDS", err);

  // DO: 0x11 temp, 0x12 saturation, 0x14 DO (all x0.01)
  if (readSensor(DO_ID, DO_BAUD, 0x0011, 4, r, err))
    Serial.printf("DO        : %.2f mg/L | Sat: %.2f %% | Temp: %.2f C\n", r[3] / 100.0f, r[1] / 100.0f, r[0] / 100.0f);
  else printFail("DO", err);

  // pH: reg0 = pH (x0.01), reg1 = temperature (x0.1 C)
  if (readSensor(PH_ID, PH_BAUD, 0x0000, 2, r, err))
    Serial.printf("pH        : %.2f | Temp: %.1f C\n", r[0] / 100.0f, r[1] / 10.0f);
  else printFail("pH", err);

  // Turbidity: reg0 = turbidity (x0.1 NTU), reg1 = temperature (x0.1 C)
  if (readSensor(TURB_ID, TURB_BAUD, 0x0000, 2, r, err))
    Serial.printf("Turbidity : %.1f NTU | Temp: %.1f C\n", r[0] / 10.0f, r[1] / 10.0f);
  else printFail("Turbidity", err);

  Serial.println();
  delay(READ_INTERVAL_MS);
}
