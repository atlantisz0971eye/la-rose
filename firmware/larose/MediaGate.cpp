#include "MediaGate.h"
#include <Preferences.h>

namespace {
const char *NVS_NAMESPACE = "larose";
const uint16_t MIN_MINUTES = 1;
const uint16_t MAX_MINUTES = 60;

bool on = false;
uint32_t startMs = 0;
uint32_t durationMs = 0;
bool allowRemote = true;
}

void MediaGate::begin() {
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, true);
  allowRemote = prefs.getBool("media_remote", true);
  prefs.end();
}

bool MediaGate::pollExpired() {
  if (!on || millis() - startMs < durationMs) return false;
  on = false;
  return true;
}

bool MediaGate::enabled() {
  return on && millis() - startMs < durationMs;
}

bool MediaGate::enable(uint16_t minutes, bool fromRemote) {
  if (fromRemote && !allowRemote) return false;
  on = true;
  startMs = millis();
  durationMs = constrain(minutes, MIN_MINUTES, MAX_MINUTES) * 60000UL;
  return true;
}

void MediaGate::disable() {
  on = false;
}

bool MediaGate::remoteAllowed() {
  return allowRemote;
}

void MediaGate::setRemoteAllowed(bool allowed) {
  allowRemote = allowed;
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putBool("media_remote", allowed);
  prefs.end();
}

void MediaGate::describe(JsonObject out) {
  bool active = enabled();
  out["enabled"] = active;
  out["remainingSec"] = active ? (durationMs - (millis() - startMs)) / 1000 : 0;
  out["remoteAllowed"] = allowRemote;
}
