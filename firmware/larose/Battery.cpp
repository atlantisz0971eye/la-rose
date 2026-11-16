#include "Battery.h"
#include <Preferences.h>
#include <esp_system.h>
#include "Demand.h"
#include "Camera.h"
#include "Imu.h"
#include "MediaGate.h"
#include "MqttLink.h"

#if ARDUINO_USB_MODE
#include <HWCDC.h>
#else
#include "tusb.h"
#endif

namespace {
const char *NVS_NAMESPACE = "larose";

// Current draw at the battery. The base figure comes from a discharge test on
// this unit (2026-11-16): idle on WiFi with the IMU wired, from a full charge
// to dropping off the network took 8.44 h, which is 118 mA against the nominal
// 1000 mAh. The other two are still assumptions: Seeed's published webcam
// average for the XIAO ESP32S3 Sense is 155 mA.
const float DRAW_BASE_MA = 118.0f;           // WiFi + MQTT, camera idle
const float DRAW_IMU_EXTRA_MA = 10.0f;       // frequent small publishes
const float DRAW_CAMERA_STREAM_MA = 155.0f;  // replaces the base figure

// While a USB host is attached the battery charges instead. Average over one
// charge on this unit: from run-flat to the charge LED going out took about
// 11.2 h with the board idle on WiFi.
const float CHARGE_MA = 89.0f;

const uint32_t DEFAULT_CAPACITY_MAH = 1000;
const uint32_t MIN_CAPACITY_MAH = 50;
const uint32_t MAX_CAPACITY_MAH = 20000;
const uint8_t LOW_PERCENT = 15;
const uint32_t TICK_MS = 1000;
const uint32_t SAVE_INTERVAL_MS = 5 * 60 * 1000;  // limits flash wear
const float SAVE_MIN_CHANGE_MAH = 1.0f;

float usedMah = 0;
float savedUsedMah = 0;
uint32_t capacityMah = DEFAULT_CAPACITY_MAH;
uint32_t brownouts = 0;        // restarts caused by supply voltage sagging
float usedAtLastBrownout = -1;  // estimate when that happened, -1 if never
float drawMa = 0;
uint32_t lastTickMs = 0;
uint32_t lastSaveMs = 0;
int8_t lastUsbState = -1;  // unknown until the first tick

// True when a computer is on the other end of the USB cable. A plain wall
// charger cannot be told apart from running on battery.
bool usbHostAttached() {
#if ARDUINO_USB_MODE
  return HWCDC::isPlugged();
#else
  return tud_mounted();
#endif
}

void save() {
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putFloat("bat_used", usedMah);
  prefs.end();
  savedUsedMah = usedMah;
  lastSaveMs = millis();
}

float currentDraw() {
  Need need = Demand::effective();
  if (need.camera && MediaGate::enabled() && Camera::present() && MqttLink::connected()) return DRAW_CAMERA_STREAM_MA;
  float ma = DRAW_BASE_MA;
  if (need.imu && Imu::present() && MqttLink::connected()) ma += DRAW_IMU_EXTRA_MA;
  return ma;
}
}

void Battery::begin() {
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  usedMah = prefs.getFloat("bat_used", 0);
  capacityMah = prefs.getUInt("bat_cap", DEFAULT_CAPACITY_MAH);
  brownouts = prefs.getUInt("bat_bo", 0);
  usedAtLastBrownout = prefs.getFloat("bat_bo_used", -1);

  // A brownout reset is the one real low-battery signal available: the
  // supply dipped far enough to restart the chip.
  if (esp_reset_reason() == ESP_RST_BROWNOUT) {
    brownouts++;
    usedAtLastBrownout = usedMah;
    prefs.putUInt("bat_bo", brownouts);
    prefs.putFloat("bat_bo_used", usedAtLastBrownout);
    Serial.printf("[battery] restarted after a brownout (count %lu)\n", (unsigned long)brownouts);
  }
  prefs.end();

  savedUsedMah = usedMah;
  lastTickMs = lastSaveMs = millis();
}

void Battery::loop() {
  uint32_t now = millis();
  uint32_t elapsed = now - lastTickMs;
  if (elapsed < TICK_MS) return;
  lastTickMs = now;

  float hours = elapsed / 3600000.0f;
  bool usb = usbHostAttached();
  if (usb != lastUsbState) {
    lastUsbState = usb;
    Serial.printf("[battery] estimate %d%%, %s\n",
                  constrain((int)lroundf(100.0f * (capacityMah - usedMah) / capacityMah), 0, 100),
                  usb ? "USB host attached, counting as charging" : "no USB host, counting as on battery");
  }
  if (usb) {
    drawMa = 0;
    usedMah -= CHARGE_MA * hours;
    if (usedMah < 0) usedMah = 0;
  } else {
    drawMa = currentDraw();
    usedMah += drawMa * hours;
    if (usedMah > capacityMah) usedMah = capacityMah;
  }

  if (now - lastSaveMs >= SAVE_INTERVAL_MS && fabsf(usedMah - savedUsedMah) >= SAVE_MIN_CHANGE_MAH) save();
}

void Battery::markFull() {
  usedMah = 0;
  save();
}

bool Battery::setCapacity(uint32_t mah) {
  if (mah < MIN_CAPACITY_MAH || mah > MAX_CAPACITY_MAH) return false;
  capacityMah = mah;
  Preferences prefs;
  prefs.begin(NVS_NAMESPACE, false);
  prefs.putUInt("bat_cap", capacityMah);
  prefs.end();
  if (usedMah > capacityMah) usedMah = capacityMah;
  return true;
}

void Battery::describe(JsonObject out) {
  float remaining = capacityMah - usedMah;
  int percent = constrain((int)lroundf(100.0f * remaining / capacityMah), 0, 100);
  bool external = usbHostAttached();

  out["estimated"] = true;  // counted from assumed currents, not measured
  out["percent"] = percent;
  out["usedMah"] = (int)lroundf(usedMah);
  out["capacityMah"] = capacityMah;
  out["external"] = external;
  out["drawMa"] = (int)lroundf(drawMa);
  if (!external && drawMa > 0) out["hoursLeft"] = serialized(String(remaining / drawMa, 1));
  out["low"] = !external && percent <= LOW_PERCENT;
  out["brownouts"] = brownouts;
  if (usedAtLastBrownout >= 0) out["usedAtLastBrownout"] = (int)lroundf(usedAtLastBrownout);
}
