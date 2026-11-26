#include "Net.h"
#include <WiFi.h>
#include <ESPmDNS.h>
#include "Device.h"
#include "Settings.h"
#include "secrets.h"

// WPA2 requires at least 8 characters for the setup hotspot password.
static_assert(sizeof(ADMIN_PASS) > 8, "ADMIN_PASS must be at least 8 characters");

namespace {
const uint32_t JOIN_TIMEOUT_MS = 15000;
// After the connection drops, the WiFi stack first retries the same network
// by itself. Past this delay the board looks for any saved network instead.
const uint32_t OFFLINE_BEFORE_SEARCH_MS = 20000;
const uint32_t SEARCH_INTERVAL_MS = 30000;
// Offline this long with no saved network in range: open the setup hotspot
// (the search keeps running while nobody is connected to it).
const uint32_t OFFLINE_BEFORE_AP_MS = 180000;
const size_t MAX_KNOWN = Settings::MAX_WIFI_NETWORKS + 1;

bool setupAp = false;
String apName;
String wanted;
const char *joinFailure = "";
volatile uint8_t lastDisconnectReason = 0;
uint32_t offlineSinceMs = 0;  // 0 while connected
uint32_t nextSearchMs = 0;

const char *describeFailure(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
      return "not_found";
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
      return "wrong_password";
    default:
      return "failed";
  }
}

bool tryJoin(const WifiNetwork &network) {
  wanted = network.ssid;
  lastDisconnectReason = 0;
  Serial.printf("[net] joining \"%s\"...\n", network.ssid.c_str());
  WiFi.begin(network.ssid.c_str(), network.pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < JOIN_TIMEOUT_MS) delay(100);
  if (WiFi.status() == WL_CONNECTED) {
    joinFailure = "";
    return true;
  }
  joinFailure = describeFailure(lastDisconnectReason);
  Serial.printf("[net] could not join \"%s\" (%s, reason %u)\n", network.ssid.c_str(),
                joinFailure, lastDisconnectReason);
  WiFi.disconnect();
  return false;
}

// Scans, then joins the first saved network that is in range (saved order:
// most recently saved first). With `tryFirstBlind`, the newest network is
// tried even when the scan did not show it, which covers hidden networks.
// Blocks for the scan plus up to JOIN_TIMEOUT_MS per network tried.
bool joinKnown(bool tryFirstBlind) {
  WifiNetwork known[MAX_KNOWN];
  size_t count = Settings::wifiNetworks(known, MAX_KNOWN);
  if (count == 0) {
    wanted = "";
    return false;
  }

  // The scan fails while the station is busy reconnecting on its own
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  bool inRange[MAX_KNOWN] = {};
  int found = WiFi.scanNetworks();
  for (int i = 0; i < found; i++) {
    String name = WiFi.SSID(i);
    for (size_t k = 0; k < count; k++) {
      if (name == known[k].ssid) inRange[k] = true;
    }
  }
  WiFi.scanDelete();

  bool tried = false;
  bool joined = false;
  for (size_t k = 0; k < count && !joined; k++) {
    if (!inRange[k]) continue;
    tried = true;
    joined = tryJoin(known[k]);
  }
  if (!tried) {
    if (tryFirstBlind) {
      joined = tryJoin(known[0]);
    } else {
      wanted = known[0].ssid;
      joinFailure = "not_found";
    }
  }
  if (!joined) return false;

  WiFi.setAutoReconnect(true);
  offlineSinceMs = 0;
  Serial.printf("[net] online on \"%s\", http://%s or http://%s.local\n", WiFi.SSID().c_str(),
                WiFi.localIP().toString().c_str(), Device::id());
  MDNS.end();
  if (MDNS.begin(Device::id())) MDNS.addService("http", "tcp", 80);
  return true;
}

void startSetupAp() {
  apName = String("LaRose-") + (Device::id() + 5);  // "LaRose-a1b2c3"
  // Stop retrying the saved network: a station that keeps hunting across
  // channels makes the hotspot drop its clients. The station interface stays
  // enabled so the admin page can still scan for networks.
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(apName.c_str(), ADMIN_PASS);
  setupAp = true;
  nextSearchMs = millis() + SEARCH_INTERVAL_MS;
  Serial.printf("[net] setup hotspot \"%s\" at http://%s\n", apName.c_str(),
                WiFi.softAPIP().toString().c_str());
}

void stopSetupAp() {
  WiFi.softAPdisconnect(true);  // also switches the hotspot interface off
  setupAp = false;
  Serial.println("[net] setup hotspot closed");
}

bool due(uint32_t whenMs) {
  return (int32_t)(millis() - whenMs) >= 0;
}
}

void Net::begin() {
  WiFi.persistent(false);
  WiFi.setHostname(Device::id());
  WiFi.mode(WIFI_STA);
  WiFi.onEvent(
    [](arduino_event_id_t, arduino_event_info_t info) {
      lastDisconnectReason = info.wifi_sta_disconnected.reason;
    },
    ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  if (joinKnown(true)) return;
  if (wanted.length() == 0) Serial.println("[net] no network saved");
  startSetupAp();
}

void Net::loop() {
  if (setupAp) {
    // Somebody is using the hotspot to configure the board: scanning now
    // would drop them, so wait until they leave.
    if (WiFi.softAPgetStationNum() > 0) {
      nextSearchMs = millis() + SEARCH_INTERVAL_MS;
      return;
    }
    if (!due(nextSearchMs)) return;
    if (joinKnown(false)) stopSetupAp();
    nextSearchMs = millis() + SEARCH_INTERVAL_MS;
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    offlineSinceMs = 0;
    return;
  }
  if (offlineSinceMs == 0) {
    offlineSinceMs = millis() | 1;
    nextSearchMs = millis() + OFFLINE_BEFORE_SEARCH_MS;
    Serial.printf("[net] connection lost (reason %u)\n", lastDisconnectReason);
    return;
  }
  if (!due(nextSearchMs)) return;
  uint32_t lostAtMs = offlineSinceMs;
  if (joinKnown(false)) return;
  nextSearchMs = millis() + SEARCH_INTERVAL_MS;
  if (millis() - lostAtMs > OFFLINE_BEFORE_AP_MS) startSetupAp();
}

bool Net::online() {
  return !setupAp && WiFi.status() == WL_CONNECTED;
}

bool Net::apMode() {
  return setupAp;
}

String Net::ip() {
  return setupAp ? WiFi.softAPIP().toString() : WiFi.localIP().toString();
}

String Net::ssid() {
  return setupAp ? apName : WiFi.SSID();
}

int Net::rssi() {
  return online() ? WiFi.RSSI() : 0;
}

const char *Net::joinError() {
  return joinFailure;
}

String Net::wantedSsid() {
  return wanted;
}

bool Net::scan(JsonArray out) {
  int found = WiFi.scanNetworks();
  if (found < 0) return false;

  // scanNetworks() returns entries strongest first; keep the first of each name
  for (int i = 0; i < found; i++) {
    String name = WiFi.SSID(i);
    if (name.length() == 0) continue;  // hidden network
    bool seen = false;
    for (JsonObject existing : out) {
      if (name == (existing["ssid"] | "")) {
        seen = true;
        break;
      }
    }
    if (seen) continue;
    JsonObject item = out.add<JsonObject>();
    item["ssid"] = name;
    item["rssi"] = WiFi.RSSI(i);
    item["secure"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  // A scan in setup mode counts as activity: keep the hotspot steady for a while
  if (setupAp) nextSearchMs = millis() + SEARCH_INTERVAL_MS;
  return true;
}
