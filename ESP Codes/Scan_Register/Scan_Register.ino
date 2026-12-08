#include <ModbusMaster.h>

#define MAX485_DE_RE 4 
ModbusMaster node;

void preTransmission()  { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { digitalWrite(MAX485_DE_RE, 0); }

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  // 4800 baud, 8N1 on GPIO 16 (RX) and GPIO 17 (TX)
  Serial2.begin(4800, SERIAL_8N1, 16, 17);

  node.begin(1, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("--- Starting Modbus Register Map Inspection ---");
}

void loop() {
  uint8_t result;

  Serial.println("\n--- [Function 0x03: Holding Registers (0x0000 - 0x0005)] ---");
  result = node.readHoldingRegisters(0x0000, 6);
  if (result == node.ku8MBSuccess) {
    for (int i = 0; i < 6; i++) {
      uint16_t val = node.getResponseBuffer(i);
      Serial.printf("Holding Reg 0x%04X: %u (Hex: 0x%04X)\n", i, val, val);
    }
  } else {
    Serial.printf("Holding Read Error: 0x%02X\n", result);
  }

  delay(500);

  Serial.println("--- [Function 0x04: Input Registers (0x0000 - 0x0005)] ---");
  result = node.readInputRegisters(0x0000, 6);
  if (result == node.ku8MBSuccess) {
    for (int i = 0; i < 6; i++) {
      uint16_t val = node.getResponseBuffer(i);
      Serial.printf("Input Reg 0x%04X:   %u (Hex: 0x%04X)\n", i, val, val);
    }
  } else {
    Serial.printf("Input Read Error: 0x%02X\n", result);
  }

  Serial.println("-------------------------------------------------------------");
  delay(3000);
}