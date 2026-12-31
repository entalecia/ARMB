#include <ModbusMaster.h>

#define MAX485_DE_RE 17
ModbusMaster node;

void preTransmission() { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { digitalWrite(MAX485_DE_RE, 0); }

void setup() {
  Serial.begin(115200);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0); 
  
  // TDS and DO use 9600
  Serial2.begin(4800, SERIAL_8N1, 16, 5);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
  
  Serial.println("Starting Modbus High-ID Scanner...");
}

void loop() {
  uint8_t idsToTest[] = {1, 2, 3, 4, 254, 255};
  
  for (int i = 0; i < 6; i++) {
    uint8_t id = idsToTest[i];
    node.begin(id, Serial2);
    Serial.printf("Pinging ID %d... ", id);
    
    // The DO sensor doesn't answer this type of read
    uint8_t result = node.readInputRegisters(0x0000, 1);
    
    if (result == node.ku8MBSuccess) {
      Serial.println("SUCCESS! SENSOR FOUND.");
      Serial.printf(">>> Set your main code to Slave ID: %d <<<\n", id);
      while(1); // stop once found
    } else {
      Serial.println("Timeout (0xE2)");
    }
    delay(200); 
  }
  Serial.println("Scan complete. Retrying in 3 seconds...");
  delay(3000);
}
