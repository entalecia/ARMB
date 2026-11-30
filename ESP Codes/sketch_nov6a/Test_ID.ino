#include <ModbusMaster.h>

#define MAX485_DE_RE 4 
ModbusMaster node;

void preTransmission() { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { digitalWrite(MAX485_DE_RE, 0); }

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0); 
  
  // Try 4800 baud
  Serial2.begin(4800, SERIAL_8N1, 16, 17);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
  
  Serial.println("Starting Modbus High-ID Scanner...");
}

void loop() {
  // Common factory IDs for environmental sensors
  uint8_t idsToTest[] = {1, 2, 3, 4, 254, 255};
  
  for (int i = 0; i < 6; i++) {
    uint8_t id = idsToTest[i];
    node.begin(id, Serial2);
    Serial.printf("Pinging ID %d... ", id);
    
    // Test using Input Registers (0x04)
    uint8_t result = node.readInputRegisters(0x0000, 1);
    
    if (result == node.ku8MBSuccess) {
      Serial.println("SUCCESS! SENSOR FOUND.");
      Serial.printf(">>> Set your main code to Slave ID: %d <<<\n", id);
      while(1); // Halt here once found
    } else {
      Serial.println("Timeout (0xE2)");
    }
    delay(200); 
  }
  Serial.println("Scan complete. Retrying in 3 seconds...");
  delay(3000);
}