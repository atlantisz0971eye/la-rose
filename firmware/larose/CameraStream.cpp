#include "CameraStream.h"
#include "Camera.h"
#include "Demand.h"
#include "MediaGate.h"
#include "MqttLink.h"

namespace {
uint32_t nextFrameMs = 0;

uint32_t windowStartMs = 0;
uint8_t windowCount = 0;
uint8_t lastSecondFps = 0;

void tickRateWindow(uint32_t now) {
  if (now - windowStartMs < 1000) return;
  lastSecondFps = (now - windowStartMs < 2000) ? windowCount : 0;
  windowStartMs = now;
  windowCount = 0;
}
}

uint8_t CameraStream::measuredFps() {
  return lastSecondFps;
}

void CameraStream::loop() {
  uint32_t now = millis();
  tickRateWindow(now);

  Need need = Demand::effective();
  if (!need.camera || !MediaGate::enabled() || !Camera::present() || !MqttLink::connected()) return;

  if ((int32_t)(now - nextFrameMs) < 0) return;
  // Never queue up missed frames: a slow link just lowers the frame rate
  nextFrameMs = now + 1000 / need.cameraFps;

  CameraFrame frame;
  if (!Camera::capture(need.cameraSize, frame)) return;
  if (MqttLink::publishCameraFrame(frame)) windowCount++;
  Camera::release(frame);
}
