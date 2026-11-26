// Persistent settings stored in NVS.
#pragma once
#include <Arduino.h>

struct WifiNetwork {
  String ssid;
  String pass;
  bool builtin = false;  // the default from secrets.h, cannot be forgotten
};

namespace Settings {
const size_t MAX_WIFI_NETWORKS = 5;  // saved ones, the built-in default comes on top

// Fills `out` with the known networks, most recently saved first and the
// secrets.h default (if any) last. `max` should be MAX_WIFI_NETWORKS + 1.
size_t wifiNetworks(WifiNetwork *out, size_t max);

// Saves a network at the front of the list. A network with the same name is
// replaced; the oldest one is dropped when the list is full.
void saveWifi(const String &ssid, const String &pass);

// Removes a saved network. Returns false if it was not in the list.
bool forgetWifi(const String &ssid);
}
