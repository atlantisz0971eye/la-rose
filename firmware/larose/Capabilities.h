// Describes what this board can do, for status messages and the admin API.
#pragma once
#include <ArduinoJson.h>

namespace Capabilities {
// Adds one entry per working capability, e.g. {"imu":{"rates":[10,50,100]}}.
void describe(JsonObject out);
}
