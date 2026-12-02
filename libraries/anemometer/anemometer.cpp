#include "anemometer.hpp"
#include <chrono>
#include <cmath>

using namespace std;
using namespace std::chrono;

// ========= Pin assignments =========
// Anemometer reed switch: use any GPIO with interrupt capability

const int ANEMOMETER_PIN = 27;         // TODO: set your anemometer pin
const bool ANEMO_PULLUP = true;        // enable internal pullup if needed

// ========= Anemometer calibration =========
// Provided spec: 1 rotation = 2 pulses, and wind speed (m/s) = Hz * 0.34
// Here Hz is the pulse frequency (pulses per second).
// To fit generic formula: m/s = (pps / PPR) * MPR
// choose: PPR = 2, MPR = PPR * 0.34 = 0.68 so that m/s = pps * 0.34
const float ANEMO_PULSES_PER_ROTATION = 2.0f;
const float ANEMO_MPS_PER_ROTATION = 0.68f; // 2 pulses/rotation, 0.34 m/s per pulse Hz

// Calculation window for pulse frequency (ms)
const int ANEMO_WINDOW_MS = 2000;
const int WIFI_RECONNECT_INTERVAL_MS = 5000;
int lastWifiReconnectAttempt = 0;

volatile int anemoPulseCount = 0; // ISR incremented
volatile int anemoLastMicros = 0; // for simple debounce
int lastWindowStart = 0;
int lastWindowPulses = 0;
float lastPulsesPerSec = 0.0f;

// ========= Sensor reading helpers =========
void updateAnemoWindow() {

    auto start = steady_clock::now();
    int now = duration_cast<milliseconds>(steady_clock::now()-start).count();

  int elapsed = now - lastWindowStart;
  if (elapsed >= ANEMO_WINDOW_MS) {
    uint32_t pulses = anemoPulseCount;
    uint32_t pulsesInWindow = pulses - lastWindowPulses;
    float seconds = (float)elapsed / 1000.0f;
    lastPulsesPerSec = (seconds > 0.0f) ? (pulsesInWindow / seconds) : 0.0f;
    lastWindowStart = now;
    lastWindowPulses = pulses;
  }
}

float computeWindSpeedMps(float pulsesPerSec) {
  if (ANEMO_PULSES_PER_ROTATION <= 0.0f) return std::nan("");
  float rps = pulsesPerSec / ANEMO_PULSES_PER_ROTATION;
  return rps * ANEMO_MPS_PER_ROTATION;
}

float pps = lastPulsesPerSec;
  float mps = computeWindSpeedMps(pps);
  float rpm = (ANEMO_PULSES_PER_ROTATION > 0.0f) ? (pps / ANEMO_PULSES_PER_ROTATION) * 60.0f : NAN;
  float kmh = std::isnan(mps) ? NAN : (mps * 3.6f);
