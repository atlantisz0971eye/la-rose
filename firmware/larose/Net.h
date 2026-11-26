// WiFi: joins whichever saved network is in range and switches to another
// saved one when the connection is lost. Opens a setup hotspot when none is.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

namespace Net {
void begin();
void loop();
bool online();   // joined a network as a station
bool apMode();   // running the setup hotspot instead
String ip();
String ssid();   // network joined, or the setup hotspot name
int rssi();

// Why the last attempt to join a saved network failed: "" (no failure),
// "not_found", "wrong_password" or "failed". wantedSsid() is the name tried.
const char *joinError();
String wantedSsid();

// Scans for nearby 2.4 GHz networks and adds {ssid, rssi, secure} entries,
// strongest first. Returns false if the scan could not run.
bool scan(JsonArray out);
}
