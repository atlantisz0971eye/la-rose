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
// With nobody connected to the setup hotspot, reboot to try the saved
// network again (e.g. the phone hotspot was simply not switched on yet).
const uint32_t AP_RETRY_MS = 180000;

bool setupAp = false;
uint32_t apStartMs = 0;
String apName;
String wanted;
const char *joinFailure = "";
volatile uint8_t lastDisconnectReason = 0;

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
  apStartMs = millis();
  Serial.printf("[net] setup hotspot \"%s\" at http://%s\n", apName.c_str(),
                WiFi.softAPIP().toString().c_str());
}
}

void Net::begin() {
  WiFi.persistent(false);
  WiFi.setHostname(Device::id());
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent(
    [](arduino_event_id_t, arduino_event_info_t info) {
      lastDisconnectReason = info.wifi_sta_disconnected.reason;
    },
    ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  String ssid = Settings::wifiSsid();
  wanted = ssid;
  if (ssid.length() > 0) {
    Serial.printf("[net] joining \"%s\"...\n", ssid.c_str());
    WiFi.begin(ssid.c_str(), Settings::wifiPass().c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < JOIN_TIMEOUT_MS) delay(100);
  }

  if (WiFi.status() != WL_CONNECTED) {
    if (ssid.length() > 0) joinFailure = describeFailure(lastDisconnectReason);
    Serial.printf("[net] could not join the saved network (%s, reason %u)\n",
                  joinFailure[0] ? joinFailure : "none saved", lastDisconnectReason);
    startSetupAp();
    return;
  }

  Serial.printf("[net] online, http://%s or http://%s.local\n",
                WiFi.localIP().toString().c_str(), Device::id());
  if (MDNS.begin(Device::id())) MDNS.addService("http", "tcp", 80);
}

void Net::loop() {
  if (setupAp && WiFi.softAPgetStationNum() == 0 && millis() - apStartMs > AP_RETRY_MS) {
    Serial.println("[net] setup hotspot idle, rebooting to retry");
    delay(100);
    ESP.restart();
  }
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
  // A scan in setup mode counts as activity: do not reboot under the user
  if (setupAp) apStartMs = millis();
  return true;
}
