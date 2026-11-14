// Config center: the single source of truth for which features are active.
// Projects declare what they need (with a time-to-live); the effective config
// is the union of all unexpired demands, unless a manual override is set.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

struct Need {
  bool imu = false;
  uint16_t imuRate = 0;  // Hz, one of the supported rates when imu is true

  // Live camera stream (frames pushed over MQTT, nothing stored).
  bool camera = false;
  uint8_t cameraFps = 0;       // one of the supported frame rates
  char cameraSize[8] = "";     // "QVGA" or "VGA"

  // Ambient sensing: light and sound reduced to numbers on the board.
  bool ambient = false;
  uint8_t ambientPeriod = 0;   // seconds between readings

  bool any() const {
    return imu || camera || ambient;
  }
  bool operator==(const Need &other) const {
    return imu == other.imu && imuRate == other.imuRate && camera == other.camera
           && cameraFps == other.cameraFps && strcmp(cameraSize, other.cameraSize) == 0
           && ambient == other.ambient && ambientPeriod == other.ambientPeriod;
  }
};

enum class ManualMode : uint8_t { Auto, On, Off };

namespace Demand {
// Record (or refresh) a project's demand. A demand that needs nothing, or a
// ttl of 0, removes the project's entry.
void set(const char *project, const Need &need, uint32_t ttlSec);

// Manual override for IMU reporting only; the camera stream is always demand-driven.
void setManual(ManualMode mode, uint16_t rate);
ManualMode manualMode();
uint16_t manualRate();
const char *manualModeName();

// Current effective config (expired demands are dropped first).
Need effective();

// Returns true once each time the effective config has changed.
bool pollChanged();

// Rounds requested values to the nearest supported ones.
uint16_t normalizeRate(uint32_t requested);
uint8_t normalizeCameraFps(uint32_t requested);
const char *normalizeCameraSize(const char *requested);
uint8_t normalizeAmbientPeriod(uint32_t requested);

// Fills `out` with the list of live demands, for status and the admin API.
void describe(JsonArray out);
}
