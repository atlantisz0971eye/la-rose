#include "Camera.h"
#include <esp_camera.h>

namespace {
// Pin map for the XIAO ESP32S3 Sense (CAMERA_MODEL_XIAO_ESP32S3 in the
// arduino-esp32 CameraWebServer example).
const int PIN_XCLK = 10;
const int PIN_SIOD = 40;
const int PIN_SIOC = 39;
const int PIN_Y9 = 48;
const int PIN_Y8 = 11;
const int PIN_Y7 = 12;
const int PIN_Y6 = 14;
const int PIN_Y5 = 16;
const int PIN_Y4 = 18;
const int PIN_Y3 = 17;
const int PIN_Y2 = 15;
const int PIN_VSYNC = 38;
const int PIN_HREF = 47;
const int PIN_PCLK = 13;

struct SizeOption {
  const char *name;
  framesize_t size;
};
const SizeOption SIZES[] = {
  { "QVGA", FRAMESIZE_QVGA },  // 320x240
  { "VGA", FRAMESIZE_VGA },    // 640x480
  { "SVGA", FRAMESIZE_SVGA },  // 800x600
};
const char *const SIZE_NAMES[] = { "QVGA", "VGA", "SVGA", nullptr };
const framesize_t MAX_SIZE = FRAMESIZE_SVGA;  // frame buffers are allocated for this
const framesize_t ANALYSIS_SIZE = FRAMESIZE_QQVGA;  // 160x120, only for on-board analysis
const int FRAMES_TO_DROP_AFTER_CHANGE = 2;
const int WB_MODE_AUTO = 0;
const int WB_MODE_DAYLIGHT = 1;  // the driver's fixed "sunny" preset

bool ready = false;
const char *sensor = "none";
framesize_t currentSize = FRAMESIZE_VGA;
int currentWbMode = WB_MODE_AUTO;
uint16_t sensorPid = 0;

// Applies frame size and white balance, then discards the frames that were
// already in flight with the old settings.
bool configure(framesize_t size, int wbMode) {
  if (size == currentSize && wbMode == currentWbMode) return true;
  sensor_t *s = esp_camera_sensor_get();
  if (!s) return false;
  if (size != currentSize) {
    if (s->set_framesize(s, size) != 0) return false;
    currentSize = size;
  }
  if (wbMode != currentWbMode) {
    if (s->set_wb_mode) s->set_wb_mode(s, wbMode);
    currentWbMode = wbMode;
  }
  for (int i = 0; i < FRAMES_TO_DROP_AFTER_CHANGE; i++) {
    camera_fb_t *stale = esp_camera_fb_get();
    if (stale) esp_camera_fb_return(stale);
  }
  return true;
}

bool grab(CameraFrame &frame) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) return false;
  frame.data = fb->buf;
  frame.length = fb->len;
  frame.width = fb->width;
  frame.height = fb->height;
  frame.handle = fb;
  return true;
}

const SizeOption *findSize(const char *name) {
  if (!name) return nullptr;
  for (const SizeOption &option : SIZES) {
    if (strcasecmp(option.name, name) == 0) return &option;
  }
  return nullptr;
}
}

bool Camera::begin() {
  if (!psramFound()) {
    Serial.println("[camera] no PSRAM: build with board option PSRAM = OPI PSRAM");
    return false;
  }

  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = PIN_Y2;
  config.pin_d1 = PIN_Y3;
  config.pin_d2 = PIN_Y4;
  config.pin_d3 = PIN_Y5;
  config.pin_d4 = PIN_Y6;
  config.pin_d5 = PIN_Y7;
  config.pin_d6 = PIN_Y8;
  config.pin_d7 = PIN_Y9;
  config.pin_xclk = PIN_XCLK;
  config.pin_pclk = PIN_PCLK;
  config.pin_vsync = PIN_VSYNC;
  config.pin_href = PIN_HREF;
  config.pin_sccb_sda = PIN_SIOD;
  config.pin_sccb_scl = PIN_SIOC;
  config.pin_pwdn = -1;
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = MAX_SIZE;
  config.jpeg_quality = 12;  // 0-63, lower is better quality and bigger files
  config.fb_count = 2;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;  // always hand out the newest frame

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("[camera] init failed, error 0x%x\n", err);
    return false;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (!s) return false;
  sensorPid = s->id.PID;
  switch (s->id.PID) {
    case OV2640_PID: sensor = "OV2640"; break;
    case OV3660_PID: sensor = "OV3660"; break;
    case OV5640_PID: sensor = "OV5640"; break;
    default: sensor = "unknown"; break;
  }
  if (s->id.PID == OV3660_PID) {
    // Same corrections the vendor example applies to this sensor
    s->set_vflip(s, 1);
    s->set_brightness(s, 1);
    s->set_saturation(s, -2);
  }
  s->set_framesize(s, currentSize);
  ready = true;
  return true;
}

bool Camera::present() {
  return ready;
}

const char *Camera::sensorName() {
  return sensor;
}

const char *const *Camera::sizeNames() {
  return SIZE_NAMES;
}

bool Camera::isValidSize(const char *name) {
  return findSize(name) != nullptr;
}

bool Camera::capture(const char *sizeName, CameraFrame &frame) {
  if (!ready) return false;
  const SizeOption *option = findSize(sizeName);
  if (!option) return false;

  // Pictures meant for people always use automatic white balance
  if (!configure(option->size, WB_MODE_AUTO)) return false;
  return grab(frame);
}

bool Camera::captureForAnalysis(CameraFrame &frame) {
  if (!ready) return false;
  if (!configure(ANALYSIS_SIZE, WB_MODE_DAYLIGHT)) return false;
  return grab(frame);
}

bool Camera::exposure(uint32_t &lines, float &gain) {
  // Register layout shared by the OV3660 and OV5640 (see the driver's
  // get_aec_value / get_agc_gain); other sensors are not supported here.
  if (!ready || (sensorPid != OV3660_PID && sensorPid != OV5640_PID)) return false;
  sensor_t *s = esp_camera_sensor_get();
  if (!s || !s->get_reg) return false;
  int e0 = s->get_reg(s, 0x3500, 0xFF);
  int e1 = s->get_reg(s, 0x3501, 0xFF);
  int e2 = s->get_reg(s, 0x3502, 0xFF);
  int g0 = s->get_reg(s, 0x350A, 0xFF);
  int g1 = s->get_reg(s, 0x350B, 0xFF);
  if (e0 < 0 || e1 < 0 || e2 < 0 || g0 < 0 || g1 < 0) return false;
  lines = ((uint32_t)(e0 & 0x0F) << 12) | ((uint32_t)(e1 & 0xFF) << 4) | ((uint32_t)(e2 & 0xF0) >> 4);
  gain = (((g0 & 0x03) << 8) | (g1 & 0xFF)) / 16.0f;  // 10-bit value, 1/16 steps
  return true;
}

void Camera::release(CameraFrame &frame) {
  if (frame.handle) esp_camera_fb_return((camera_fb_t *)frame.handle);
  frame = CameraFrame();
}
