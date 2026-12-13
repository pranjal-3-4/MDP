#include "voltiq/simulation_model.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace voltiq {

namespace {

// Wokwi ESP32 ranges.
constexpr double kVoltageMin = 180.0;
constexpr double kVoltageMax = 260.0;
constexpr double kVoltageMean = 230.0;
constexpr double kCurrentMax = 0.5;

// Typical "appliance" load levels in amps; the simulated load hops between them.
constexpr double kLoadLevels[] = {0.02, 0.08, 0.15, 0.24, 0.33, 0.42, 0.50};

constexpr double kCurrentLagSeconds = 1.5;  // how fast current follows a load change
constexpr double kLoadHoldMinS = 4.0;
constexpr double kLoadHoldMaxS = 12.0;

double clampTo(double v, double lo, double hi) { return std::min(std::max(v, lo), hi); }

double roundTo(double v, double step) { return std::round(v / step) * step; }

std::mt19937_64 makeRng(const SimulationConfig& cfg) {
  if (cfg.seed) return std::mt19937_64(*cfg.seed);
  std::random_device rd;
  const std::uint64_t seed = (static_cast<std::uint64_t>(rd()) << 32) ^ rd();
  return std::mt19937_64(seed);
}

}  // namespace

SimulationModel::SimulationModel(const SimulationConfig& cfg)
    : rng_(makeRng(cfg)),
      voltage_(kVoltageMean),
      current_(0.15),
      currentTarget_(0.15),
      powerFactor_(0.95),
      frequency_(50.0),
      nextLoadChangeS_(6.0),
      energy_(cfg.initialEnergyWh) {}

// One step of an Ornstein-Uhlenbeck (mean-reverting random walk) process using
// the exact discretisation, so it stays stable for any dt.
double SimulationModel::ouStep(double x, double mean, double theta, double sigma, double dt) {
  const double decay = std::exp(-theta * dt);
  const double sd = sigma * std::sqrt((1.0 - decay * decay) / (2.0 * theta));
  return mean + (x - mean) * decay + sd * normal_(rng_);
}

Measurement SimulationModel::sample(Clock::time_point now, std::int64_t timestampMs) {
  double dt = 0.0;
  if (hasLast_) {
    dt = std::chrono::duration<double>(now - last_).count();
    if (dt < 0.0) dt = 0.0;
  }
  last_ = now;
  hasLast_ = true;
  elapsedS_ += dt;

  if (dt > 0.0) {
    voltage_ = clampTo(ouStep(voltage_, kVoltageMean, 0.15, 1.2, dt), kVoltageMin, kVoltageMax);
    powerFactor_ = clampTo(ouStep(powerFactor_, 0.95, 0.20, 0.01, dt), 0.85, 1.0);
    frequency_ = clampTo(ouStep(frequency_, 50.0, 0.50, 0.03, dt), 49.8, 50.2);

    // The load switches between appliance levels every few seconds; the
    // current eases toward the new level instead of jumping.
    if (elapsedS_ >= nextLoadChangeS_) {
      std::uniform_int_distribution<std::size_t> pick(0, std::size(kLoadLevels) - 1);
      std::uniform_real_distribution<double> hold(kLoadHoldMinS, kLoadHoldMaxS);
      currentTarget_ = kLoadLevels[pick(rng_)];
      nextLoadChangeS_ = elapsedS_ + hold(rng_);
    }
    current_ += (currentTarget_ - current_) * (1.0 - std::exp(-dt / kCurrentLagSeconds));
  }

  // Measurement noise on top of the smooth value.
  const double iNoisy = clampTo(current_ + 0.002 * normal_(rng_), 0.0, kCurrentMax);

  Measurement m;
  m.voltage = roundTo(voltage_, 0.1);
  m.current = roundTo(iNoisy, 0.001);
  m.powerFactor = roundTo(powerFactor_, 0.01);
  m.frequency = roundTo(frequency_, 0.01);
  m.power = roundTo(m.voltage * m.current * m.powerFactor, 0.1);
  m.energy = energy_.update(m.power, now);
  m.simulated = true;
  m.timestampMs = timestampMs;
  return m;
}

}  // namespace voltiq
