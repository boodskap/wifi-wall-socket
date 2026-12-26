// Temperature and, in the wall socket, current.
#pragma once
#include <Arduino.h>
#include "config.h"
#include "readings.h"
#include "switch_core.h"

static void startSensors() {
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
}
static Look readSensors() {
  Look l;
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(PIN_TEMP);
  l.tempC = tempFromMilliVolts(sum / 16.0f);
#if !PRODUCT_BULB
  // 100 ms is 5 whole waves at 50 Hz and 6 at 60 Hz
  WaveMeter wave;
  const uint32_t from = micros();
  while (micros() - from < 100000) wave.add(analogReadMilliVolts(PIN_CURRENT));
  l.amps = wave.amps(AMPS_PER_VOLT);
#endif
  return l;
}
