// Camera on the XIAO ESP32S3 Sense expansion board (OV2640 / OV3660), JPEG output.
// Needs PSRAM: build with the board option PSRAM = "OPI PSRAM".
#pragma once
#include <Arduino.h>

struct CameraFrame {
  const uint8_t *data = nullptr;
  size_t length = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  void *handle = nullptr;  // driver buffer, give back with Camera::release()
};

namespace Camera {
bool begin();
bool present();
const char *sensorName();

// Supported size names, smallest first, terminated by nullptr.
const char *const *sizeNames();
bool isValidSize(const char *name);

// Captures one JPEG frame at the given size ("QVGA", "VGA", "SVGA").
// Returns false on failure. A successful frame must be released.
bool capture(const char *sizeName, CameraFrame &frame);
void release(CameraFrame &frame);

// Captures a tiny frame with a fixed daylight white balance, for measuring
// light on the board. Not meant to be looked at: colours are left uncorrected
// on purpose so they reflect the colour of the light.
bool captureForAnalysis(CameraFrame &frame);

// Current auto-exposure state read back from the sensor: exposure time in
// sensor lines and analogue gain. Returns false on sensors without support.
bool exposure(uint32_t &lines, float &gain);
}
