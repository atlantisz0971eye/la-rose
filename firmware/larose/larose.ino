// La Rose firmware for Seeed XIAO ESP32S3
//
// - joins WiFi (or opens a setup hotspot when it cannot)
// - serves a local admin page and JSON API, including camera snapshots
// - connects to the MQTT broker: status, IMU telemetry, live camera frames,
//   demands, commands
//
// Before building: copy secrets.example.h to secrets.h and fill it in.
// Protocol and module overview: see ARCHITECTURE.md at the repo root.

#include <ArduinoJson.h>
#include "AdminHttp.h"
#include "Ambient.h"
#include "Battery.h"
#include "Camera.h"
#include "CameraStream.h"
#include "Demand.h"
#include "Device.h"
#include "Imu.h"
#include "MediaGate.h"
#include "Mic.h"
#include "MqttLink.h"
#include "Net.h"
#include "Sampler.h"

void setup() {
  Serial.begin(115200);
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) delay(10);

  Device::begin();
  Serial.printf("\n=== La Rose %s, device %s ===\n", LAROSE_FW_VERSION, Device::id());

  if (Imu::begin()) {
    Serial.printf("[imu] found at 0x%02X, WHO_AM_I 0x%02X\n", Imu::address(), Imu::whoAmI());
  } else {
    Serial.println("[imu] not found, continuing without it");
  }

  if (Camera::begin()) {
    // One test frame proves the whole capture path, not just sensor detection
    CameraFrame frame;
    if (Camera::capture("VGA", frame)) {
      Serial.printf("[camera] %s ready, test frame %ux%u, %u bytes\n", Camera::sensorName(),
                    frame.width, frame.height, (unsigned)frame.length);
      Camera::release(frame);
    } else {
      Serial.printf("[camera] %s found but test capture failed\n", Camera::sensorName());
    }
  } else {
    Serial.println("[camera] not available, continuing without it");
  }

  if (Mic::begin()) {
    Serial.println("[mic] PDM microphone ready");
  } else {
    Serial.println("[mic] not available, continuing without it");
  }

  // One reading at boot shows in the log that the on-board analysis works
  {
    JsonDocument doc;
    Ambient::measure(doc.to<JsonObject>());
    String text;
    serializeJson(doc, text);
    Serial.printf("[ambient] %s\n", text.c_str());
  }

  MediaGate::begin();
  Battery::begin();
  Net::begin();
  AdminHttp::begin();
  MqttLink::begin();
}

void loop() {
  Net::loop();
  AdminHttp::loop();
  MqttLink::loop();

  if (Demand::pollChanged()) {
    Need need = Demand::effective();
    Serial.printf("[config] imu %s", need.imu ? "on" : "off");
    if (need.imu) Serial.printf(" at %u Hz", need.imuRate);
    Serial.printf(", camera stream %s", need.camera ? "on" : "off");
    if (need.camera) Serial.printf(" at %u fps %s", need.cameraFps, need.cameraSize);
    Serial.printf(", ambient %s", need.ambient ? "on" : "off");
    if (need.ambient) Serial.printf(" every %u s", need.ambientPeriod);
    Serial.println();
    MqttLink::publishStatus();
  }
  Sampler::loop();
  CameraStream::loop();
  Ambient::loop();
  if (MediaGate::pollExpired()) {
    Serial.println("[media] switched off automatically");
    MqttLink::requestStatus();
  }
  Battery::loop();

#ifdef LAROSE_IMU_DEBUG
  static uint32_t lastDumpMs = 0;
  if (millis() - lastDumpMs > 2000) {
    lastDumpMs = millis();
    Imu::debugDump();
  }
#endif
}
