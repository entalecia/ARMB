#include <ModbusMaster.h>

// S6A optical DO sensor: Modbus RTU, ID 3 (changed from 1 by writing holding reg 0x000A with function 0x10), 9600 8N1, function 0x03 (0x04 is not supported).
// Wiring: RO->GPIO16 (via 10k/20k divider), DI->GPIO5, DE+RE->GPIO17, common GND.
// RS485 A/B must be wired so the sensor answers (they were swapped vs. the first attempt).
#define MAX485_DE_RE 17
#define RX2_PIN      16
#define TX2_PIN      5
#define SENSOR_ID    3
#define SENSOR_BAUD  9600

// Holding registers, values scaled x100. The sensor refreshes every 10 s.
#define REG_TEMP_C   0x0011
#define REG_SAT_PCT  0x0012
#define REG_DO_MGL   0x0014

ModbusMaster node;

void preTransmission()  { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { Serial2.flush(); digitalWrite(MAX485_DE_RE, 0); }

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  Serial2.begin(SENSOR_BAUD, SERIAL_8N1, RX2_PIN, TX2_PIN);
  node.begin(SENSOR_ID, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("--- S6A Dissolved Oxygen (ID 3 @ 9600 8N1) ---");
}

void loop() {
  uint8_t res = node.readHoldingRegisters(REG_TEMP_C, 4);  // 0x11..0x14
  if (res == node.ku8MBSuccess) {
    float temp = node.getResponseBuffer(REG_TEMP_C - REG_TEMP_C) / 100.0f;
    float sat  = node.getResponseBuffer(REG_SAT_PCT - REG_TEMP_C) / 100.0f;
    float doMg = node.getResponseBuffer(REG_DO_MGL - REG_TEMP_C) / 100.0f;
    Serial.printf("DO: %.2f mg/L | Sat: %.2f %% | Temp: %.2f C\n", doMg, sat, temp);
  } else {
    Serial.printf("Modbus error 0x%02X\n", res);
  }
  delay(2000);
}
