// PDM microphone on the XIAO ESP32S3 Sense expansion board (16 kHz mono).
#pragma once
#include <Arduino.h>

namespace Mic {
const uint32_t SAMPLE_RATE = 16000;

bool begin();
bool present();
// Blocks until `count` samples are read (count / 16000 seconds). Returns the
// number of samples actually read.
size_t read(int16_t *samples, size_t count);
}
