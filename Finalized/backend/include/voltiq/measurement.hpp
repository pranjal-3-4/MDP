#pragma once

#include <cstdint>
#include <string>

namespace voltiq {

// One electrical reading. This is the single data model used everywhere in
// the backend: sources produce it, the protocol layer serialises it.
struct Measurement {
  double voltage = 0.0;      // V (RMS)
  double current = 0.0;      // A (RMS)
  double power = 0.0;        // W, active power
  double energy = 0.0;       // Wh, cumulative since the source started
  double powerFactor = 0.0;  // 0..1
  double frequency = 0.0;    // Hz
  bool simulated = true;     // false only for real hardware sources
  std::int64_t timestampMs = 0;  // Unix epoch, milliseconds
};

// Sanity limits, sized for the PZEM-004T V3.0 (10 A) so the same check works
// when real hardware replaces the simulation.
inline constexpr double kMaxVoltage = 300.0;
inline constexpr double kMaxCurrent = 10.0;
inline constexpr double kMaxPower = 3000.0;
inline constexpr double kMinFrequency = 40.0;
inline constexpr double kMaxFrequency = 70.0;

// True when every field is finite and inside its sane range. On failure,
// `reason` (if given) describes the first problem found.
bool validate(const Measurement& m, std::string* reason = nullptr);

// Current wall-clock time as Unix epoch milliseconds.
std::int64_t nowEpochMs();

}  // namespace voltiq
