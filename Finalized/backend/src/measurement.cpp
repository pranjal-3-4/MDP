#include "voltiq/measurement.hpp"

#include <chrono>
#include <cmath>

namespace voltiq {

namespace {

bool fail(std::string* reason, const char* what) {
  if (reason) *reason = what;
  return false;
}

}  // namespace

bool validate(const Measurement& m, std::string* reason) {
  const double values[] = {m.voltage, m.current,     m.power,
                           m.energy,  m.powerFactor, m.frequency};
  for (double v : values) {
    if (!std::isfinite(v)) return fail(reason, "non-finite value");
  }
  if (m.voltage < 0.0 || m.voltage > kMaxVoltage) return fail(reason, "voltage out of range");
  if (m.current < 0.0 || m.current > kMaxCurrent) return fail(reason, "current out of range");
  if (m.power < 0.0 || m.power > kMaxPower) return fail(reason, "power out of range");
  if (m.energy < 0.0) return fail(reason, "negative energy");
  if (m.powerFactor < 0.0 || m.powerFactor > 1.0) return fail(reason, "power factor out of range");
  if (m.frequency < kMinFrequency || m.frequency > kMaxFrequency) {
    return fail(reason, "frequency out of range");
  }
  if (m.timestampMs <= 0) return fail(reason, "invalid timestamp");
  return true;
}

std::int64_t nowEpochMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

}  // namespace voltiq
