// La Rose firmware v0.1 for Seeed XIAO ESP32S3
//
// - joins WiFi (or opens a setup hotspot when it cannot)
// - serves a local admin page and JSON API, including camera snapshots
// - connects to the MQTT broker: status, IMU telemetry, demands, commands
//
// Before building: copy secrets.example.h to secrets.h and fill it in.
// Protocol and module overview: see ARCHITECTURE.md at the repo root.

#include "AdminHttp.h"
#include "Camera.h"
#include "Demand.h"
#include "Device.h"
#include "Imu.h"
#include "MqttLink.h"
#include "Net.h"

namespace {
const size_t MAX_BATCH = 20;
const uint16_t BATCHES_PER_SECOND = 5;

ImuSample batch[MAX_BATCH];
size_t batchCount = 0;
uint32_t batchT0 = 0;
uint32_t nextSampleMs = 0;

// Samples the IMU at the active rate and publishes in batches.
void sampleLoop() {
  Need need = Demand::effective();
  if (!need.imu || !Imu::present() || !MqttLink::connected()) {
    batchCount = 0;
    return;
  }

  uint16_t dtMs = 1000 / need.imuRate;
  uint32_t now = millis();
  if ((int32_t)(now - nextSampleMs) < 0) return;
  // After a stall (TLS handshake, HTTP request) resync instead of bursting
  if (now - nextSampleMs > 500) nextSampleMs = now;
  nextSampleMs += dtMs;

  ImuSample sample;
  if (!Imu::read(sample)) return;
  if (batchCount == 0) batchT0 = now;
  batch[batchCount++] = sample;

  size_t target = max<size_t>(1, need.imuRate / BATCHES_PER_SECOND);
  if (batchCount >= min(target, MAX_BATCH)) {
    MqttLink::publishImuBatch(batchT0, dtMs, batch, batchCount);
    batchCount = 0;
  }
}
}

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
    Serial.println();
    MqttLink::publishStatus();
  }
  sampleLoop();

#ifdef LAROSE_IMU_DEBUG
  static uint32_t lastDumpMs = 0;
  if (millis() - lastDumpMs > 2000) {
    lastDumpMs = millis();
    Imu::debugDump();
  }
#endif
}
