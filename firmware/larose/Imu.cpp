#include "Imu.h"
#include <Wire.h>

namespace {
const uint8_t REG_CONFIG = 0x1A;
const uint8_t REG_ACCEL_XOUT_H = 0x3B;
const uint8_t REG_PWR_MGMT_1 = 0x6B;
const uint8_t REG_WHO_AM_I = 0x75;

// Default full-scale ranges after reset: accel +-2 g, gyro +-250 dps
const float ACCEL_LSB_PER_G = 16384.0f;
const float GYRO_LSB_PER_DPS = 131.0f;

uint8_t imuAddr = 0;
uint8_t chipId = 0;

bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readRegs(uint8_t reg, uint8_t *buf, size_t len) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(imuAddr, len) != len) return false;
  for (size_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

bool probe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}
}

bool Imu::begin() {
  Wire.begin(D4, D5);
  Wire.setClock(400000);

  imuAddr = probe(0x68) ? 0x68 : (probe(0x69) ? 0x69 : 0);
  if (imuAddr == 0) return false;

  if (!readRegs(REG_WHO_AM_I, &chipId, 1)) {
    imuAddr = 0;
    return false;
  }
  // Clear the sleep bit, clock from the gyro X PLL
  if (!writeReg(REG_PWR_MGMT_1, 0x01)) {
    imuAddr = 0;
    return false;
  }
  delay(100);
  // Digital low-pass filter ~44 Hz: less noise at the rates we report
  writeReg(REG_CONFIG, 0x03);
  return true;
}

bool Imu::present() {
  return imuAddr != 0;
}

uint8_t Imu::address() {
  return imuAddr;
}

uint8_t Imu::whoAmI() {
  return chipId;
}

bool Imu::read(ImuSample &out) {
  if (imuAddr == 0) return false;
  uint8_t raw[14];
  if (!readRegs(REG_ACCEL_XOUT_H, raw, sizeof(raw))) return false;

  auto word = [&raw](int i) { return (int16_t)((raw[i] << 8) | raw[i + 1]); };
  out.ax = word(0) / ACCEL_LSB_PER_G;
  out.ay = word(2) / ACCEL_LSB_PER_G;
  out.az = word(4) / ACCEL_LSB_PER_G;
  out.gx = word(8) / GYRO_LSB_PER_DPS;
  out.gy = word(10) / GYRO_LSB_PER_DPS;
  out.gz = word(12) / GYRO_LSB_PER_DPS;
  return true;
}
