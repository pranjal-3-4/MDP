#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <random>

#include "voltiq/energy_accumulator.hpp"
#include "voltiq/measurement.hpp"

namespace voltiq {

struct SimulationConfig {
  double initialEnergyWh = 0.0;
  std::optional<std::uint64_t> seed;  // fixed seed gives a repeatable run
};

// Pure simulation of a single-phase mains load. No threads, no sleeping: the
// caller passes in the time of each sample, which makes it deterministic and
// testable.
//
// Ranges match the Wokwi ESP32 setup: 180-260 V and 0-0.5 A. Values are
// rounded to PZEM-004T resolution, and power is computed from the rounded
// numbers (V x I x PF), so the data is self-consistent.
class SimulationModel {
 public:
  using Clock = std::chrono::steady_clock;

  explicit SimulationModel(const SimulationConfig& cfg = {});

  // Produce the next reading. `now` drives the dynamics and the energy
  // integral; `timestampMs` is only stamped onto the result.
  Measurement sample(Clock::time_point now, std::int64_t timestampMs);

 private:
  double ouStep(double x, double mean, double theta, double sigma, double dt);

  std::mt19937_64 rng_;
  std::normal_distribution<double> normal_{0.0, 1.0};

  double voltage_;
  double current_;
  double currentTarget_;
  double powerFactor_;
  double frequency_;

  double elapsedS_ = 0.0;
  double nextLoadChangeS_;

  Clock::time_point last_{};
  bool hasLast_ = false;

  EnergyAccumulator energy_;
};

}  // namespace voltiq
