#include "Ambient.h"
#include "Camera.h"
#include "Demand.h"
#include "MediaGate.h"
#include "Mic.h"
#include "MqttLink.h"
#include "jpeg_decoder.h"

namespace {
// ---------- sound ----------
const size_t FFT_SIZE = 1024;                // 64 ms of audio at 16 kHz
const size_t FIRST_BIN = 7;                  // ignore bins below ~110 Hz
// The microphone's own low-frequency noise would otherwise dominate both the
// level and the pitch, so it is filtered out first (one-pole high-pass, ~100 Hz).
const float HIGH_PASS_ALPHA = 0.962f;
const float SILENCE_DBFS = -60.0f;           // below this a "pitch" is just noise
const float PEAK_PROMINENCE = 4.0f;          // a real tone stands this far above the average bin

int16_t pcm[FFT_SIZE];
float re[FFT_SIZE];
float im[FFT_SIZE];

// In-place iterative radix-2 FFT
void fft(float *real, float *imag, size_t n) {
  for (size_t i = 1, j = 0; i < n; i++) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      float t = real[i];
      real[i] = real[j];
      real[j] = t;
      t = imag[i];
      imag[i] = imag[j];
      imag[j] = t;
    }
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    float angle = -2.0f * PI / len;
    float wr = cosf(angle), wi = sinf(angle);
    for (size_t i = 0; i < n; i += len) {
      float cr = 1.0f, ci = 0.0f;
      for (size_t k = 0; k < len / 2; k++) {
        size_t a = i + k, b = i + k + len / 2;
        float vr = real[b] * cr - imag[b] * ci;
        float vi = real[b] * ci + imag[b] * cr;
        real[b] = real[a] - vr;
        imag[b] = imag[a] - vi;
        real[a] += vr;
        imag[a] += vi;
        float next = cr * wr - ci * wi;
        ci = cr * wi + ci * wr;
        cr = next;
      }
    }
  }
}

bool measureSound(JsonObject out) {
  if (!Mic::present() || Mic::read(pcm, FFT_SIZE) != FFT_SIZE) return false;

  float mean = 0;
  for (int16_t s : pcm) mean += s;
  mean /= FFT_SIZE;

  float sumSquares = 0;
  float previousIn = pcm[0] - mean, filtered = 0;
  for (size_t i = 0; i < FFT_SIZE; i++) {
    float in = pcm[i] - mean;  // the microphone has a DC offset
    filtered = HIGH_PASS_ALPHA * (filtered + in - previousIn);
    previousIn = in;
    float v = filtered;
    sumSquares += v * v;
    float window = 0.5f - 0.5f * cosf(2.0f * PI * i / (FFT_SIZE - 1));  // Hann
    re[i] = v * window;
    im[i] = 0;
  }
  float rms = sqrtf(sumSquares / FFT_SIZE);
  // dB relative to the microphone's full scale, not calibrated sound pressure
  float db = 20.0f * log10f(max(rms, 1.0f) / 32768.0f);
  out["db"] = serialized(String(db, 1));

  if (db < SILENCE_DBFS) {
    out["peakHz"] = nullptr;
    out["centroidHz"] = nullptr;
    return true;
  }

  fft(re, im, FFT_SIZE);
  const float binHz = (float)Mic::SAMPLE_RATE / FFT_SIZE;
  size_t peak = FIRST_BIN;
  float peakMag = 0, magSum = 0, weighted = 0;
  static float mag[FFT_SIZE / 2];
  for (size_t i = FIRST_BIN; i < FFT_SIZE / 2; i++) {
    mag[i] = sqrtf(re[i] * re[i] + im[i] * im[i]);
    magSum += mag[i];
    weighted += mag[i] * i;
    if (mag[i] > peakMag) {
      peakMag = mag[i];
      peak = i;
    }
  }
  // Parabolic interpolation between neighbouring bins sharpens the estimate
  float offset = 0;
  if (peak > FIRST_BIN && peak < FFT_SIZE / 2 - 1) {
    float a = mag[peak - 1], b = mag[peak], c = mag[peak + 1];
    float denom = a - 2 * b + c;
    if (fabsf(denom) > 1e-6f) offset = 0.5f * (a - c) / denom;
  }
  // Broadband noise has no meaningful pitch: report one only when a tone stands out
  float average = magSum / (FFT_SIZE / 2 - FIRST_BIN);
  if (peakMag >= PEAK_PROMINENCE * average) out["peakHz"] = (int)lroundf((peak + offset) * binHz);
  else out["peakHz"] = nullptr;
  out["centroidHz"] = magSum > 0 ? (int)lroundf(weighted / magSum * binHz) : 0;
  return true;
}

// ---------- light ----------
// Frames are decoded at 1/8 scale: QQVGA -> 20x15, VGA -> 80x60 pixels.
const size_t MAX_THUMB_BYTES = 80 * 60 * 3;
const float MIN_LUMA_FOR_COLOUR = 0.02f;   // too dark: colour is sensor noise
// The fixed white balance preset is a daylight one (~5500 K) while sRGB
// white means 6500 K, so shift the estimate by that difference in mired.
const float PRESET_SHIFT_MIRED = 1e6f / 5500.0f - 1e6f / 6500.0f;

uint8_t thumb[MAX_THUMB_BYTES];

float srgbToLinear(uint8_t value) {
  float c = value / 255.0f;
  return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

bool measureLight(JsonObject out) {
  if (!Camera::present()) return false;

  // While the live view is running, borrow its settings instead of fighting
  // over the sensor; colour temperature needs the fixed white balance, so it
  // is only available when the stream is off.
  Need need = Demand::effective();
  bool streaming = need.camera && MediaGate::enabled();

  CameraFrame frame;
  bool ok = streaming ? Camera::capture(need.cameraSize, frame) : Camera::captureForAnalysis(frame);
  if (!ok) return false;

  esp_jpeg_image_cfg_t config = {};
  config.indata = (uint8_t *)frame.data;
  config.indata_size = frame.length;
  config.outbuf = thumb;
  config.outbuf_size = sizeof(thumb);
  config.out_format = JPEG_IMAGE_FORMAT_RGB888;
  config.out_scale = JPEG_IMAGE_SCALE_1_8;
  esp_jpeg_image_output_t image = {};
  esp_err_t err = esp_jpeg_decode(&config, &image);
  Camera::release(frame);
  if (err != ESP_OK || image.width == 0 || image.height == 0) return false;

  size_t pixels = (size_t)image.width * image.height;
  float r = 0, g = 0, b = 0;
  for (size_t i = 0; i < pixels; i++) {
    r += srgbToLinear(thumb[i * 3]);
    g += srgbToLinear(thumb[i * 3 + 1]);
    b += srgbToLinear(thumb[i * 3 + 2]);
  }
  r /= pixels;
  g /= pixels;
  b /= pixels;
  float luma = 0.2126f * r + 0.7152f * g + 0.0722f * b;
  out["luma"] = serialized(String(luma, 3));

  // Auto exposure hides how bright the scene is, so divide it back out.
  // The result is a relative level (in dB-like units), not lux.
  uint32_t exposureLines;
  float gain;
  if (Camera::exposure(exposureLines, gain) && exposureLines > 0 && gain > 0) {
    float level = 10.0f * log10f(max(luma, 1e-4f) * 1e6f / (exposureLines * gain));
    out["level"] = serialized(String(level, 1));
    out["exposure"] = exposureLines;
    out["gain"] = serialized(String(gain, 2));
  } else {
    out["level"] = nullptr;
  }

  if (streaming || luma < MIN_LUMA_FOR_COLOUR) {
    out["cct"] = nullptr;
  } else {
    // Average colour -> CIE xy -> correlated colour temperature (McCamy)
    float X = 0.4124f * r + 0.3576f * g + 0.1805f * b;
    float Y = 0.2126f * r + 0.7152f * g + 0.0722f * b;
    float Z = 0.0193f * r + 0.1192f * g + 0.9505f * b;
    float sum = X + Y + Z;
    float x = X / sum, y = Y / sum;
    float n = (x - 0.3320f) / (0.1858f - y);
    float imageCct = 449.0f * n * n * n + 3525.0f * n * n + 6823.3f * n + 5520.33f;
    if (imageCct > 1000.0f && imageCct < 25000.0f) {
      float cct = 1e6f / (1e6f / imageCct + PRESET_SHIFT_MIRED);
      out["cct"] = (int)(lroundf(cct / 50.0f) * 50);  // finer steps would be false precision
    } else {
      out["cct"] = nullptr;
    }
  }
  return true;
}

uint32_t nextMeasureMs = 0;
}

void Ambient::measure(JsonObject out) {
  // Sound first: reading the microphone right after a camera capture would
  // pick up nothing wrong, but this order keeps the audio window undisturbed.
  JsonObject sound = out["sound"].to<JsonObject>();
  if (!measureSound(sound)) out["sound"] = nullptr;
  JsonObject light = out["light"].to<JsonObject>();
  if (!measureLight(light)) out["light"] = nullptr;
}

void Ambient::loop() {
  Need need = Demand::effective();
  if (!need.ambient || !MqttLink::connected()) return;

  uint32_t now = millis();
  if ((int32_t)(now - nextMeasureMs) < 0) return;
  nextMeasureMs = now + need.ambientPeriod * 1000UL;

  JsonDocument doc;
  measure(doc.to<JsonObject>());
  doc["t"] = now;
  String payload;
  serializeJson(doc, payload);
  MqttLink::publishAmbient(payload.c_str());
}
