// The sums behind the sensors, without Arduino parts, for the computer tests.
#pragma once
#include <math.h>
#include <stdint.h>

// 10 k heat sensor (B 3950) to ground, 10 k to 3.3 V. NAN: broken wire or short.
inline float tempFromMilliVolts(float mv) {
  if (!(mv > 80 && mv < 2900)) return NAN;
  const float r = 10000 * mv / (3300 - mv);
  return 1 / (1 / 298.15f + logf(r / 10000) / 3950) - 273.15f;
}

// The alternating part of a voltage that swings around 1.65 V.
class WaveMeter {
 public:
  void add(float mv) { n_++; const double d = mv - mean_; mean_ += d / n_; m2_ += d * (mv - mean_); }
  // NAN: the resting voltage is wrong, so the sensor or its parts are broken
  float amps(float ampsPerVolt) const {
    if (n_ < 50 || mean_ < 1300 || mean_ > 2000) return NAN;
    const float a = (float)(sqrt(m2_ / n_) / 1000) * ampsPerVolt;
    return a < 0.004f * ampsPerVolt ? 0 : a;   // noise
  }
 private:
  uint32_t n_ = 0;
  double mean_ = 0, m2_ = 0;
};
