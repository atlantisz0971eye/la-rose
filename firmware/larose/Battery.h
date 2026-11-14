// Battery level ESTIMATE. The board has no way to measure battery voltage
// (no pin is wired to it), so this counts consumption instead: it adds up an
// assumed current for whatever the board is doing, starting from the moment
// the user says the battery was full. Treat the result as a rough guide.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace Battery {
void begin();
void loop();

// The user confirms the battery is fully charged: restart the count.
void markFull();
// Usable capacity in mAh (default 1000). Returns false if out of range.
bool setCapacity(uint32_t mah);

// Adds the estimate to a status / info document.
void describe(JsonObject out);
}
