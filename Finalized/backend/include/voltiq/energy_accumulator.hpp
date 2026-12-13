#pragma once

#include <chrono>
#include <cmath>

namespace voltiq {

// Integrates power over real elapsed time to get energy in Wh.
//
//  - Uses the trapezoidal rule between consecutive samples, so the result does
//    not depend on the sample rate being perfectly steady.
//  - Time comes from the caller (steady clock), which keeps this class pure
//    and easy to test with synthetic timestamps.
//  - If the gap between two samples is larger than `maxGapSeconds`, that gap
//    is treated as an outage and is NOT integrated, so a stalled process can't
//    credit minutes of fake consumption.
class EnergyAccumulator {
 public:
  using Clock = std::chrono::steady_clock;

  explicit EnergyAccumulator(double initialWh = 0.0, double maxGapSeconds = 2.0)
      : totalWh_(initialWh), maxGapSeconds_(maxGapSeconds) {}

  // Feed the latest power sample. Returns the cumulative energy in Wh.
  double update(double powerW, Clock::time_point now) {
    if (!std::isfinite(powerW) || powerW < 0.0) {
      return totalWh_;  // ignore bad samples, keep the previous baseline
    }
    if (hasPrev_) {
      const double dt = std::chrono::duration<double>(now - prevTime_).count();
      if (dt > 0.0 && dt <= maxGapSeconds_) {
        totalWh_ += 0.5 * (prevPowerW_ + powerW) * dt / 3600.0;
      }
    }
    prevPowerW_ = powerW;
    prevTime_ = now;
    hasPrev_ = true;
    return totalWh_;
  }

  double totalWh() const { return totalWh_; }

  void reset(double wh = 0.0) {
    totalWh_ = wh;
    hasPrev_ = false;
  }

 private:
  double totalWh_;
  double maxGapSeconds_;
  double prevPowerW_ = 0.0;
  Clock::time_point prevTime_{};
  bool hasPrev_ = false;
};

}  // namespace voltiq
