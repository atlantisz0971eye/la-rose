#include "Capabilities.h"
#include "Camera.h"
#include "Imu.h"

void Capabilities::describe(JsonObject out) {
  if (Imu::present()) {
    JsonArray rates = out["imu"]["rates"].to<JsonArray>();
    rates.add(10);
    rates.add(50);
    rates.add(100);
  }
  if (Camera::present()) {
    JsonObject camera = out["camera"].to<JsonObject>();
    camera["sensor"] = Camera::sensorName();
    JsonArray sizes = camera["sizes"].to<JsonArray>();
    for (const char *const *name = Camera::sizeNames(); *name; name++) sizes.add(*name);
  }
}
