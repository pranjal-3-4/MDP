#include "voltiq/device_frame.hpp"

#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace voltiq {

namespace {

struct Cursor {
  std::string_view s;
  std::size_t i = 0;

  bool eof() const { return i >= s.size(); }
  char peek() const { return s[i]; }
  void skipWs() {
    while (!eof() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
  }
};

bool setError(std::string* error, const char* msg) {
  if (error) *error = msg;
  return false;
}

bool parseString(Cursor& c, std::string& out, std::string* error) {
  if (c.eof() || c.peek() != '"') return setError(error, "expected string");
  ++c.i;
  out.clear();
  while (!c.eof()) {
    const char ch = c.s[c.i++];
    if (ch == '"') return true;
    if (static_cast<unsigned char>(ch) < 0x20) return setError(error, "control character in string");
    if (ch != '\\') {
      out.push_back(ch);
      continue;
    }
    if (c.eof()) break;
    const char esc = c.s[c.i++];
    switch (esc) {
      case '"': out.push_back('"'); break;
      case '\\': out.push_back('\\'); break;
      case '/': out.push_back('/'); break;
      case 'b': out.push_back('\b'); break;
      case 'f': out.push_back('\f'); break;
      case 'n': out.push_back('\n'); break;
      case 'r': out.push_back('\r'); break;
      case 't': out.push_back('\t'); break;
      case 'u': {
        // Validate 4 hex digits; non-ASCII text is not needed by this protocol.
        if (c.i + 4 > c.s.size()) return setError(error, "bad \\u escape");
        for (int k = 0; k < 4; ++k) {
          if (!std::isxdigit(static_cast<unsigned char>(c.s[c.i + static_cast<std::size_t>(k)]))) {
            return setError(error, "bad \\u escape");
          }
        }
        c.i += 4;
        out.push_back('?');
        break;
      }
      default: return setError(error, "bad escape in string");
    }
  }
  return setError(error, "unterminated string");
}

bool parseNumber(Cursor& c, double& out, std::string* error) {
  const std::size_t start = c.i;
  auto digits = [&]() {
    const std::size_t from = c.i;
    while (!c.eof() && c.peek() >= '0' && c.peek() <= '9') ++c.i;
    return c.i - from;
  };
  if (!c.eof() && c.peek() == '-') ++c.i;
  if (digits() == 0) return setError(error, "bad number");
  if (!c.eof() && c.peek() == '.') {
    ++c.i;
    if (digits() == 0) return setError(error, "bad number");
  }
  if (!c.eof() && (c.peek() == 'e' || c.peek() == 'E')) {
    ++c.i;
    if (!c.eof() && (c.peek() == '+' || c.peek() == '-')) ++c.i;
    if (digits() == 0) return setError(error, "bad number");
  }
  const std::string token(c.s.substr(start, c.i - start));
  errno = 0;
  char* end = nullptr;
  const double v = std::strtod(token.c_str(), &end);
  if (end != token.c_str() + token.size() || !std::isfinite(v)) {
    return setError(error, "number out of range");
  }
  out = v;
  return true;
}

bool matchWord(Cursor& c, std::string_view word) {
  if (c.s.substr(c.i, word.size()) != word) return false;
  c.i += word.size();
  return true;
}

bool parseValue(Cursor& c, JsonScalar& out, std::string* error) {
  if (c.eof()) return setError(error, "missing value");
  const char ch = c.peek();
  if (ch == '"') {
    out.type = JsonScalar::Type::String;
    return parseString(c, out.string, error);
  }
  if (ch == '-' || (ch >= '0' && ch <= '9')) {
    out.type = JsonScalar::Type::Number;
    return parseNumber(c, out.number, error);
  }
  if (matchWord(c, "true")) {
    out.type = JsonScalar::Type::Bool;
    out.boolean = true;
    return true;
  }
  if (matchWord(c, "false")) {
    out.type = JsonScalar::Type::Bool;
    out.boolean = false;
    return true;
  }
  if (matchWord(c, "null")) {
    out.type = JsonScalar::Type::Null;
    return true;
  }
  if (ch == '{' || ch == '[') return setError(error, "nested values are not allowed");
  return setError(error, "bad value");
}

const JsonScalar* find(const FlatObject& o, const char* key) {
  const auto it = o.find(key);
  return it == o.end() ? nullptr : &it->second;
}

bool requireNumber(const FlatObject& o, const char* key, double& out, std::string* error) {
  const JsonScalar* v = find(o, key);
  if (!v || v->type != JsonScalar::Type::Number) {
    if (error) *error = std::string("\"") + key + "\" missing or not a number";
    return false;
  }
  out = v->number;
  return true;
}

bool optionalUnsigned(const FlatObject& o, const char* key, std::optional<std::uint64_t>& out,
                      std::string* error) {
  const JsonScalar* v = find(o, key);
  if (!v) return true;
  if (v->type != JsonScalar::Type::Number || v->number < 0.0 || v->number > 9007199254740992.0 ||
      v->number != std::floor(v->number)) {
    if (error) *error = std::string("\"") + key + "\" must be a non-negative integer";
    return false;
  }
  out = static_cast<std::uint64_t>(v->number);
  return true;
}

}  // namespace

std::optional<FlatObject> parseFlatObject(std::string_view text, std::string* error) {
  if (text.size() > kMaxFrameBytes) {
    setError(error, "frame too long");
    return std::nullopt;
  }
  Cursor c{text};
  c.skipWs();
  if (c.eof() || c.peek() != '{') {
    setError(error, "not a JSON object");
    return std::nullopt;
  }
  ++c.i;

  FlatObject obj;
  c.skipWs();
  if (!c.eof() && c.peek() == '}') {
    ++c.i;
  } else {
    for (;;) {
      c.skipWs();
      std::string key;
      if (!parseString(c, key, error)) return std::nullopt;
      c.skipWs();
      if (c.eof() || c.peek() != ':') {
        setError(error, "expected ':'");
        return std::nullopt;
      }
      ++c.i;
      c.skipWs();
      JsonScalar value;
      if (!parseValue(c, value, error)) return std::nullopt;
      obj[std::move(key)] = std::move(value);
      c.skipWs();
      if (c.eof()) {
        setError(error, "unterminated object");
        return std::nullopt;
      }
      if (c.peek() == ',') {
        ++c.i;
        continue;
      }
      if (c.peek() == '}') {
        ++c.i;
        break;
      }
      setError(error, "expected ',' or '}'");
      return std::nullopt;
    }
  }
  c.skipWs();
  if (!c.eof()) {
    setError(error, "trailing characters after object");
    return std::nullopt;
  }
  return obj;
}

std::optional<DeviceSample> sampleFromObject(const FlatObject& obj, std::string* error) {
  DeviceSample s;
  if (!requireNumber(obj, "voltage_v", s.voltage_v, error) ||
      !requireNumber(obj, "current_a", s.current_a, error) ||
      !requireNumber(obj, "power_w", s.power_w, error) ||
      !requireNumber(obj, "energy_wh", s.energy_wh, error) ||
      !requireNumber(obj, "power_factor", s.power_factor, error) ||
      !requireNumber(obj, "frequency_hz", s.frequency_hz, error) ||
      !optionalUnsigned(obj, "seq", s.seq, error) ||
      !optionalUnsigned(obj, "uptime_ms", s.uptime_ms, error)) {
    return std::nullopt;
  }
  return s;
}

std::optional<DeviceSample> parseDeviceLine(std::string_view line, std::string* error) {
  const auto obj = parseFlatObject(line, error);
  if (!obj) return std::nullopt;
  return sampleFromObject(*obj, error);
}

std::string encodeBridgeHello(std::string_view source) {
  std::string out = "{\"type\":\"bridge_hello\",\"source\":\"";
  for (const char ch : source) {
    // Source names are fixed identifiers; strip anything that would need escaping.
    if (ch != '"' && ch != '\\' && static_cast<unsigned char>(ch) >= 0x20) out.push_back(ch);
  }
  out += "\"}";
  return out;
}

std::string encodeBridgeReading(const DeviceSample& s) {
  char buf[400];
  int n = std::snprintf(buf, sizeof buf, "{\"type\":\"reading\"");
  auto add = [&](const char* fmt, auto... args) {
    if (n < 0 || static_cast<std::size_t>(n) >= sizeof buf) return;
    n += std::snprintf(buf + n, sizeof buf - static_cast<std::size_t>(n), fmt, args...);
  };
  if (s.seq) add(",\"seq\":%llu", static_cast<unsigned long long>(*s.seq));
  if (s.uptime_ms) add(",\"uptime_ms\":%llu", static_cast<unsigned long long>(*s.uptime_ms));
  add(",\"voltage_v\":%.1f,\"current_a\":%.3f,\"power_w\":%.1f,\"energy_wh\":%.4f", s.voltage_v,
      s.current_a, s.power_w, s.energy_wh);
  add(",\"power_factor\":%.2f,\"frequency_hz\":%.2f}", s.power_factor, s.frequency_hz);
  if (n < 0 || static_cast<std::size_t>(n) >= sizeof buf) return "{}";
  return std::string(buf, static_cast<std::size_t>(n));
}

}  // namespace voltiq
