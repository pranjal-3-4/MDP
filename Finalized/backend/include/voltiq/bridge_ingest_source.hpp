#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "voltiq/source.hpp"

namespace voltiq {

struct BridgeIngestConfig {
  // Loopback only by default: the Wokwi bridge runs on this machine, and an
  // open ingest port would let anyone on the LAN inject "Wokwi" readings.
  std::string bindAddress = "127.0.0.1";
  std::uint16_t port = 8766;       // 0 = let the OS pick (used by tests)
  double staleAfterSeconds = 3.0;  // architecture.md: stale after 3 s without data
};

enum class IngestState { Idle, Live, Stale };
const char* ingestStateName(IngestState s);

struct BridgeIngestStats {
  IngestState state = IngestState::Idle;
  bool bridgeConnected = false;
  std::uint64_t accepted = 0;  // valid readings handed to the callback
  std::uint64_t dropped = 0;   // malformed, out-of-range or pre-hello frames
  std::int64_t msSinceLastFrame = -1;  // -1 = nothing received yet
};

// Source fed by `voltiq-bridge` over TCP (NDJSON, architecture.md hop B).
//
//  - Listens on 127.0.0.1:<port>; one bridge at a time (a new connection
//    replaces the old one, so a half-open socket can't block a restart).
//  - The bridge must say hello first. Only source "wokwi" is accepted today;
//    "pzem" is rejected until a real PZEM path exists, so nothing can make the
//    app show LIVE by claiming to be hardware.
//  - Energy is whatever the device reports; it is NOT re-integrated here.
//  - Timestamps are set on receipt (the simulated device has no wall clock).
//  - NO silent fallback: if the bridge goes quiet the state becomes Stale and
//    nothing is emitted. Demo data is never substituted.
class BridgeIngestSource final : public IMeasurementSource {
 public:
  explicit BridgeIngestSource(const BridgeIngestConfig& cfg = {});
  ~BridgeIngestSource() override;

  BridgeIngestSource(const BridgeIngestSource&) = delete;
  BridgeIngestSource& operator=(const BridgeIngestSource&) = delete;

  SourceInfo info() const override;

  // Binds and listens synchronously, so a busy port throws std::runtime_error
  // right here instead of failing silently on a thread.
  void start(MeasurementCallback onMeasurement) override;
  void stop() override;

  // The port actually bound (differs from the config only when it was 0).
  std::uint16_t port() const;

  BridgeIngestStats stats() const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace voltiq
