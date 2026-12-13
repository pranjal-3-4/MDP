#pragma once

#include <string>

#include "voltiq/measurement.hpp"
#include "voltiq/source.hpp"

namespace voltiq {

// Wire name of a source kind: "demo", "wokwi" or "pzem".
const char* sourceKindName(SourceKind kind);

// Serialises a reading to the JSON text frame sent over the WebSocket:
//
//   {"voltage":231.4,"current":0.212,"power":46.6,"energy":0.4821,
//    "powerFactor":0.95,"frequency":50.02,"simulated":true,
//    "timestampMs":1760250000123,
//    "source":{"kind":"wokwi","label":"Wokwi ESP32 (simulated)"}}
//
// Units: V, A, W, Wh, ratio, Hz, bool, Unix epoch ms.
//
// Every frame says where it came from. The first eight fields are exactly the
// original flat frame, so older clients keep working; `source` is additive.
// `simulated` is true unless BOTH the measurement and the source say it is
// real hardware, so a mislabelled source can never produce a "LIVE" frame.
// The caller should validate() the measurement first; this function does not.
std::string toJson(const Measurement& m, const SourceInfo& src);

}  // namespace voltiq
