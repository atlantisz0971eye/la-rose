// Config center: the single source of truth for which features are active.
// Projects declare what they need (with a time-to-live); the effective config
// is the union of all unexpired demands, unless a manual override is set.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

struct Need {
  bool imu = false;
  uint16_t imuRate = 0;  // Hz, one of the supported rates when imu is true
};

enum class ManualMode : uint8_t { Auto, On, Off };

namespace Demand {
// Record (or refresh) a project's demand. A demand that needs nothing, or a
// ttl of 0, removes the project's entry.
void set(const char *project, const Need &need, uint32_t ttlSec);

void setManual(ManualMode mode, uint16_t rate);
ManualMode manualMode();
uint16_t manualRate();
const char *manualModeName();

// Current effective config (expired demands are dropped first).
Need effective();

// Returns true once each time the effective config has changed.
bool pollChanged();

// Rounds a requested rate up to the nearest supported one.
uint16_t normalizeRate(uint32_t requested);

// Fills `out` with the list of live demands, for status and the admin API.
void describe(JsonArray out);
}
