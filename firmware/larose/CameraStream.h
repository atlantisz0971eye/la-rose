// Live camera stream: while some project demands it, captures frames at the
// requested rate and pushes each JPEG over MQTT. Frames are not stored.
#pragma once
#include <Arduino.h>

namespace CameraStream {
void loop();
// Frames actually published during the last full second (0 while idle).
uint8_t measuredFps();
}
