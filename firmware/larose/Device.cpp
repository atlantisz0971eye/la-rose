#include "Device.h"

namespace {
char deviceId[16] = "xiao-000000";
}

void Device::begin() {
  // The eFuse MAC is stored little-endian: bytes 3..5 are the unique tail.
  uint64_t mac = ESP.getEfuseMac();
  uint8_t b[8];
  memcpy(b, &mac, sizeof(b));
  snprintf(deviceId, sizeof(deviceId), "xiao-%02x%02x%02x", b[3], b[4], b[5]);
}

const char *Device::id() {
  return deviceId;
}
