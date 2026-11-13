// MQTT transport: status, telemetry, demands and commands (protocol v1).
#pragma once
#include <Arduino.h>
#include "Imu.h"

namespace MqttLink {
void begin();
void loop();
bool connected();
const char *host();

// Publishes the retained status message (no-op while disconnected).
void publishStatus();

// Publishes one batch of IMU samples taken `dtMs` apart, starting at `t0`.
bool publishImuBatch(uint32_t t0, uint16_t dtMs, const ImuSample *samples, size_t count);
}
