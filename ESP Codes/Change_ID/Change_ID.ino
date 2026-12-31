#include <ModbusMaster.h>

#define MAX485_DE_RE 17
#define RX2_PIN      16
#define TX2_PIN      5

#define CURRENT_ID   1
#define NEW_ID       4

ModbusMaster node;

void preTransmission() {
  digitalWrite(MAX485_DE_RE, 1);
}

void postTransmission() {
  Serial2.flush();
  digitalWrite(MAX485_DE_RE, 0);
  delayMicroseconds(200);
  while (Serial2.available()) Serial2.read();
}

bool verifyNewID() {
  delay(250);
  node.begin(NEW_ID, Serial2);
  uint8_t res = node.readHoldingRegisters(0x0000, 2);
  if (res == node.ku8MBSuccess) {
    Serial.printf(">>> SUCCESS! TDS is now replying on ID %u @ 9600 baud! (Reg0=%u, Reg1=%u)\n",
                  NEW_ID, node.getResponseBuffer(0), node.getResponseBuffer(1));
    return true;
  }
  node.begin(CURRENT_ID, Serial2);
  return false;
}

bool tryWriteID(uint16_t reg) {
  Serial.printf("\nTesting register 0x%04X...\n", reg);

  // 1. Try Function 0x06 (Write Single Register)
  uint8_t res = node.writeSingleRegister(reg, NEW_ID);
  Serial.printf("  Func 0x06 result: 0x%02X\n", res);
  if (verifyNewID()) return true;

  // 2. Try Function 0x10 (Write Multiple Registers - 1 register)
  node.setTransmitBuffer(0, NEW_ID);
  res = node.writeMultipleRegisters(reg, 1);
  Serial.printf("  Func 0x10 result: 0x%02X\n", res);
  if (verifyNewID()) return true;

  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  Serial2.begin(9600, SERIAL_8N1, RX2_PIN, TX2_PIN);
  node.begin(CURRENT_ID, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  delay(1500);
  Serial.println("--- TDS Slave ID Writer (1 -> 4) ---");

  if (!tryWriteID(0x0003)) {
    if (!tryWriteID(0x0016)) {
      Serial.println("\nNeither 0x0003 nor 0x0016 changed the ID immediately.");
      Serial.println("Power-cycle the 12V TDS sensor for 5s and check if it moved to ID 4.");
    }
  }
}

void loop() {}