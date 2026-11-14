// Samples the IMU at the active rate and publishes batches over MQTT.
#pragma once
#include <Arduino.h>

namespace Sampler {
void loop();
// Samples actually taken during the last full second (0 while idle).
uint16_t measuredHz();
}
