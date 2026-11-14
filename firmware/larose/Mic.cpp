#include "Mic.h"
#include <ESP_I2S.h>

namespace {
// Pins from Seeed's documentation for the Sense expansion board
const int PIN_PDM_CLK = 42;
const int PIN_PDM_DATA = 41;
const size_t STARTUP_SAMPLES_TO_DROP = 3200;  // the first ~200 ms is a settling ramp

I2SClass i2s;
bool ready = false;
}

bool Mic::begin() {
  i2s.setPinsPdmRx(PIN_PDM_CLK, PIN_PDM_DATA);
  if (!i2s.begin(I2S_MODE_PDM_RX, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) return false;
  ready = true;

  int16_t scratch[320];
  for (size_t dropped = 0; dropped < STARTUP_SAMPLES_TO_DROP; dropped += 320) read(scratch, 320);
  return true;
}

bool Mic::present() {
  return ready;
}

size_t Mic::read(int16_t *samples, size_t count) {
  if (!ready) return 0;
  return i2s.readBytes((char *)samples, count * sizeof(int16_t)) / sizeof(int16_t);
}
