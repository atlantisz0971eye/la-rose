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

const uint8_t PWR_SLEEP_BIT = 0x40;
const uint32_t HEALTH_CHECK_MS = 1000;

uint8_t imuAddr = 0;
uint8_t chipId = 0;
uint32_t resets = 0;
uint32_t lastHealthCheckMs = 0;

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

// Wakes the sensor and applies our register settings.
bool configure() {
  // Clear the sleep bit, clock from the gyro X PLL
  if (!writeReg(REG_PWR_MGMT_1, 0x01)) return false;
  delay(30);
  // Digital low-pass filter ~44 Hz: less noise at the rates we report
  return writeReg(REG_CONFIG, 0x03);
}

// A supply dip resets the sensor back to its power-on sleep state while it
// still answers on I2C, so data silently reads as zero. Detect and recover.
void checkHealth() {
  if (millis() - lastHealthCheckMs < HEALTH_CHECK_MS) return;
  lastHealthCheckMs = millis();
  uint8_t pwr = 0;
  if (!readRegs(REG_PWR_MGMT_1, &pwr, 1) || !(pwr & PWR_SLEEP_BIT)) return;
  resets++;
  Serial.printf("[imu] sensor had reset itself (count %lu), re-initialising\n", (unsigned long)resets);
  configure();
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
  if (!configure()) {
    imuAddr = 0;
    return false;
  }
  delay(70);  // let the first conversions settle
  return true;
}

void Imu::debugDump() {
  if (imuAddr == 0) {
    Serial.println("[imu-debug] no sensor");
    return;
  }
  uint8_t pwr = 0xFF, cfg = 0xFF, who = 0xFF, raw[14] = { 0 };
  bool okPwr = readRegs(REG_PWR_MGMT_1, &pwr, 1);
  bool okCfg = readRegs(REG_CONFIG, &cfg, 1);
  bool okWho = readRegs(REG_WHO_AM_I, &who, 1);
  bool okRaw = readRegs(REG_ACCEL_XOUT_H, raw, sizeof(raw));
  Serial.printf("[imu-debug] pwr=%02X(%d) cfg=%02X(%d) who=%02X(%d) raw(%d)=", pwr, okPwr, cfg, okCfg, who, okWho, okRaw);
  for (uint8_t b : raw) Serial.printf("%02X ", b);
  ImuSample s;
  if (read(s)) Serial.printf("-> a=%.3f,%.3f,%.3f g=%.2f,%.2f,%.2f", s.ax, s.ay, s.az, s.gx, s.gy, s.gz);
  Serial.println();
}

uint32_t Imu::resetCount() {
  return resets;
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
  checkHealth();
  uint8_t raw[14];
  if (!readRegs(REG_ACCEL_XOUT_H, raw, sizeof(raw))) return false;

  // Not named `word`: Arduino.h defines a word() macro that would hijack the call.
  auto be16 = [&raw](int i) { return (int16_t)((raw[i] << 8) | raw[i + 1]); };
  out.ax = be16(0) / ACCEL_LSB_PER_G;
  out.ay = be16(2) / ACCEL_LSB_PER_G;
  out.az = be16(4) / ACCEL_LSB_PER_G;
  out.gx = be16(8) / GYRO_LSB_PER_DPS;
  out.gy = be16(10) / GYRO_LSB_PER_DPS;
  out.gz = be16(12) / GYRO_LSB_PER_DPS;
  return true;
}
