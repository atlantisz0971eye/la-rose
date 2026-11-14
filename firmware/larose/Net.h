// WiFi: joins the saved network, or opens a setup hotspot if that fails.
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

// Why the last attempt to join the saved network failed: "" (no failure),
// "not_found", "wrong_password" or "failed". wantedSsid() is the name tried.
const char *joinError();
String wantedSsid();

// Scans for nearby 2.4 GHz networks and adds {ssid, rssi, secure} entries,
// strongest first. Returns false if the scan could not run.
bool scan(JsonArray out);
}
