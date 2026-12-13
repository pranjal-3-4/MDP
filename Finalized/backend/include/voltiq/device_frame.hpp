#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace voltiq {

// ---------------------------------------------------------------------------
// Minimal strict parser for FLAT JSON objects (no nesting, no arrays).
//
// The firmware, the bridge and the backend ingest port all exchange flat
// objects whose values are numbers, strings, booleans or null. A tiny parser
// with tests is easier to trust than a new dependency, and keeps the backend
// buildable from Boost alone.
// ---------------------------------------------------------------------------
struct JsonScalar {
  enum class Type { Number, String, Bool, Null };
  Type type = Type::Null;
  double number = 0.0;
  std::string string;
  bool boolean = false;
};

using FlatObject = std::map<std::string, JsonScalar>;

// Lines longer than this are rejected outright (a real frame is ~170 bytes).
inline constexpr std::size_t kMaxFrameBytes = 1024;

// Returns nullopt (and fills `error` if given) on anything that is not exactly
// one flat JSON object: bad syntax, nesting, non-finite numbers, trailing junk.
std::optional<FlatObject> parseFlatObject(std::string_view text, std::string* error = nullptr);

// ---------------------------------------------------------------------------
// Device sample: the fields of architecture.md section 5.1, as printed by the
// firmware (hop A) and forwarded by the bridge (hop B).
//
//   {"seq":42,"uptime_ms":42010,"voltage_v":231.4,"current_a":0.212,
//    "power_w":46.6,"energy_wh":0.4821,"power_factor":0.95,"frequency_hz":50.0}
// ---------------------------------------------------------------------------
struct DeviceSample {
  double voltage_v = 0.0;
  double current_a = 0.0;
  double power_w = 0.0;
  double energy_wh = 0.0;  // device-cumulative; the backend never re-integrates it
  double power_factor = 0.0;
  double frequency_hz = 0.0;
  std::optional<std::uint64_t> seq;
  std::optional<std::uint64_t> uptime_ms;
};

// All six measurement fields are required and must be finite numbers; seq and
// uptime_ms are optional but must be non-negative integers when present.
// Range checks are NOT done here: that is validate() in measurement.hpp.
std::optional<DeviceSample> sampleFromObject(const FlatObject& obj, std::string* error = nullptr);

// Convenience: parseFlatObject + sampleFromObject.
std::optional<DeviceSample> parseDeviceLine(std::string_view line, std::string* error = nullptr);

// Bridge -> backend messages (one JSON object per line, NDJSON).
//   {"type":"bridge_hello","source":"wokwi"}
//   {"type":"reading","seq":42,...same fields as the device line...}
std::string encodeBridgeHello(std::string_view source);
std::string encodeBridgeReading(const DeviceSample& s);

}  // namespace voltiq
