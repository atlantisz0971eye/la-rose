#include "Settings.h"
#include <Preferences.h>
#include "secrets.h"

namespace {
const char *NVS_NAMESPACE = "larose";

String readString(const char *key, const char *fallback) {
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, true);
  String value = prefs.isKey(key) ? prefs.getString(key, fallback) : String(fallback);
  prefs.end();
  return value;
}
}

String Settings::wifiSsid() {
  return readString("ssid", WIFI_SSID);
}

String Settings::wifiPass() {
  return readString("pass", WIFI_PASS);
}

void Settings::saveWifi(const String &ssid, const String &pass) {
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
}
