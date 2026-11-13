// WiFi: joins the saved network, or opens a setup hotspot if that fails.
#pragma once
#include <Arduino.h>

namespace Net {
void begin();
void loop();
bool online();   // joined a network as a station
bool apMode();   // running the setup hotspot instead
String ip();
String ssid();   // network joined, or the setup hotspot name
int rssi();
}
