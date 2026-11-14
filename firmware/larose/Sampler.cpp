#include "Sampler.h"
#include "Demand.h"
#include "Imu.h"
#include "MqttLink.h"

namespace {
const size_t MAX_BATCH = 20;
const uint16_t BATCHES_PER_SECOND = 5;

ImuSample batch[MAX_BATCH];
size_t batchCount = 0;
uint32_t batchT0 = 0;
uint32_t nextSampleMs = 0;

// Counts samples per wall-clock second so the real rate can be reported
// next to the requested one.
uint32_t windowStartMs = 0;
uint16_t windowCount = 0;
uint16_t lastSecondHz = 0;

void tickRateWindow(uint32_t now) {
  if (now - windowStartMs < 1000) return;
  // More than two seconds since the last tick means sampling was idle
  lastSecondHz = (now - windowStartMs < 2000) ? windowCount : 0;
  windowStartMs = now;
  windowCount = 0;
}
}

uint16_t Sampler::measuredHz() {
  return lastSecondHz;
}

void Sampler::loop() {
  uint32_t now = millis();
  tickRateWindow(now);

  Need need = Demand::effective();
  if (!need.imu || !Imu::present() || !MqttLink::connected()) {
    batchCount = 0;
    return;
  }

  uint16_t dtMs = 1000 / need.imuRate;
  if ((int32_t)(now - nextSampleMs) < 0) return;
  // After a stall (TLS handshake, HTTP request) resync instead of bursting
  if (now - nextSampleMs > 500) nextSampleMs = now;
  nextSampleMs += dtMs;

  ImuSample sample;
  if (!Imu::read(sample)) return;
  windowCount++;
  if (batchCount == 0) batchT0 = now;
  batch[batchCount++] = sample;

  size_t target = max<size_t>(1, need.imuRate / BATCHES_PER_SECOND);
  if (batchCount >= min(target, MAX_BATCH)) {
    MqttLink::publishImuBatch(batchT0, dtMs, batch, batchCount);
    batchCount = 0;
  }
}
