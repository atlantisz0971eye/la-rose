// Persistent settings stored in NVS. Values saved here override secrets.h.
#pragma once
#include <Arduino.h>

namespace Settings {
String wifiSsid();
String wifiPass();
void saveWifi(const String &ssid, const String &pass);
}
