// Ambient sensing: reduces the camera and microphone to a few numbers on the
// board itself (light level, colour temperature, loudness, pitch). Only those
// numbers are sent; no picture or sound leaves the board.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace Ambient {
void loop();

// Takes one measurement now and writes it into `out` as
// {"light": {...} | null, "sound": {...} | null}. Blocks for ~0.2 s.
void measure(JsonObject out);
}
