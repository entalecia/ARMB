#include <ModbusMaster.h>

// SN-3003-PH-N01-202T integrated pH transmitter: live monitor + two-point calibration.
// Sensor supply must be 7-30 V DC (manual). RS485: RO -> GPIO16, RE+DE -> GPIO17, DI -> GPIO5.
//
// Calibration, from the Serial Monitor (115200 baud, newline line ending):
//   1. Probe in the pH 4.01 buffer, wait for "steady", send:  cal4
//   2. Rinse, probe in the pH 9.18 buffer, wait for "steady", send:  cal9
// The result is stored inside the sensor, so every other sketch benefits from it.
#define RX2_PIN       16
#define MAX485_DE_RE  17
#define TX2_PIN       5
#define PH_ID         2
#define PH_BAUD       4800

#define REG_LIVE      0x0000  // pH x100, temperature x10, raw electrode signal (raw is undocumented)
#define REG_CALIBRATE 0x0120  // write {point 1|2, buffer pH x100} together with function 0x10

// Raw signal scale, from the sensor's own stored voltage calibration (+100 mV = 2174, -100 mV = 1926).
const float RAW_ZERO      = 2050.0f;
const float RAW_PER_MV    = 1.24f;
// Factory calibration expects about +127 mV at pH 4.01 and -89 mV at pH 9.18.
// Calibration is refused far from that: it would only hide a faulty electrode.
const float MIN_MV_PH4    = 80.0f;
const float MAX_MV_PH9    = -50.0f;

const int   WINDOW        = 30;    // readings (about 30 s) used to judge "steady"
const float STEADY_MV     = 3.0f;  // max spread across the window

ModbusMaster node;
float history[WINDOW];
int   samples = 0;

void preTransmission()  { digitalWrite(MAX485_DE_RE, 1); }
void postTransmission() { digitalWrite(MAX485_DE_RE, 0); }

bool isSteady() {
  if (samples < WINDOW) return false;
  float lo = history[0], hi = history[0];
  for (int i = 1; i < WINDOW; i++) {
    lo = min(lo, history[i]);
    hi = max(hi, history[i]);
  }
  return hi - lo <= STEADY_MV;
}

void calibrate(uint16_t point, uint16_t phX100, float mv) {
  if (!isSteady()) {
    Serial.println(">> Not calibrated: signal is not steady yet. Wait and try again.");
    return;
  }
  if ((point == 1 && mv < MIN_MV_PH4) || (point == 2 && mv > MAX_MV_PH9)) {
    Serial.printf(">> Not calibrated: %+.0f mV is too weak for pH %.2f (need %s %+.0f mV). Check buffer and electrode.\n",
                  mv, phX100 / 100.0f, point == 1 ? "above" : "below", point == 1 ? MIN_MV_PH4 : MAX_MV_PH9);
    return;
  }
  node.setTransmitBuffer(0, point);
  node.setTransmitBuffer(1, phX100);
  uint8_t err = node.writeMultipleRegisters(REG_CALIBRATE, 2);
  if (err == node.ku8MBSuccess)
    Serial.printf(">> Point %u accepted at pH %.2f (%+.0f mV). The reading should now move to that value.\n",
                  point, phX100 / 100.0f, mv);
  else
    Serial.printf(">> Calibration failed: Modbus error 0x%02X\n", err);
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);
  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, 0);

  Serial2.begin(PH_BAUD, SERIAL_8N1, RX2_PIN, TX2_PIN);
  node.begin(PH_ID, Serial2);
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  Serial.println("--- pH monitor | commands: cal4 (in pH 4.01), cal9 (in pH 9.18) ---");
}

void loop() {
  uint8_t err = node.readHoldingRegisters(REG_LIVE, 3);
  if (err != node.ku8MBSuccess) {
    Serial.printf("Modbus error: 0x%02X\n", err);
    samples = 0;
    delay(1000);
    return;
  }

  float pH   = node.getResponseBuffer(0) / 100.0f;
  float temp = (int16_t)node.getResponseBuffer(1) / 10.0f;
  float mv   = (node.getResponseBuffer(2) - RAW_ZERO) / RAW_PER_MV;

  for (int i = WINDOW - 1; i > 0; i--) history[i] = history[i - 1];
  history[0] = mv;
  if (samples < WINDOW) samples++;

  Serial.printf("pH: %5.2f | electrode: %+5.0f mV | %4.1f C | %s\n",
                pH, mv, temp, isSteady() ? "steady" : "settling...");

  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (cmd == "cal4")      calibrate(1, 401, mv);
    else if (cmd == "cal9") calibrate(2, 918, mv);
    else if (cmd.length())  Serial.println(">> Unknown command. Use cal4 or cal9.");
  }
  delay(1000);
}
