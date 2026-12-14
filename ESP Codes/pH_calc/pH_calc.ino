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


// --- Field recalibration (bypasses the sensor's own internal cal, which
// cannot be persisted over Modbus on this unit) ---
// The sensor's raw signal register (0x0002) was measured directly in both
// buffers after the sensor's own electrode response was found to be
// severely attenuated vs. its factory calibration constants:
//   pH 4.01 buffer -> raw count ~2057
//   pH 9.18 buffer -> raw count ~2032
// We compute pH from this raw count ourselves using those real, measured
// points instead of trusting register 0x0000 (which uses the sensor's
// stale/un-rewritable factory calibration).
const float CAL_COUNT_PH4 = 2059.0f;
const float CAL_PH4       = 4.01f;
const float CAL_COUNT_PH9 = 2035.0f;
const float CAL_PH9       = 9.18f;

float countToPH(float raw) {
  return CAL_PH4 + (raw - CAL_COUNT_PH4) * (CAL_PH9 - CAL_PH4) / (CAL_COUNT_PH9 - CAL_COUNT_PH4);
}

// The electrode's live signal span is only ~25 counts between pH4 and pH9.18
// (a healthy probe would normally span ~270+), so each +-1 count of ADC
// jitter swings the computed pH by ~0.2 units. We smooth this out with a
// rolling average of the raw count across several reads before converting
// to pH, trading a few seconds of lag for a much steadier reading.
const int SMOOTH_N = 10;
float countHistory[SMOOTH_N];
int countHistoryLen = 0;
int countHistoryIdx = 0;

float smoothedCount(uint16_t newCount) {
  countHistory[countHistoryIdx] = newCount;
  countHistoryIdx = (countHistoryIdx + 1) % SMOOTH_N;
  if (countHistoryLen < SMOOTH_N) countHistoryLen++;
  float sum = 0;
  for (int i = 0; i < countHistoryLen; i++) sum += countHistory[i];
  return sum / countHistoryLen;
}

// The reference junction is degraded enough that any small disturbance
// (bumping the probe/cable, a passing air bubble, static, etc.) can trigger
// a slow multi-minute "ring" in the raw count that eventually settles back
// near its prior baseline, even though nothing about the real solution
// changed. Because our signal span is so compressed, that ring gets
// stretched into wild, physically-impossible pH swings. We hold off on
// reporting a fresh value until the raw count has been quiet (not drifting)
// for a few seconds, and we clamp the math to a sane 0-14 range so a
// transient never prints a bogus negative/huge number.
const int STABLE_TOLERANCE = 1;     // max count drift across the full SMOOTH_N-second window to call it "settled"

float reportedPH = NAN;
bool  everStable = false;

void loop() {
  // Read 3 registers starting from 0x0000: pH(sensor), temp, raw count
  uint8_t result = node.readHoldingRegisters(0x0000, 3);

  if (result == node.ku8MBSuccess) {
    uint16_t rawpH          = node.getResponseBuffer(0);
    uint16_t rawTemperature = node.getResponseBuffer(1);
    uint16_t rawCount       = node.getResponseBuffer(2);

    // Scaling:
    // Temperature is fixed at /10.0 (247 -> 24.7 C)
    float temperatureC   = rawTemperature / 10.0f;
    float pHvalue_sensor = rawpH / 100.0f;             // sensor's own (unreliable) calc
    float avgCount       = smoothedCount(rawCount);

    bool settled = countHistoryLen >= SMOOTH_N &&
                   fabs(countHistory[countHistoryIdx] - avgCount) <= STABLE_TOLERANCE;
    // countHistory[countHistoryIdx] currently holds the OLDEST sample in the
    // ring buffer (about to be overwritten next read) -> compares "now" vs
    // "SMOOTH_N readings ago" to confirm the signal isn't still drifting.

    if (settled) {
      float raw = countToPH(avgCount);
      reportedPH = raw < 0 ? 0 : (raw > 14 ? 14 : raw);  // clamp to physically possible range
      everStable = true;
    }

    if (everStable) {
      Serial.printf("pH: %6.2f %s (sensor raw: %5.1f, raw count: %u, avg: %6.2f) | Water Temp: %4.1f C\n",
                    reportedPH, settled ? " " : "(settling...)", pHvalue_sensor, rawCount, avgCount, temperatureC);
    } else {
      Serial.printf("pH: settling... (sensor raw: %5.1f, raw count: %u, avg: %6.2f) | Water Temp: %4.1f C\n",
                    pHvalue_sensor, rawCount, avgCount, temperatureC);
    }
  } else {
    Serial.printf("Modbus Error: 0x%02X\n", result);
  }

  delay(1000);
}