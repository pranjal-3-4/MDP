#pragma once

#include <condition_variable>
#include <mutex>
#include <thread>

#include "voltiq/simulation_model.hpp"
#include "voltiq/source.hpp"

namespace voltiq {

struct SimulatedSourceConfig {
  double rateHz = 10.0;  // samples per second, must be in (0, 100]
  SimulationConfig model;
};

// Runs a SimulationModel on its own thread at a steady rate and hands each
// reading to the callback. Uses absolute deadlines, so the rate does not
// drift even if a callback is occasionally slow.
class SimulatedSource final : public IMeasurementSource {
 public:
  explicit SimulatedSource(const SimulatedSourceConfig& cfg);
  ~SimulatedSource() override;

  SimulatedSource(const SimulatedSource&) = delete;
  SimulatedSource& operator=(const SimulatedSource&) = delete;

  SourceInfo info() const override;
  void start(MeasurementCallback onMeasurement) override;
  void stop() override;

 private:
  void run(MeasurementCallback onMeasurement);

  SimulatedSourceConfig cfg_;
  SimulationModel model_;

  std::thread thread_;
  std::mutex mutex_;
  std::condition_variable cv_;
  bool stopRequested_ = false;
  bool running_ = false;
};

}  // namespace voltiq
