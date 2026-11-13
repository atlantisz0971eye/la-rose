#include "MqttLink.h"
#include <NetworkClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "Demand.h"
#include "Device.h"
#include "Net.h"
#include "secrets.h"

namespace {
const uint32_t RECONNECT_INTERVAL_MS = 5000;
const uint32_t STATUS_INTERVAL_MS = 60000;
const uint16_t MQTT_BUFFER_SIZE = 2048;
const uint32_t DEFAULT_TTL_SEC = 30;
const uint16_t DEFAULT_IMU_RATE = 50;

NetworkClientSecure tls;
PubSubClient mqtt(tls);

char base[40];         // "alex/v1/<device id>"
char topicStatus[64];
char topicImu[64];
char topicReply[64];
char topicDemandSub[64];
char topicCommand[64];

uint32_t lastAttemptMs = 0;
uint32_t lastStatusMs = 0;
bool restartRequested = false;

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
  } else {
    reply["ok"] = false;
    reply["error"] = "unknown command";
  }
  String out;
  serializeJson(reply, out);
  mqtt.publish(topicReply, out.c_str());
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

  if (millis() - lastStatusMs > STATUS_INTERVAL_MS) publishStatus();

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
  doc["battery"] = nullptr;  // no battery sensing hardware yet
  doc["rssi"] = Net::rssi();
  doc["ip"] = Net::ip();
  doc["uptime"] = millis() / 1000;

  JsonObject caps = doc["capabilities"].to<JsonObject>();
  if (Imu::present()) {
    JsonArray rates = caps["imu"]["rates"].to<JsonArray>();
    rates.add(10);
    rates.add(50);
    rates.add(100);
  }

  JsonObject active = doc["active"].to<JsonObject>();
  Need need = Demand::effective();
  if (need.imu && Imu::present()) active["imu"]["rate"] = need.imuRate;

  doc["manual"] = Demand::manualModeName();
  Demand::describe(doc["demands"].to<JsonArray>());

  String out;
  serializeJson(doc, out);
  mqtt.publish(topicStatus, out.c_str(), true);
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
