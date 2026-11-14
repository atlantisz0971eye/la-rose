// Master switch for everything that sends raw pictures or sound off the
// board (snapshots, live view, later recordings). Off after every boot.
// Ambient sensing is not gated: it only sends numbers computed on the board.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace MediaGate {
void begin();
// Returns true once when the switch has just turned itself off.
bool pollExpired();

bool enabled();
// Turns media on for `minutes` (1-60). A remote request is refused when the
// owner has disallowed remote enabling in the admin page.
bool enable(uint16_t minutes, bool fromRemote);
void disable();

bool remoteAllowed();
void setRemoteAllowed(bool allowed);

void describe(JsonObject out);
}
