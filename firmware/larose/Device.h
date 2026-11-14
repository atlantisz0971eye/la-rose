// Device identity and firmware version.
#pragma once
#include <Arduino.h>

#define LAROSE_FW_VERSION "0.2.2"

namespace Device {
void begin();
const char *id();  // e.g. "xiao-a1b2c3", derived from the chip MAC address
}
