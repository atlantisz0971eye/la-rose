// Uploads captured media to the device gateway over HTTP(S).
#pragma once
#include <Arduino.h>
#include "Camera.h"

namespace Uploader {
bool configured();  // GATEWAY_URL and GATEWAY_DEVICE_TOKEN are set in secrets.h

// POSTs the JPEG to <gateway>/api/media. On success fills `mediaId`;
// on failure fills `error` with a short reason.
bool uploadJpeg(const CameraFrame &frame, String &mediaId, String &error);
}
