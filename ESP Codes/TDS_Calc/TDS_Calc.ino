#include <ModbusMaster.h>

#define MAX485_DE_RE 17
ModbusMaster node;

void preTransmission()  { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { digitalWrite(MAX485_DE_RE, 0); }

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  Serial2.begin(9600, SERIAL_8N1, 16, 5);

  node.begin(1, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("--- TDS Monitor Online ---");
}

void loop() {
  uint8_t result = node.readHoldingRegisters(0x0000, 1);

  if (result == node.ku8MBSuccess) {
    Serial.printf("TDS: %u ppm\n", node.getResponseBuffer(0));
  } else {
    Serial.printf("Modbus Error: 0x%02X\n", result);
  }

  delay(1500);
}
