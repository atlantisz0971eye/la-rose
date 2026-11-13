#include "Uploader.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClient.h>
#include <NetworkClientSecure.h>
#include "Device.h"
#include "secrets.h"

// Both are optional: without them the snapshot command reports an error
// instead of uploading.
#ifndef GATEWAY_URL
#define GATEWAY_URL ""
#endif
#ifndef GATEWAY_DEVICE_TOKEN
#define GATEWAY_DEVICE_TOKEN ""
#endif

namespace {
const uint32_t UPLOAD_TIMEOUT_MS = 15000;
}

bool Uploader::configured() {
  return strlen(GATEWAY_URL) > 0 && strlen(GATEWAY_DEVICE_TOKEN) > 0;
}

bool Uploader::uploadJpeg(const CameraFrame &frame, String &mediaId, String &error) {
  if (!configured()) {
    error = "gateway not configured";
    return false;
  }

  String url = String(GATEWAY_URL) + "/api/media";
  bool secure = url.startsWith("https://");

  // Plain HTTP is only meant for a dev gateway on the local network.
  NetworkClientSecure tls;
  NetworkClient plain;
  if (secure) tls.useBuiltinCACertBundle();

  HTTPClient http;
  http.setTimeout(UPLOAD_TIMEOUT_MS);
  http.setConnectTimeout(UPLOAD_TIMEOUT_MS);
  bool begun = secure ? http.begin(tls, url) : http.begin(plain, url);
  if (!begun) {
    error = "bad gateway url";
    return false;
  }
  http.addHeader("Authorization", String("Bearer ") + GATEWAY_DEVICE_TOKEN);
  http.addHeader("Content-Type", "image/jpeg");
  http.addHeader("X-Device-Id", Device::id());

  int status = http.POST((uint8_t *)frame.data, frame.length);
  String body = status > 0 ? http.getString() : String();
  http.end();

  if (status <= 0) {
    error = String("upload failed: ") + HTTPClient::errorToString(status);
    return false;
  }
  JsonDocument doc;
  deserializeJson(doc, body);
  if (status != 201) {
    error = String("gateway replied ") + status;
    const char *reason = doc["error"] | "";
    if (reason[0]) error += String(": ") + reason;
    return false;
  }
  mediaId = doc["id"] | "";
  if (mediaId.length() == 0) {
    error = "gateway reply had no media id";
    return false;
  }
  return true;
}
