#include "MqttLink.h"
#include <NetworkClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "Battery.h"
#include "Camera.h"
#include "CameraStream.h"
#include "Capabilities.h"
#include "Demand.h"
#include "Device.h"
#include "MediaGate.h"
#include "Mic.h"
#include "Net.h"
#include "Sampler.h"
#include "Settings.h"
#include "Uploader.h"
#include "secrets.h"

namespace {
const uint32_t RECONNECT_INTERVAL_MS = 5000;
const uint32_t STATUS_INTERVAL_MS = 60000;
const uint16_t MQTT_BUFFER_SIZE = 3072;
const uint32_t DEFAULT_TTL_SEC = 30;
const uint16_t DEFAULT_IMU_RATE = 50;
const uint8_t DEFAULT_CAMERA_FPS = 2;
const uint8_t DEFAULT_AMBIENT_PERIOD = 1;
const uint16_t DEFAULT_MEDIA_MINUTES = 10;
const size_t FRAME_CHUNK_BYTES = 1024;
const size_t MAX_SCAN_RESULTS = 15;  // keeps the reply inside the MQTT buffer

NetworkClientSecure tls;
PubSubClient mqtt(tls);

char base[40];         // "alex/v1/<device id>"
char topicStatus[64];
char topicImu[64];
char topicCamera[64];
char topicAmbient[64];
char topicReply[64];
char topicDemandSub[64];
char topicCommand[64];

uint32_t lastAttemptMs = 0;
uint32_t lastStatusMs = 0;
bool restartRequested = false;
bool statusDue = false;  // publish a fresh status on the next loop

// A snapshot takes seconds (capture + upload), so the command handler only
// records it and the main loop does the work outside the MQTT callback.
struct PendingSnapshot {
  bool active = false;
  String commandId;
  String size;
};
PendingSnapshot pendingSnapshot;

// A WiFi scan also takes seconds and is run from the main loop.
struct PendingScan {
  bool active = false;
  String commandId;
};
PendingScan pendingScan;

void publishReply(JsonDocument &reply) {
  String out;
  serializeJson(reply, out);
  mqtt.publish(topicReply, out.c_str());
}

void runPendingSnapshot() {
  if (!pendingSnapshot.active) return;
  pendingSnapshot.active = false;

  JsonDocument reply;
  reply["id"] = pendingSnapshot.commandId;

  CameraFrame frame;
  String mediaId, error;
  uint32_t t0 = millis();
  if (!Camera::capture(pendingSnapshot.size.c_str(), frame)) {
    error = "capture failed";
  } else {
    if (Uploader::uploadJpeg(frame, mediaId, error)) {
      JsonObject result = reply["result"].to<JsonObject>();
      result["mediaId"] = mediaId;
      result["width"] = frame.width;
      result["height"] = frame.height;
      result["bytes"] = frame.length;
      result["ms"] = millis() - t0;
    }
    Camera::release(frame);
  }

  reply["ok"] = error.length() == 0;
  if (error.length()) reply["error"] = error;
  Serial.printf("[camera] snapshot command %s in %lu ms%s%s\n", error.length() ? "failed" : "uploaded",
                (unsigned long)(millis() - t0), error.length() ? ": " : "", error.c_str());
  publishReply(reply);
}

void runPendingScan() {
  if (!pendingScan.active) return;
  pendingScan.active = false;

  JsonDocument found;
  bool ok = Net::scan(found.to<JsonArray>());
  JsonDocument reply;
  reply["id"] = pendingScan.commandId;
  reply["ok"] = ok;
  if (ok) {
    JsonArray networks = reply["result"]["networks"].to<JsonArray>();
    for (JsonObject item : found.as<JsonArray>()) {
      if (networks.size() >= MAX_SCAN_RESULTS) break;  // strongest first
      networks.add(item);
    }
  } else {
    reply["error"] = "scan failed";
  }
  publishReply(reply);
}

void handleDemand(const char *project, JsonDocument &doc) {
  Need need;
  JsonVariant imu = doc["need"]["imu"];
  if (imu.is<JsonObject>()) {
    need.imu = true;
    need.imuRate = imu["rate"] | DEFAULT_IMU_RATE;
  } else if (imu.is<bool>() && imu.as<bool>()) {
    need.imu = true;
    need.imuRate = DEFAULT_IMU_RATE;
  }
  JsonVariant camera = doc["need"]["camera"];
  if (camera.is<JsonObject>()) {
    need.camera = true;
    need.cameraFps = camera["fps"] | DEFAULT_CAMERA_FPS;
    strlcpy(need.cameraSize, camera["size"] | "QVGA", sizeof(need.cameraSize));
  } else if (camera.is<bool>() && camera.as<bool>()) {
    need.camera = true;
    need.cameraFps = DEFAULT_CAMERA_FPS;
    strlcpy(need.cameraSize, "QVGA", sizeof(need.cameraSize));
  }
  JsonVariant ambient = doc["need"]["ambient"];
  if (ambient.is<JsonObject>()) {
    need.ambient = true;
    need.ambientPeriod = ambient["period"] | DEFAULT_AMBIENT_PERIOD;
  } else if (ambient.is<bool>() && ambient.as<bool>()) {
    need.ambient = true;
    need.ambientPeriod = DEFAULT_AMBIENT_PERIOD;
  }
  uint32_t ttl = doc["ttl"] | DEFAULT_TTL_SEC;
  Demand::set(project, need, ttl);
}

void handleCommand(JsonDocument &doc) {
  // Copy what we need before publishing: publish reuses the receive buffer.
  String id = doc["id"] | "";
  String name = doc["name"] | "";

  JsonDocument reply;
  reply["id"] = id;
  if (name == "ping") {
    reply["ok"] = true;
    reply["result"]["uptime"] = millis() / 1000;
  } else if (name == "restart") {
    reply["ok"] = true;
    restartRequested = true;
  } else if (name == "media") {
    // {"enable": true, "minutes": 10} switches raw pictures and sound on for
    // a limited time; {"enable": false} switches them off again.
    if (doc["args"]["enable"] | false) {
      uint16_t minutes = doc["args"]["minutes"] | DEFAULT_MEDIA_MINUTES;
      if (MediaGate::enable(minutes, true)) {
        reply["ok"] = true;
      } else {
        reply["ok"] = false;
        reply["error"] = "remote enabling is turned off on the device";
      }
    } else {
      MediaGate::disable();
      reply["ok"] = true;
    }
    statusDue = true;
  } else if (name == "battery_full") {
    Battery::markFull();
    reply["ok"] = true;
    statusDue = true;
  } else if (name == "wifi_scan") {
    if (pendingScan.active) {
      reply["ok"] = false;
      reply["error"] = "busy with another scan";
    } else {
      pendingScan.active = true;
      pendingScan.commandId = id;
      return;  // the reply is sent once the scan finishes
    }
  } else if (name == "wifi_save") {
    // Remembers a network without leaving the current one: the board moves
    // to it when the connection drops or after a restart.
    String ssid = doc["args"]["ssid"] | "";
    String pass = doc["args"]["pass"] | "";
    if (ssid.length() == 0 || ssid.length() > 32) {
      reply["ok"] = false;
      reply["error"] = "ssid must be 1-32 characters";
    } else if (pass.length() > 63) {
      reply["ok"] = false;
      reply["error"] = "password too long";
    } else {
      Settings::saveWifi(ssid, pass);
      reply["ok"] = true;
      statusDue = true;
    }
  } else if (name == "wifi_forget") {
    String ssid = doc["args"]["ssid"] | "";
    if (Settings::forgetWifi(ssid)) {
      reply["ok"] = true;
      statusDue = true;
    } else {
      reply["ok"] = false;
      reply["error"] = "not a saved network";
    }
  } else if (name == "snapshot") {
    String size = doc["args"]["size"] | "VGA";
    const char *problem = nullptr;
    if (!MediaGate::enabled()) problem = "media features are switched off";
    else if (!Camera::present()) problem = "camera not available";
    else if (!Camera::isValidSize(size.c_str())) problem = "size must be QVGA, VGA or SVGA";
    else if (!Uploader::configured()) problem = "gateway not configured";
    else if (pendingSnapshot.active) problem = "busy with another snapshot";

    if (!problem) {
      pendingSnapshot.active = true;
      pendingSnapshot.commandId = id;
      pendingSnapshot.size = size;
      return;  // the reply is sent once the upload finishes
    }
    reply["ok"] = false;
    reply["error"] = problem;
  } else {
    reply["ok"] = false;
    reply["error"] = "unknown command";
  }
  publishReply(reply);
}

void onMessage(char *topic, byte *payload, unsigned int length) {
  size_t baseLen = strlen(base);
  if (strncmp(topic, base, baseLen) != 0 || topic[baseLen] != '/') return;

  char suffix[64];
  strlcpy(suffix, topic + baseLen + 1, sizeof(suffix));

  // const input makes ArduinoJson copy strings out of the shared MQTT buffer
  JsonDocument doc;
  if (deserializeJson(doc, (const char *)payload, length)) return;

  if (strncmp(suffix, "demand/", 7) == 0 && suffix[7] != '\0') {
    handleDemand(suffix + 7, doc);
  } else if (strcmp(suffix, "command") == 0) {
    handleCommand(doc);
  }
}

bool connect() {
  // Last will: the broker publishes this if we vanish without saying goodbye
  if (!mqtt.connect(Device::id(), MQTT_USER, MQTT_PASS, topicStatus, 1, true, "{\"online\":false}")) {
    Serial.printf("[mqtt] connect failed, state %d\n", mqtt.state());
    return false;
  }
  Serial.println("[mqtt] connected");
  mqtt.subscribe(topicDemandSub);
  mqtt.subscribe(topicCommand);
  MqttLink::publishStatus();
  return true;
}
}

void MqttLink::begin() {
  snprintf(base, sizeof(base), "alex/v1/%s", Device::id());
  snprintf(topicStatus, sizeof(topicStatus), "%s/status", base);
  snprintf(topicImu, sizeof(topicImu), "%s/telemetry/imu", base);
  snprintf(topicCamera, sizeof(topicCamera), "%s/telemetry/camera", base);
  snprintf(topicAmbient, sizeof(topicAmbient), "%s/telemetry/ambient", base);
  snprintf(topicReply, sizeof(topicReply), "%s/command/reply", base);
  snprintf(topicDemandSub, sizeof(topicDemandSub), "%s/demand/+", base);
  snprintf(topicCommand, sizeof(topicCommand), "%s/command", base);

  tls.useBuiltinCACertBundle();  // verify the broker against public root CAs
  tls.setHandshakeTimeout(8);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setBufferSize(MQTT_BUFFER_SIZE);
  mqtt.setKeepAlive(30);
  mqtt.setCallback(onMessage);
}

void MqttLink::loop() {
  if (!Net::online()) return;

  if (!mqtt.connected()) {
    if (lastAttemptMs != 0 && millis() - lastAttemptMs < RECONNECT_INTERVAL_MS) return;
    lastAttemptMs = millis();
    if (!connect()) return;
  }
  mqtt.loop();
  runPendingSnapshot();
  runPendingScan();

  if (statusDue || millis() - lastStatusMs > STATUS_INTERVAL_MS) {
    statusDue = false;
    publishStatus();
  }

  if (restartRequested) {
    mqtt.publish(topicStatus, "{\"online\":false}", true);
    mqtt.disconnect();
    delay(200);
    ESP.restart();
  }
}

bool MqttLink::connected() {
  return mqtt.connected();
}

const char *MqttLink::host() {
  return MQTT_HOST;
}

void MqttLink::publishStatus() {
  if (!mqtt.connected()) return;
  lastStatusMs = millis();

  JsonDocument doc;
  doc["online"] = true;
  doc["id"] = Device::id();
  doc["fw"] = LAROSE_FW_VERSION;
  Battery::describe(doc["battery"].to<JsonObject>());
  doc["rssi"] = Net::rssi();
  doc["ip"] = Net::ip();
  // Network names only: passwords never leave the board
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["ssid"] = Net::ssid();
  JsonArray saved = wifi["saved"].to<JsonArray>();
  WifiNetwork known[Settings::MAX_WIFI_NETWORKS + 1];
  size_t knownCount = Settings::wifiNetworks(known, Settings::MAX_WIFI_NETWORKS + 1);
  for (size_t i = 0; i < knownCount; i++) {
    JsonObject item = saved.add<JsonObject>();
    item["ssid"] = known[i].ssid;
    item["builtin"] = known[i].builtin;
  }
  doc["uptime"] = millis() / 1000;

  Capabilities::describe(doc["capabilities"].to<JsonObject>());

  JsonObject active = doc["active"].to<JsonObject>();
  Need need = Demand::effective();
  if (need.imu && Imu::present()) {
    active["imu"]["rate"] = need.imuRate;
    active["imu"]["measured"] = Sampler::measuredHz();
  }
  if (need.camera && Camera::present() && MediaGate::enabled()) {
    active["camera"]["fps"] = need.cameraFps;
    active["camera"]["size"] = need.cameraSize;
    active["camera"]["measured"] = CameraStream::measuredFps();
  }
  if (need.ambient) active["ambient"]["period"] = need.ambientPeriod;

  MediaGate::describe(doc["media"].to<JsonObject>());
  doc["manual"] = Demand::manualModeName();
  Demand::describe(doc["demands"].to<JsonArray>());

  String out;
  serializeJson(doc, out);
  if (!mqtt.publish(topicStatus, out.c_str(), true)) {
    Serial.printf("[mqtt] status not sent (%u bytes)\n", (unsigned)out.length());
  }
}

bool MqttLink::publishImuBatch(uint32_t t0, uint16_t dtMs, const ImuSample *samples, size_t count) {
  if (!mqtt.connected() || count == 0) return false;

  // Hand-built JSON: cheaper than a document for a fixed numeric layout
  static char buf[MQTT_BUFFER_SIZE - 128];
  int n = snprintf(buf, sizeof(buf), "{\"t0\":%lu,\"dt\":%u,\"samples\":[", (unsigned long)t0, dtMs);
  for (size_t i = 0; i < count; i++) {
    const ImuSample &s = samples[i];
    int w = snprintf(buf + n, sizeof(buf) - n, "%s[%.3f,%.3f,%.3f,%.2f,%.2f,%.2f]",
                     i ? "," : "", s.ax, s.ay, s.az, s.gx, s.gy, s.gz);
    if (w < 0 || (size_t)(n + w) >= sizeof(buf) - 3) return false;  // would truncate
    n += w;
  }
  snprintf(buf + n, sizeof(buf) - n, "]}");
  return mqtt.publish(topicImu, buf);
}

bool MqttLink::publishCameraFrame(const CameraFrame &frame) {
  if (!mqtt.connected() || frame.length == 0) return false;

  // Streamed in chunks so a frame never has to fit the MQTT buffer
  if (!mqtt.beginPublish(topicCamera, frame.length, false)) return false;
  size_t sent = 0;
  while (sent < frame.length) {
    size_t n = min(FRAME_CHUNK_BYTES, frame.length - sent);
    if (mqtt.write(frame.data + sent, n) != n) break;
    sent += n;
  }
  bool ok = mqtt.endPublish() && sent == frame.length;
  // A half-written packet corrupts the stream; reconnect rather than limp on
  if (!ok) mqtt.disconnect();
  return ok;
}

bool MqttLink::publishAmbient(const char *json) {
  return mqtt.connected() && mqtt.publish(topicAmbient, json);
}

void MqttLink::requestStatus() {
  statusDue = true;
}
