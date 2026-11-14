#include "Demand.h"

namespace {
const size_t MAX_PROJECTS = 8;
const uint32_t MIN_TTL_SEC = 5;
const uint32_t MAX_TTL_SEC = 300;
const uint16_t SUPPORTED_RATES[] = { 10, 50, 100 };
const uint8_t SUPPORTED_CAMERA_FPS[] = { 1, 2, 5 };
const uint8_t SUPPORTED_AMBIENT_PERIODS[] = { 1, 2, 5, 10 };

struct Entry {
  bool used = false;
  char project[32] = "";
  Need need;
  uint32_t startMs = 0;
  uint32_t ttlMs = 0;
};

Entry entries[MAX_PROJECTS];
ManualMode manual = ManualMode::Auto;
uint16_t manualImuRate = 50;
Need lastEffective;

// millis() wraps after ~49 days; unsigned subtraction stays correct across it.
bool expired(const Entry &e) {
  return millis() - e.startMs >= e.ttlMs;
}

void prune() {
  for (Entry &e : entries) {
    if (e.used && expired(e)) e.used = false;
  }
}

Entry *find(const char *project) {
  for (Entry &e : entries) {
    if (e.used && strcmp(e.project, project) == 0) return &e;
  }
  return nullptr;
}

template<typename T, size_t N>
T roundUp(const T (&supported)[N], uint32_t requested) {
  for (T value : supported) {
    if (requested <= value) return value;
  }
  return supported[N - 1];
}
}

uint16_t Demand::normalizeRate(uint32_t requested) {
  return roundUp(SUPPORTED_RATES, requested);
}

uint8_t Demand::normalizeCameraFps(uint32_t requested) {
  return roundUp(SUPPORTED_CAMERA_FPS, requested);
}

// Streaming is limited to the two smallest sizes to keep frames small.
const char *Demand::normalizeCameraSize(const char *requested) {
  return requested && strcasecmp(requested, "VGA") == 0 ? "VGA" : "QVGA";
}

uint8_t Demand::normalizeAmbientPeriod(uint32_t requested) {
  return roundUp(SUPPORTED_AMBIENT_PERIODS, requested);
}

void Demand::set(const char *project, const Need &need, uint32_t ttlSec) {
  prune();
  Entry *e = find(project);

  if (!need.any() || ttlSec == 0) {
    if (e) e->used = false;
    return;
  }
  if (!e) {
    for (Entry &slot : entries) {
      if (!slot.used) {
        e = &slot;
        break;
      }
    }
  }
  if (!e) return;  // table full: ignore the newcomer rather than evict someone

  e->used = true;
  strlcpy(e->project, project, sizeof(e->project));
  e->need = Need();
  if (need.imu) {
    e->need.imu = true;
    e->need.imuRate = normalizeRate(need.imuRate);
  }
  if (need.camera) {
    e->need.camera = true;
    e->need.cameraFps = normalizeCameraFps(need.cameraFps);
    strlcpy(e->need.cameraSize, normalizeCameraSize(need.cameraSize), sizeof(e->need.cameraSize));
  }
  if (need.ambient) {
    e->need.ambient = true;
    e->need.ambientPeriod = normalizeAmbientPeriod(need.ambientPeriod);
  }
  e->startMs = millis();
  e->ttlMs = constrain(ttlSec, MIN_TTL_SEC, MAX_TTL_SEC) * 1000UL;
}

void Demand::setManual(ManualMode mode, uint16_t rate) {
  manual = mode;
  manualImuRate = normalizeRate(rate);
}

ManualMode Demand::manualMode() {
  return manual;
}

uint16_t Demand::manualRate() {
  return manualImuRate;
}

const char *Demand::manualModeName() {
  switch (manual) {
    case ManualMode::On: return "on";
    case ManualMode::Off: return "off";
    default: return "auto";
  }
}

Need Demand::effective() {
  prune();
  Need result;

  // Union of all live demands: the most demanding request wins
  for (const Entry &e : entries) {
    if (!e.used) continue;
    if (e.need.imu) {
      result.imu = true;
      if (e.need.imuRate > result.imuRate) result.imuRate = e.need.imuRate;
    }
    if (e.need.camera) {
      result.camera = true;
      if (e.need.cameraFps > result.cameraFps) result.cameraFps = e.need.cameraFps;
      if (result.cameraSize[0] == '\0' || strcmp(e.need.cameraSize, "VGA") == 0) {
        strlcpy(result.cameraSize, e.need.cameraSize, sizeof(result.cameraSize));
      }
    }
    if (e.need.ambient) {
      // The most frequent request wins
      if (!result.ambient || e.need.ambientPeriod < result.ambientPeriod) result.ambientPeriod = e.need.ambientPeriod;
      result.ambient = true;
    }
  }

  // The manual override replaces only the IMU part
  if (manual == ManualMode::Off) {
    result.imu = false;
    result.imuRate = 0;
  } else if (manual == ManualMode::On) {
    result.imu = true;
    result.imuRate = manualImuRate;
  }
  return result;
}

bool Demand::pollChanged() {
  Need now = effective();
  if (now == lastEffective) return false;
  lastEffective = now;
  return true;
}

void Demand::describe(JsonArray out) {
  prune();
  for (const Entry &e : entries) {
    if (!e.used) continue;
    JsonObject item = out.add<JsonObject>();
    item["project"] = e.project;
    item["ttlLeft"] = (e.ttlMs - (millis() - e.startMs)) / 1000;
    JsonObject need = item["need"].to<JsonObject>();
    if (e.need.imu) need["imu"]["rate"] = e.need.imuRate;
    if (e.need.camera) {
      need["camera"]["fps"] = e.need.cameraFps;
      need["camera"]["size"] = e.need.cameraSize;
    }
    if (e.need.ambient) need["ambient"]["period"] = e.need.ambientPeriod;
  }
}
