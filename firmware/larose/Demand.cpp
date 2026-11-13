#include "Demand.h"

namespace {
const size_t MAX_PROJECTS = 8;
const uint32_t MIN_TTL_SEC = 5;
const uint32_t MAX_TTL_SEC = 300;
const uint16_t SUPPORTED_RATES[] = { 10, 50, 100 };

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
}

uint16_t Demand::normalizeRate(uint32_t requested) {
  for (uint16_t rate : SUPPORTED_RATES) {
    if (requested <= rate) return rate;
  }
  return SUPPORTED_RATES[sizeof(SUPPORTED_RATES) / sizeof(SUPPORTED_RATES[0]) - 1];
}

void Demand::set(const char *project, const Need &need, uint32_t ttlSec) {
  prune();
  Entry *e = find(project);

  if (!need.imu || ttlSec == 0) {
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
  e->need = need;
  e->need.imuRate = normalizeRate(need.imuRate);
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

  if (manual == ManualMode::Off) return result;
  if (manual == ManualMode::On) {
    result.imu = true;
    result.imuRate = manualImuRate;
    return result;
  }
  // Auto: union of all live demands, highest requested rate wins
  for (const Entry &e : entries) {
    if (!e.used || !e.need.imu) continue;
    result.imu = true;
    if (e.need.imuRate > result.imuRate) result.imuRate = e.need.imuRate;
  }
  return result;
}

bool Demand::pollChanged() {
  Need now = effective();
  if (now.imu == lastEffective.imu && now.imuRate == lastEffective.imuRate) return false;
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
    item["need"]["imu"]["rate"] = e.need.imuRate;
  }
}
