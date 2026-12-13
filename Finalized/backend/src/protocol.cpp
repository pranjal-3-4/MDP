#include "voltiq/protocol.hpp"

#include <cstdio>

namespace voltiq {

namespace {

// Labels are fixed strings in this code base, but escape anyway so a future
// label can never break the frame.
std::string escape(const std::string& in) {
  std::string out;
  for (const char ch : in) {
    const auto u = static_cast<unsigned char>(ch);
    if (ch == '"' || ch == '\\') {
      out.push_back('\\');
      out.push_back(ch);
    } else if (u < 0x20) {
      out.push_back(' ');
    } else {
      out.push_back(ch);
    }
  }
  return out;
}

}  // namespace

const char* sourceKindName(SourceKind kind) {
  switch (kind) {
    case SourceKind::Demo: return "demo";
    case SourceKind::Wokwi: return "wokwi";
    case SourceKind::Pzem: return "pzem";
  }
  return "demo";
}

// snprintf uses the C locale's decimal point. The program never calls
// setlocale(), so the output always uses '.', as JSON requires.
std::string toJson(const Measurement& m, const SourceInfo& src) {
  const bool simulated = m.simulated || src.simulated;
  char head[320];
  const int n = std::snprintf(
      head, sizeof head,
      "{\"voltage\":%.1f,\"current\":%.3f,\"power\":%.1f,\"energy\":%.4f,"
      "\"powerFactor\":%.2f,\"frequency\":%.2f,\"simulated\":%s,"
      "\"timestampMs\":%lld",
      m.voltage, m.current, m.power, m.energy, m.powerFactor, m.frequency,
      simulated ? "true" : "false", static_cast<long long>(m.timestampMs));
  if (n < 0 || static_cast<std::size_t>(n) >= sizeof head) return "{}";

  std::string out(head, static_cast<std::size_t>(n));
  out += ",\"source\":{\"kind\":\"";
  out += sourceKindName(src.kind);
  out += "\",\"label\":\"";
  out += escape(src.label);
  out += "\"}}";
  return out;
}

}  // namespace voltiq
