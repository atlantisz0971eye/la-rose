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
    // Live stream options (demand "camera": {"fps": 2, "size": "QVGA"})
    JsonObject stream = camera["stream"].to<JsonObject>();
    JsonArray fps = stream["fps"].to<JsonArray>();
    fps.add(1);
    fps.add(2);
    fps.add(5);
    JsonArray streamSizes = stream["sizes"].to<JsonArray>();
    streamSizes.add("QVGA");
    streamSizes.add("VGA");
  }
}
