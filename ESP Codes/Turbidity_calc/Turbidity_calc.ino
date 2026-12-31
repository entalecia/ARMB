#include <ModbusMaster.h>

#define MAX485_DE_RE 17
ModbusMaster node;

void preTransmission()  { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { digitalWrite(MAX485_DE_RE, 0); }

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  Serial2.begin(4800, SERIAL_8N1, 16, 5);

  node.begin(4, Serial2);  // ID is stored in register 0x07D0
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("--- Turbidity & Water Temp Monitor Online ---");
}

void loop() {
  uint8_t result = node.readHoldingRegisters(0x0000, 2);

  if (result == node.ku8MBSuccess) {
    uint16_t rawTurbidity   = node.getResponseBuffer(0);
    uint16_t rawTemperature = node.getResponseBuffer(1);

    // Both values are x10
    float temperatureC = rawTemperature / 10.0f;
    float turbidityNTU = rawTurbidity / 10.0f; 

    Serial.printf("Turbidity: %6.1f NTU (Raw: %4u) | Water Temp: %4.1f °C\n", 
                  turbidityNTU, rawTurbidity, temperatureC);
  } else {
    Serial.printf("Modbus Error: 0x%02X\n", result);
  }

  delay(1500);
}
