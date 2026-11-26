#include "AdminHttp.h"
#include <WebServer.h>
#include <ArduinoJson.h>
#include "AdminPage.h"
#include "Ambient.h"
#include "Battery.h"
#include "Camera.h"
#include "CameraStream.h"
#include "Capabilities.h"
#include "Demand.h"
#include "Device.h"
#include "Imu.h"
#include "MediaGate.h"
#include "MqttLink.h"
#include "Net.h"
#include "Sampler.h"
#include "Settings.h"
#include "secrets.h"

namespace {
WebServer server(80);
uint32_t restartAtMs = 0;

bool authorized() {
  if (server.authenticate("admin", ADMIN_PASS)) return true;
  server.requestAuthentication();
  return false;
}

void sendJson(int code, JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  server.send(code, "application/json", out);
}

void sendError(int code, const char *message) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = message;
  sendJson(code, doc);
}

void handleInfo() {
  if (!authorized()) return;
  JsonDocument doc;
  doc["id"] = Device::id();
  doc["fw"] = LAROSE_FW_VERSION;
  doc["uptime"] = millis() / 1000;
  doc["heap"] = ESP.getFreeHeap();
  Battery::describe(doc["battery"].to<JsonObject>());

  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["mode"] = Net::apMode() ? "ap" : "sta";
  wifi["ssid"] = Net::ssid();
  wifi["ip"] = Net::ip();
  wifi["rssi"] = Net::rssi();
  wifi["wanted"] = Net::wantedSsid();
  wifi["joinError"] = Net::joinError();
  // Names only: passwords never leave the board
  JsonArray saved = wifi["saved"].to<JsonArray>();
  WifiNetwork known[Settings::MAX_WIFI_NETWORKS + 1];
  size_t knownCount = Settings::wifiNetworks(known, Settings::MAX_WIFI_NETWORKS + 1);
  for (size_t i = 0; i < knownCount; i++) {
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = known[i].ssid;
    item["builtin"] = known[i].builtin;
  }

  JsonObject mqtt = doc["mqtt"].to<JsonObject>();
  mqtt["host"] = MqttLink::host();
  mqtt["connected"] = MqttLink::connected();

  JsonObject imu = doc["imu"].to<JsonObject>();
  imu["present"] = Imu::present();
  imu["address"] = Imu::address();
  imu["whoAmI"] = Imu::whoAmI();
  imu["resets"] = Imu::resetCount();

  JsonObject camera = doc["camera"].to<JsonObject>();
  camera["present"] = Camera::present();
  camera["sensor"] = Camera::sensorName();

  MediaGate::describe(doc["media"].to<JsonObject>());
  Capabilities::describe(doc["capabilities"].to<JsonObject>());
  sendJson(200, doc);
}

void handleGetConfig() {
  if (!authorized()) return;
  JsonDocument doc;
  JsonObject active = doc["active"].to<JsonObject>();
  Need need = Demand::effective();
  if (need.imu && Imu::present()) {
    active["imu"]["rate"] = need.imuRate;
    active["imu"]["measured"] = Sampler::measuredHz();
  }
  if (need.ambient) active["ambient"]["period"] = need.ambientPeriod;
  if (need.camera && Camera::present() && MediaGate::enabled()) {
    active["camera"]["fps"] = need.cameraFps;
    active["camera"]["size"] = need.cameraSize;
    active["camera"]["measured"] = CameraStream::measuredFps();
  }

  doc["manual"]["imu"]["mode"] = Demand::manualModeName();
  doc["manual"]["imu"]["rate"] = Demand::manualRate();
  Demand::describe(doc["demands"].to<JsonArray>());
  sendJson(200, doc);
}

void handlePutConfig() {
  if (!authorized()) return;
  JsonDocument body;
  if (deserializeJson(body, server.arg("plain"))) return sendError(400, "invalid JSON");

  String mode = body["imu"]["mode"] | "";
  ManualMode manual;
  if (mode == "auto") manual = ManualMode::Auto;
  else if (mode == "on") manual = ManualMode::On;
  else if (mode == "off") manual = ManualMode::Off;
  else return sendError(400, "imu.mode must be auto, on or off");

  uint16_t rate = body["imu"]["rate"] | Demand::manualRate();
  Demand::setManual(manual, rate);

  JsonDocument doc;
  doc["ok"] = true;
  sendJson(200, doc);
}

void handleImu() {
  if (!authorized()) return;
  JsonDocument doc;
  ImuSample s;
  bool ok = Imu::read(s);
  doc["ok"] = ok;
  if (ok) {
    doc["ax"] = s.ax;
    doc["ay"] = s.ay;
    doc["az"] = s.az;
    doc["gx"] = s.gx;
    doc["gy"] = s.gy;
    doc["gz"] = s.gz;
  }
  sendJson(200, doc);
}

// GET /api/ambient -> one light and sound reading, computed on the board
void handleAmbient() {
  if (!authorized()) return;
  JsonDocument doc;
  Ambient::measure(doc.to<JsonObject>());
  sendJson(200, doc);
}

// POST /api/media  {"enabled": true, "minutes": 10} and/or {"allowRemote": false}
void handleMedia() {
  if (!authorized()) return;
  JsonDocument body;
  if (deserializeJson(body, server.arg("plain"))) return sendError(400, "invalid JSON");

  if (body["allowRemote"].is<bool>()) MediaGate::setRemoteAllowed(body["allowRemote"].as<bool>());
  if (body["enabled"].is<bool>()) {
    // A request made here is local: it works even when remote enabling is off
    if (body["enabled"].as<bool>()) MediaGate::enable(body["minutes"] | 10, false);
    else MediaGate::disable();
  }

  JsonDocument doc;
  doc["ok"] = true;
  MediaGate::describe(doc["media"].to<JsonObject>());
  sendJson(200, doc);
  MqttLink::publishStatus();
}

// POST /api/battery  {"action":"full"} or {"capacityMah": 1000}
void handleBattery() {
  if (!authorized()) return;
  JsonDocument body;
  if (deserializeJson(body, server.arg("plain"))) return sendError(400, "invalid JSON");

  if (body["capacityMah"].is<uint32_t>()) {
    if (!Battery::setCapacity(body["capacityMah"].as<uint32_t>())) return sendError(400, "capacityMah must be 50-20000");
  }
  if (String(body["action"] | "") == "full") Battery::markFull();

  JsonDocument doc;
  doc["ok"] = true;
  Battery::describe(doc["battery"].to<JsonObject>());
  sendJson(200, doc);
  MqttLink::publishStatus();
}

// GET /api/wifi/scan -> nearby networks, strongest first (takes a few seconds)
void handleWifiScan() {
  if (!authorized()) return;
  JsonDocument doc;
  bool ok = Net::scan(doc["networks"].to<JsonArray>());
  doc["ok"] = ok;
  if (!ok) doc["error"] = "scan failed";
  sendJson(ok ? 200 : 500, doc);
}

// GET /snapshot?size=VGA -> one JPEG frame
void handleSnapshot() {
  if (!authorized()) return;
  if (!Camera::present()) return sendError(503, "camera not available");

  String size = server.hasArg("size") ? server.arg("size") : String("VGA");
  if (!Camera::isValidSize(size.c_str())) return sendError(400, "size must be QVGA, VGA or SVGA");

  CameraFrame frame;
  if (!Camera::capture(size.c_str(), frame)) {
    Serial.println("[camera] snapshot request failed to capture");
    return sendError(500, "capture failed");
  }
  Serial.printf("[camera] snapshot %ux%u, %u bytes\n", frame.width, frame.height, (unsigned)frame.length);
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "image/jpeg", (const char *)frame.data, frame.length);
  Camera::release(frame);
}

// POST /api/wifi/forget {"ssid": "..."} -> removes one saved network
void handleWifiForget() {
  if (!authorized()) return;
  JsonDocument body;
  if (deserializeJson(body, server.arg("plain"))) return sendError(400, "invalid JSON");
  String ssid = body["ssid"] | "";
  if (!Settings::forgetWifi(ssid)) return sendError(404, "not a saved network");
  JsonDocument doc;
  doc["ok"] = true;
  sendJson(200, doc);
}

// POST /api/wifi {"ssid": "...", "pass": "..."} -> saves the network as the
// preferred one and restarts; the other saved networks are kept.
void handleWifi() {
  if (!authorized()) return;
  JsonDocument body;
  if (deserializeJson(body, server.arg("plain"))) return sendError(400, "invalid JSON");

  String ssid = body["ssid"] | "";
  String pass = body["pass"] | "";
  if (ssid.length() == 0 || ssid.length() > 32) return sendError(400, "ssid must be 1-32 characters");
  if (pass.length() > 63) return sendError(400, "password too long");

  Settings::saveWifi(ssid, pass);
  JsonDocument doc;
  doc["ok"] = true;
  sendJson(200, doc);
  restartAtMs = millis() + 1000;  // let the response reach the browser first
}
}

void AdminHttp::begin() {
  server.on("/", HTTP_GET, []() {
    if (!authorized()) return;
    server.send_P(200, "text/html; charset=utf-8", ADMIN_PAGE);
  });
  server.on("/api/info", HTTP_GET, handleInfo);
  server.on("/api/config", HTTP_GET, handleGetConfig);
  server.on("/api/config", HTTP_PUT, handlePutConfig);
  server.on("/api/imu", HTTP_GET, handleImu);
  server.on("/snapshot", HTTP_GET, handleSnapshot);
  server.on("/api/ambient", HTTP_GET, handleAmbient);
  server.on("/api/media", HTTP_POST, handleMedia);
  server.on("/api/battery", HTTP_POST, handleBattery);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.on("/api/wifi/forget", HTTP_POST, handleWifiForget);
  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.onNotFound([]() {
    sendError(404, "not found");
  });
  server.begin();
}

void AdminHttp::loop() {
  server.handleClient();
  if (restartAtMs != 0 && (int32_t)(millis() - restartAtMs) >= 0) ESP.restart();
}
