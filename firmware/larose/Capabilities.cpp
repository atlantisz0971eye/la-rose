#include "Capabilities.h"
#include "Camera.h"
#include "Imu.h"
#include "Mic.h"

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
  // Ambient sensing: numbers only, never gated by the media switch
  if (Camera::present() || Mic::present()) {
    JsonObject ambient = out["ambient"].to<JsonObject>();
    ambient["light"] = Camera::present();
    ambient["sound"] = Mic::present();
    JsonArray periods = ambient["periods"].to<JsonArray>();
    periods.add(1);
    periods.add(2);
    periods.add(5);
    periods.add(10);
  }
}
