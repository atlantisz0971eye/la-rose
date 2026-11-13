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

void startSetupAp() {
  apName = String("LaRose-") + (Device::id() + 5);  // "LaRose-a1b2c3"
  WiFi.mode(WIFI_AP);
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

  String ssid = Settings::wifiSsid();
  if (ssid.length() > 0) {
    Serial.printf("[net] joining \"%s\"...\n", ssid.c_str());
    WiFi.begin(ssid.c_str(), Settings::wifiPass().c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < JOIN_TIMEOUT_MS) delay(100);
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[net] could not join the saved network");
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
