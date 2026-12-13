#include "voltiq/simulated_source.hpp"

#include <chrono>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "voltiq/log.hpp"

namespace voltiq {

namespace {

const SimulatedSourceConfig& checked(const SimulatedSourceConfig& cfg) {
  if (!std::isfinite(cfg.rateHz) || cfg.rateHz <= 0.0 || cfg.rateHz > 100.0) {
    throw std::invalid_argument("SimulatedSource: rateHz must be in (0, 100]");
  }
  return cfg;
}

}  // namespace

SimulatedSource::SimulatedSource(const SimulatedSourceConfig& cfg)
    : cfg_(checked(cfg)), model_(cfg.model) {}

SimulatedSource::~SimulatedSource() { stop(); }

SourceInfo SimulatedSource::info() const {
  return {SourceKind::Demo, true, "Simulated data generator"};
}

void SimulatedSource::start(MeasurementCallback onMeasurement) {
  if (!onMeasurement) throw std::invalid_argument("SimulatedSource: callback is empty");

  std::lock_guard<std::mutex> lock(mutex_);
  if (running_) throw std::logic_error("SimulatedSource: already started");
  running_ = true;
  stopRequested_ = false;
  thread_ = std::thread([this, cb = std::move(onMeasurement)]() mutable { run(std::move(cb)); });
}

void SimulatedSource::stop() {
  std::thread worker;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!running_) return;
    stopRequested_ = true;
    worker = std::move(thread_);
  }
  cv_.notify_all();
  if (worker.joinable()) worker.join();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    running_ = false;
  }
}

void SimulatedSource::run(MeasurementCallback onMeasurement) {
  using Clock = std::chrono::steady_clock;
  const auto interval =
      std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / cfg_.rateHz));

  auto next = Clock::now();
  std::unique_lock<std::mutex> lock(mutex_);
  while (!stopRequested_) {
    // Sleep until the next absolute deadline, or wake early if stop() is called.
    if (cv_.wait_until(lock, next, [this] { return stopRequested_; })) break;
    lock.unlock();

    try {
      const Measurement m = model_.sample(Clock::now(), nowEpochMs());
      onMeasurement(m);
    } catch (const std::exception& e) {
      log::warn(std::string("measurement callback failed: ") + e.what());
    } catch (...) {
      log::warn("measurement callback failed with an unknown error");
    }

    lock.lock();
    next += interval;
    const auto after = Clock::now();
    if (next < after) next = after;  // fell behind: resync instead of bursting
  }
}

}  // namespace voltiq
