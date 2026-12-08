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

  node.begin(2, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("--- pH & Water Temp Monitor Online ---");
}


void loop() {
  // Read 2 registers starting from 0x0000
  uint8_t result = node.readHoldingRegisters(0x0000, 2);

  if (result == node.ku8MBSuccess) {
    uint16_t rawpH   = node.getResponseBuffer(0);
    uint16_t rawTemperature = node.getResponseBuffer(1);

    // Scaling: 
    // Temperature is fixed at /10.0 (247 -> 24.7 C)
    // pH is commonly /100.0 
    float temperatureC = rawTemperature / 10.0f;
    float pHvalue = rawpH / 100.0f; 

    Serial.printf("pH: %6.1f | Water Temp: %4.1f °C\n", 
                  pHvalue, temperatureC);
  } else {
    Serial.printf("Modbus Error: 0x%02X\n", result);
  }

  delay(1500);
}