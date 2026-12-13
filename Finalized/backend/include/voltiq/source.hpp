#pragma once

#include <functional>
#include <string>

#include "voltiq/measurement.hpp"

namespace voltiq {

enum class SourceKind { Demo, Wokwi, Pzem };

struct SourceInfo {
  SourceKind kind;
  bool simulated;
  std::string label;
};

// Anything that produces measurements. The rest of the backend only talks to
// this interface, so swapping the simulator for a Wokwi bridge or a real
// PZEM-004T reader means writing one new class and changing one line in main.
class IMeasurementSource {
 public:
  using MeasurementCallback = std::function<void(const Measurement&)>;

  virtual ~IMeasurementSource() = default;

  virtual SourceInfo info() const = 0;

  // Begin producing measurements. The callback is invoked from the source's
  // own thread, so it must be thread-safe and must not block for long.
  // Throws std::logic_error if already started.
  virtual void start(MeasurementCallback onMeasurement) = 0;

  // Stop producing and join any worker thread. Safe to call more than once.
  virtual void stop() = 0;
};

}  // namespace voltiq
