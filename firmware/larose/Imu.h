// MPU6050-family IMU driver (I2C, SDA=D4, SCL=D5).
#pragma once
#include <Arduino.h>

struct ImuSample {
  float ax, ay, az;  // g
  float gx, gy, gz;  // deg/s
};

namespace Imu {
bool begin();     // probes 0x68 / 0x69 and wakes the sensor
bool present();
uint8_t address();
uint8_t whoAmI();
uint32_t resetCount();  // times the sensor was found reset and recovered
bool read(ImuSample &out);
void debugDump();  // prints raw register values to Serial
}
