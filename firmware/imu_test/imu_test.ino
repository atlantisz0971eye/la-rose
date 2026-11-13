// IMU test for Seeed XIAO ESP32S3 (MPU6050-family, I2C, no library needed)
// Wiring: VCC -> 3V3, GND -> GND, SCL -> D5, SDA -> D4
//
// Step 1: scans the I2C bus and prints every device found.
// Step 2: reads WHO_AM_I, wakes the sensor, then streams accel / gyro / temp.

#include <Wire.h>

#define PIN_SDA D4
#define PIN_SCL D5

// MPU6050-family register map (also valid for MPU6500 / MPU9250 / ICM-206xx)
#define REG_PWR_MGMT_1   0x6B
#define REG_WHO_AM_I     0x75
#define REG_ACCEL_XOUT_H 0x3B

// Default full-scale ranges after reset: accel +-2 g, gyro +-250 dps
const float ACCEL_LSB_PER_G   = 16384.0f;
const float GYRO_LSB_PER_DPS  = 131.0f;

uint8_t imuAddr = 0;  // 0x68 (AD0 low) or 0x69 (AD0 high), found by scan

bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readRegs(uint8_t addr, uint8_t reg, uint8_t *buf, size_t len) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;  // repeated start
  if (Wire.requestFrom(addr, len) != len) return false;
  for (size_t i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

// Scan the bus, print all devices, remember the IMU address if present.
void scanBus() {
  Serial.println("Scanning I2C bus...");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  device at 0x%02X\n", addr);
      found++;
      if (addr == 0x68 || addr == 0x69) imuAddr = addr;
    }
  }
  if (found == 0) {
    Serial.println("  no device found - check wiring (SDA=D4, SCL=D5, 3V3, GND)");
  }
}

const char *chipName(uint8_t id) {
  switch (id) {
    case 0x68: return "MPU6050";
    case 0x70: return "MPU6500";
    case 0x71: return "MPU9250";
    case 0x73: return "MPU9255";
    case 0x11: return "ICM-20600";
    case 0x12: return "ICM-20602";
    case 0x98: return "ICM-20689 / MPU6050 clone";
    default:   return "unknown (MPU-compatible assumed)";
  }
}

bool initImu() {
  uint8_t id = 0;
  if (!readRegs(imuAddr, REG_WHO_AM_I, &id, 1)) return false;
  Serial.printf("WHO_AM_I = 0x%02X -> %s\n", id, chipName(id));

  // Clear the sleep bit and select the gyro X PLL as clock source
  if (!writeReg(imuAddr, REG_PWR_MGMT_1, 0x01)) return false;
  delay(100);
  return true;
}

void setup() {
  Serial.begin(115200);
  // Wait up to 3 s for the USB serial monitor so early prints are not lost
  unsigned long t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  Serial.println("\n=== XIAO ESP32S3 IMU test ===");
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);

}

bool imuReady = false;

// Scan and init; called repeatedly until it succeeds, so the status keeps
// printing even if the serial monitor was opened late.
bool tryStartImu() {
  imuAddr = 0;
  scanBus();
  if (imuAddr == 0) {
    Serial.println("No IMU at 0x68 / 0x69. Retrying in 2 s...");
    return false;
  }
  Serial.printf("IMU address: 0x%02X\n", imuAddr);
  if (!initImu()) {
    Serial.println("IMU init failed. Retrying in 2 s...");
    return false;
  }
  Serial.println("IMU ready. Units: accel g, gyro deg/s, temp C");
  return true;
}

void loop() {
  if (!imuReady) {
    imuReady = tryStartImu();
    if (!imuReady) delay(2000);
    return;
  }

  uint8_t raw[14];
  if (!readRegs(imuAddr, REG_ACCEL_XOUT_H, raw, sizeof(raw))) {
    Serial.println("read failed");
    delay(500);
    return;
  }

  int16_t ax = (raw[0]  << 8) | raw[1];
  int16_t ay = (raw[2]  << 8) | raw[3];
  int16_t az = (raw[4]  << 8) | raw[5];
  int16_t t  = (raw[6]  << 8) | raw[7];
  int16_t gx = (raw[8]  << 8) | raw[9];
  int16_t gy = (raw[10] << 8) | raw[11];
  int16_t gz = (raw[12] << 8) | raw[13];

  // "label:value" pairs so the Serial Plotter can graph each channel
  Serial.printf("ax:%.3f ay:%.3f az:%.3f gx:%.2f gy:%.2f gz:%.2f temp:%.1f\n",
                ax / ACCEL_LSB_PER_G, ay / ACCEL_LSB_PER_G, az / ACCEL_LSB_PER_G,
                gx / GYRO_LSB_PER_DPS, gy / GYRO_LSB_PER_DPS, gz / GYRO_LSB_PER_DPS,
                t / 340.0f + 36.53f);  // temp formula is MPU6050-specific

  delay(100);  // 10 Hz
}
