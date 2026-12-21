#include "pedometer.h"
#include <Arduino.h>
#include <math.h>
#include "board_waveshare.h"
#include "config.h"

namespace pedometer {
namespace {
bool ok = false, firstRead = true;
uint32_t lastSample = 0, lastStep = 0;
}

void begin() { ok = board::imuEnabled(); }   // QMI8658 de la carte Waveshare
bool available() { return ok; }

uint32_t msUntilNextSample() {
  if (!ok) return UINT32_MAX;
  uint32_t dt = millis() - lastSample;
  return dt >= IMU_PERIOD_MS ? 0 : IMU_PERIOD_MS - dt;
}

bool poll() {
  if (!ok) return false;
  uint32_t now = millis();
  if (now - lastSample < IMU_PERIOD_MS) return false;
  lastSample = now;
  float ax, ay, az;
  if (!board::imuGetAccel(&ax, &ay, &az)) return false;   // en g
  if (firstRead) { firstRead = false; return false; }      // comme l'original : 1re lecture ignorée
  float userForce = fabsf(sqrtf(ax * ax + ay * ay + az * az) - 1.0f);
  if (userForce > STEP_THRESHOLD_G && now - lastStep > STEP_DELAY_MS) {
    lastStep = now;
    return true;
  }
  return false;
}
}  // namespace pedometer
