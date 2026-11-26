#include "Settings.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include "secrets.h"

namespace {
const char *NVS_NAMESPACE = "larose";
const char *KEY_NETWORKS = "nets";  // JSON array of {"s": ssid, "p": password}

// Reads the saved list. Firmware up to 0.3.0 kept a single network under
// "ssid" / "pass"; that one is carried over until the list is first written.
size_t readSaved(WifiNetwork *out, size_t max) {
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, true);
  size_t count = 0;
  if (prefs.isKey(KEY_NETWORKS)) {
    JsonDocument doc;
    if (!deserializeJson(doc, prefs.getString(KEY_NETWORKS, "[]"))) {
      for (JsonObject item : doc.as<JsonArray>()) {
        if (count >= max) break;
        out[count].ssid = item["s"] | "";
        out[count].pass = item["p"] | "";
        if (out[count].ssid.length() > 0) count++;
      }
    }
  } else if (max > 0 && prefs.isKey("ssid")) {
    out[0].ssid = prefs.getString("ssid", "");
    out[0].pass = prefs.getString("pass", "");
    if (out[0].ssid.length() > 0) count = 1;
  }
  prefs.end();
  return count;
}

void writeSaved(const WifiNetwork *list, size_t count) {
  JsonDocument doc;
  JsonArray items = doc.to<JsonArray>();
  for (size_t i = 0; i < count; i++) {
    JsonObject item = items.add<JsonObject>();
    item["s"] = list[i].ssid;
    item["p"] = list[i].pass;
  }
  String text;
  serializeJson(doc, text);
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putString(KEY_NETWORKS, text);
  prefs.end();
}
}

size_t Settings::wifiNetworks(WifiNetwork *out, size_t max) {
  size_t count = readSaved(out, min(max, MAX_WIFI_NETWORKS));
  String fallback = WIFI_SSID;
  if (fallback.length() == 0 || count >= max) return count;
  for (size_t i = 0; i < count; i++) {
    if (out[i].ssid == fallback) return count;  // a saved entry overrides it
  }
  out[count].ssid = fallback;
  out[count].pass = WIFI_PASS;
  out[count].builtin = true;
  return count + 1;
}

void Settings::saveWifi(const String &ssid, const String &pass) {
  WifiNetwork old[MAX_WIFI_NETWORKS];
  size_t oldCount = readSaved(old, MAX_WIFI_NETWORKS);

  WifiNetwork list[MAX_WIFI_NETWORKS];
  list[0].ssid = ssid;
  list[0].pass = pass;
  size_t count = 1;
  for (size_t i = 0; i < oldCount && count < MAX_WIFI_NETWORKS; i++) {
    if (old[i].ssid != ssid) list[count++] = old[i];
  }
  writeSaved(list, count);
}

bool Settings::forgetWifi(const String &ssid) {
  WifiNetwork old[MAX_WIFI_NETWORKS];
  size_t oldCount = readSaved(old, MAX_WIFI_NETWORKS);

  WifiNetwork list[MAX_WIFI_NETWORKS];
  size_t count = 0;
  for (size_t i = 0; i < oldCount; i++) {
    if (old[i].ssid != ssid) list[count++] = old[i];
  }
  if (count == oldCount) return false;
  writeSaved(list, count);
  return true;
}
