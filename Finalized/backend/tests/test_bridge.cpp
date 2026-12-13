// Tests for the Wokwi path: flat JSON parsing, Telnet/line handling, and the
// bridge ingest source driven by a real TCP client.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "voltiq/bridge_ingest_source.hpp"
#include "voltiq/device_frame.hpp"
#include "voltiq/line_splitter.hpp"
#include "voltiq/protocol.hpp"
#include "voltiq/telnet_filter.hpp"

using namespace voltiq;

namespace {

bool waitFor(const std::function<bool()>& cond, int timeoutMs) {
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
  while (std::chrono::steady_clock::now() < deadline) {
    if (cond()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  return cond();
}

const char* kGoodLine =
    "{\"seq\":42,\"uptime_ms\":42010,\"voltage_v\":231.4,\"current_a\":0.212,\"power_w\":46.6,"
    "\"energy_wh\":0.4821,\"power_factor\":0.95,\"frequency_hz\":50.0}";

std::string readingLine(double v, double i, double energy, int seq) {
  char buf[300];
  std::snprintf(buf, sizeof buf,
                "{\"type\":\"reading\",\"seq\":%d,\"uptime_ms\":%d,\"voltage_v\":%.1f,\"current_a\":%.3f,"
                "\"power_w\":%.1f,\"energy_wh\":%.4f,\"power_factor\":0.95,\"frequency_hz\":50.0}\n",
                seq, seq * 1000, v, i, v * i * 0.95, energy);
  return buf;
}

// ---- tiny TCP client -------------------------------------------------------
struct TcpClient {
  int fd = -1;
  explicit TcpClient(std::uint16_t port) {
    fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) {
      ::close(fd);
      fd = -1;
      throw std::runtime_error("connect failed");
    }
  }
  ~TcpClient() {
    if (fd >= 0) ::close(fd);
  }
  void send(const std::string& s) { ::send(fd, s.data(), s.size(), MSG_NOSIGNAL); }
  // True when the server has closed its side.
  bool serverClosed(int timeoutMs) {
    return waitFor(
        [&] {
          char b;
          const ssize_t n = ::recv(fd, &b, 1, MSG_DONTWAIT);
          return n == 0;
        },
        timeoutMs);
  }
};

struct Collector {
  std::mutex m;
  std::vector<Measurement> got;
  IMeasurementSource::MeasurementCallback cb() {
    return [this](const Measurement& x) {
      std::lock_guard<std::mutex> l(m);
      got.push_back(x);
    };
  }
  std::size_t size() {
    std::lock_guard<std::mutex> l(m);
    return got.size();
  }
  Measurement at(std::size_t i) {
    std::lock_guard<std::mutex> l(m);
    return got.at(i);
  }
};

// ---- pure parsing ----------------------------------------------------------
void testFlatJson() {
  std::string err;
  auto o = parseFlatObject(" {\"a\": 1.5, \"b\":\"x\\ny\", \"c\":true, \"d\":null, \"e\":-2e2} ", &err);
  CHECK(o.has_value());
  if (o) {
    CHECK_NEAR(o->at("a").number, 1.5, 1e-12);
    CHECK(o->at("b").string == "x\ny");
    CHECK(o->at("c").boolean);
    CHECK(o->at("d").type == JsonScalar::Type::Null);
    CHECK_NEAR(o->at("e").number, -200.0, 1e-12);
  }
  CHECK(parseFlatObject("{}").has_value());

  const char* bad[] = {"", "[]", "{", "{\"a\":}", "{\"a\":1,}", "{\"a\":1} x", "{\"a\":{\"b\":1}}",
                       "{\"a\":[1]}", "{a:1}", "{\"a\":01x}", "{\"a\":1e999}", "{\"a\":\"unterminated}",
                       "{\"a\":nan}", "{\"a\":--1}", "{\"a\" 1}", "not json at all"};
  for (const char* b : bad) CHECK(!parseFlatObject(b).has_value());

  CHECK(!parseFlatObject(std::string(kMaxFrameBytes + 1, ' ') + "{}").has_value());
}

void testDeviceSample() {
  std::string err;
  const auto s = parseDeviceLine(kGoodLine, &err);
  CHECK(s.has_value());
  if (s) {
    CHECK_NEAR(s->voltage_v, 231.4, 1e-9);
    CHECK_NEAR(s->current_a, 0.212, 1e-9);
    CHECK_NEAR(s->power_w, 46.6, 1e-9);
    CHECK_NEAR(s->energy_wh, 0.4821, 1e-9);
    CHECK_NEAR(s->power_factor, 0.95, 1e-9);
    CHECK_NEAR(s->frequency_hz, 50.0, 1e-9);
    CHECK(s->seq && *s->seq == 42);
    CHECK(s->uptime_ms && *s->uptime_ms == 42010);
  }

  // Optional fields really are optional; extra fields are ignored.
  CHECK(parseDeviceLine("{\"voltage_v\":230,\"current_a\":0.1,\"power_w\":21.8,\"energy_wh\":0,"
                        "\"power_factor\":0.95,\"frequency_hz\":50,\"fw\":\"x\"}")
            .has_value());

  // Every required field matters; wrong types are rejected.
  for (const char* key : {"voltage_v", "current_a", "power_w", "energy_wh", "power_factor", "frequency_hz"}) {
    auto o = parseFlatObject(kGoodLine);
    o->erase(key);
    CHECK(!sampleFromObject(*o, &err).has_value());
    CHECK(err.find(key) != std::string::npos);
  }
  CHECK(!parseDeviceLine("{\"voltage_v\":\"231\",\"current_a\":0.1,\"power_w\":1,\"energy_wh\":0,"
                         "\"power_factor\":1,\"frequency_hz\":50}")
             .has_value());
  CHECK(!parseDeviceLine("{\"seq\":-1,\"voltage_v\":230,\"current_a\":0.1,\"power_w\":1,\"energy_wh\":0,"
                         "\"power_factor\":1,\"frequency_hz\":50}")
             .has_value());
  CHECK(!parseDeviceLine("{\"seq\":1.5,\"voltage_v\":230,\"current_a\":0.1,\"power_w\":1,\"energy_wh\":0,"
                         "\"power_factor\":1,\"frequency_hz\":50}")
             .has_value());

  // Encode -> parse round trip keeps the values at the documented precision.
  const std::string enc = encodeBridgeReading(*s);
  CHECK(enc.rfind("{\"type\":\"reading\",\"seq\":42,\"uptime_ms\":42010,", 0) == 0);
  const auto back = parseFlatObject(enc);
  CHECK(back.has_value());
  if (back) {
    CHECK(back->at("type").string == "reading");
    const auto s2 = sampleFromObject(*back);
    CHECK(s2.has_value());
    if (s2) CHECK_NEAR(s2->energy_wh, 0.4821, 1e-9);
  }
  CHECK(encodeBridgeHello("wokwi") == "{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}");
  CHECK(encodeBridgeHello("a\"b") == "{\"type\":\"bridge_hello\",\"source\":\"ab\"}");
}

void testTelnetFilter() {
  TelnetFilter f;
  // Option negotiation is removed; payload survives.
  const char a[] = {'\xFF', '\xFB', '\x2C', 'h', 'i', '\xFF', '\xFD', '\x2C', '!'};
  CHECK(f.feed(a, sizeof a) == "hi!");

  // IAC IAC is a literal 0xFF.
  const char b[] = {'a', '\xFF', '\xFF', 'b'};
  CHECK(f.feed(b, sizeof b) == std::string("a\xFF" "b"));

  // Sub-negotiation (IAC SB ... IAC SE) is dropped, even when split across reads.
  const char c1[] = {'x', '\xFF', '\xFA', '\x2C', '\x01', '\x00'};
  const char c2[] = {'\x01', '\xC2', '\xFF', '\xF0', 'y'};
  std::string out = f.feed(c1, sizeof c1);
  out += f.feed(c2, sizeof c2);
  CHECK(out == "xy");

  // A split IAC sequence is handled.
  const char d1[] = {'p', '\xFF'};
  const char d2[] = {'\xFB'};
  const char d3[] = {'\x2C', 'q'};
  out = f.feed(d1, sizeof d1);
  out += f.feed(d2, sizeof d2);
  out += f.feed(d3, sizeof d3);
  CHECK(out == "pq");

  // Plain text is untouched.
  const std::string text = "{\"a\":1}\r\n";
  CHECK(f.feed(text.data(), text.size()) == text);
}

void testLineSplitter() {
  LineSplitter sp(32);
  std::vector<std::string> lines;
  auto on = [&](std::string_view l) { lines.emplace_back(l); };

  sp.feed("one\r\ntw", on);
  sp.feed("o\n\n\nthree", on);
  sp.feed("\r\n", on);
  CHECK(lines.size() == 3);
  if (lines.size() == 3) {
    CHECK(lines[0] == "one");
    CHECK(lines[1] == "two");
    CHECK(lines[2] == "three");
  }

  // NUL bytes (Telnet CR NUL) are removed.
  lines.clear();
  sp.feed(std::string_view("ab\r\0\ncd\n", 8), on);
  CHECK(lines.size() == 2 && lines[0] == "ab" && lines[1] == "cd");

  // Over-long line is discarded whole, never truncated; the next line is fine.
  lines.clear();
  sp.feed(std::string(100, 'x'), on);
  sp.feed("\nok\n", on);
  CHECK(lines.size() == 1 && lines[0] == "ok");
  CHECK(sp.overflows() == 1);
}

// ---- ingest source ---------------------------------------------------------
BridgeIngestConfig testCfg(double staleS = 3.0) {
  BridgeIngestConfig c;
  c.port = 0;
  c.staleAfterSeconds = staleS;
  return c;
}

void testInfoIsWokwi() {
  BridgeIngestSource src(testCfg());
  const SourceInfo i = src.info();
  CHECK(i.kind == SourceKind::Wokwi);
  CHECK(i.simulated);  // Wokwi is never "LIVE"
  CHECK(i.label.find("Wokwi") != std::string::npos);
}

void testHappyPath() {
  BridgeIngestSource src(testCfg());
  Collector got;
  src.start(got.cb());
  CHECK(src.port() != 0);
  CHECK(src.stats().state == IngestState::Idle);

  TcpClient bridge(src.port());
  CHECK(waitFor([&] { return src.stats().bridgeConnected; }, 2000));

  // Unknown message types and extra fields are ignored, not counted as errors.
  bridge.send("{\"type\":\"future_thing\",\"x\":1}\n");
  bridge.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\",\"extra\":true}\n");
  bridge.send(readingLine(231.4, 0.212, 0.4821, 1));
  bridge.send(readingLine(232.0, 0.250, 0.5000, 2));
  CHECK(waitFor([&] { return got.size() == 2; }, 2000));

  if (got.size() == 2) {
    const Measurement a = got.at(0);
    CHECK_NEAR(a.voltage, 231.4, 1e-9);
    CHECK_NEAR(a.current, 0.212, 1e-9);
    CHECK_NEAR(a.energy, 0.4821, 1e-9);  // device value passed through, not re-integrated
    CHECK(a.simulated);                  // never real hardware
    CHECK(a.timestampMs > 1700000000000LL);  // stamped on receipt
    CHECK(validate(a));
    CHECK_NEAR(got.at(1).energy, 0.5, 1e-9);
  }
  const auto st = src.stats();
  CHECK(st.state == IngestState::Live);
  CHECK(st.accepted == 2);
  CHECK(st.dropped == 0);
  CHECK(st.msSinceLastFrame >= 0);
  src.stop();
  src.stop();  // idempotent
}

void testPartialWritesAndBurst() {
  BridgeIngestSource src(testCfg());
  Collector got;
  src.start(got.cb());
  TcpClient bridge(src.port());
  bridge.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");

  // One frame split mid-token across two sends, then a burst of 50 in one send.
  const std::string one = readingLine(230.0, 0.1, 0.1, 1);
  bridge.send(one.substr(0, 40));
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  bridge.send(one.substr(40));
  std::string burst;
  for (int i = 0; i < 50; ++i) burst += readingLine(230.0 + i * 0.1, 0.1, 0.1 + i, i + 2);
  bridge.send(burst);
  CHECK(waitFor([&] { return got.size() == 51; }, 3000));
  src.stop();
}

void testRejectsBadFrames() {
  BridgeIngestSource src(testCfg());
  Collector got;
  src.start(got.cb());
  TcpClient bridge(src.port());

  // A reading before hello is not trusted.
  bridge.send(readingLine(231.4, 0.2, 0.1, 1));
  CHECK(waitFor([&] { return src.stats().dropped == 1; }, 2000));
  CHECK(got.size() == 0);

  bridge.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");
  bridge.send("garbage not json\n");                                   // 2
  bridge.send("{\"type\":\"reading\",\"voltage_v\":231.4}\n");         // 3 missing fields
  bridge.send(readingLine(400.0, 0.2, 0.1, 2));                        // 4 voltage out of range
  bridge.send(readingLine(231.0, 11.0, 0.1, 3));                       // 5 current out of range
  bridge.send("{\"type\":\"reading\",\"voltage_v\":231.4,\"current_a\":0.2,\"power_w\":1,"
              "\"energy_wh\":-1,\"power_factor\":0.95,\"frequency_hz\":50}\n");  // 6 negative energy
  bridge.send("{\"type\":\"reading\",\"voltage_v\":231.4,\"current_a\":0.2,\"power_w\":1,"
              "\"energy_wh\":1,\"power_factor\":1.5,\"frequency_hz\":50}\n");    // 7 PF out of range
  bridge.send("{\"type\":\"reading\",\"voltage_v\":231.4,\"current_a\":0.2,\"power_w\":1,"
              "\"energy_wh\":1,\"power_factor\":0.9,\"frequency_hz\":5}\n");     // 8 frequency
  CHECK(waitFor([&] { return src.stats().dropped == 8; }, 2000));
  CHECK(got.size() == 0);

  // The stream recovers: a good frame after the bad ones is accepted.
  bridge.send(readingLine(231.4, 0.2, 0.1, 9));
  CHECK(waitFor([&] { return got.size() == 1; }, 2000));

  // An over-long line is dropped as one frame and does not poison the next.
  bridge.send(std::string(5000, 'z') + "\n");
  bridge.send(readingLine(232.0, 0.2, 0.2, 10));
  CHECK(waitFor([&] { return got.size() == 2; }, 2000));
  CHECK(src.stats().dropped == 9);
  src.stop();
}

void testRejectsUnsupportedSource() {
  BridgeIngestSource src(testCfg());
  Collector got;
  src.start(got.cb());

  // A bridge may NOT claim to be real hardware: nothing could then turn the
  // app's banner to LIVE by lying.
  for (const char* claim : {"pzem", "demo", ""}) {
    TcpClient bridge(src.port());
    bridge.send(std::string("{\"type\":\"bridge_hello\",\"source\":\"") + claim + "\"}\n");
    CHECK(bridge.serverClosed(2000));
  }
  TcpClient noSource(src.port());
  noSource.send("{\"type\":\"bridge_hello\"}\n");
  CHECK(noSource.serverClosed(2000));
  CHECK(got.size() == 0);
  src.stop();
}

void testStaleAndNoFallback() {
  BridgeIngestSource src(testCfg(0.5));
  Collector got;
  src.start(got.cb());
  TcpClient bridge(src.port());
  bridge.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");
  bridge.send(readingLine(231.4, 0.2, 0.1, 1));
  CHECK(waitFor([&] { return src.stats().state == IngestState::Live; }, 2000));

  // Connected but silent: becomes stale and emits NOTHING (no demo fallback).
  CHECK(waitFor([&] { return src.stats().state == IngestState::Stale; }, 3000));
  const std::size_t n = got.size();
  std::this_thread::sleep_for(std::chrono::milliseconds(700));
  CHECK(got.size() == n);
  CHECK(src.stats().bridgeConnected);

  // Data resumes: back to live.
  bridge.send(readingLine(231.4, 0.2, 0.2, 2));
  CHECK(waitFor([&] { return src.stats().state == IngestState::Live; }, 2000));
  CHECK(got.size() == n + 1);
  src.stop();
}

void testDisconnectAndReplace() {
  BridgeIngestSource src(testCfg());
  Collector got;
  src.start(got.cb());

  {
    TcpClient first(src.port());
    first.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");
    first.send(readingLine(231.4, 0.2, 0.1, 1));
    CHECK(waitFor([&] { return got.size() == 1; }, 2000));

    // A new bridge replaces the old connection (no stuck half-open sockets).
    TcpClient second(src.port());
    CHECK(first.serverClosed(2000));
    second.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");
    second.send(readingLine(231.5, 0.2, 0.3, 1));
    CHECK(waitFor([&] { return got.size() == 2; }, 2000));
  }
  // Bridge gone: not connected, state back to idle, nothing invented.
  CHECK(waitFor([&] { return !src.stats().bridgeConnected; }, 2000));
  CHECK(waitFor([&] { return src.stats().state == IngestState::Idle; }, 2000));
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  CHECK(got.size() == 2);

  // And a fresh bridge can connect again.
  TcpClient third(src.port());
  third.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");
  third.send(readingLine(231.6, 0.2, 0.4, 1));
  CHECK(waitFor([&] { return got.size() == 3; }, 2000));
  src.stop();
}

void testPortInUseAndMisuse() {
  BridgeIngestSource first(testCfg());
  Collector got;
  first.start(got.cb());

  BridgeIngestConfig clash;
  clash.port = first.port();
  BridgeIngestSource second(clash);
  bool threw = false;
  try {
    second.start([](const Measurement&) {});
  } catch (const std::runtime_error& e) {
    threw = std::string(e.what()).find("already in use") != std::string::npos;
  }
  CHECK(threw);

  bool doubleStart = false;
  try {
    first.start([](const Measurement&) {});
  } catch (const std::logic_error&) {
    doubleStart = true;
  }
  CHECK(doubleStart);

  BridgeIngestConfig badAddr;
  badAddr.bindAddress = "not-an-ip";
  BridgeIngestSource third(badAddr);
  threw = false;
  try {
    third.start([](const Measurement&) {});
  } catch (const std::runtime_error&) {
    threw = true;
  }
  CHECK(threw);

  BridgeIngestConfig badStale;
  badStale.staleAfterSeconds = 0.0;
  threw = false;
  try {
    BridgeIngestSource s(badStale);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  CHECK(threw);
  first.stop();
}

void testCallbackThrowDoesNotKillSource() {
  BridgeIngestSource src(testCfg());
  std::atomic<int> calls{0};
  src.start([&](const Measurement&) {
    ++calls;
    throw std::runtime_error("boom");
  });
  TcpClient bridge(src.port());
  bridge.send("{\"type\":\"bridge_hello\",\"source\":\"wokwi\"}\n");
  bridge.send(readingLine(231.4, 0.2, 0.1, 1));
  bridge.send(readingLine(231.4, 0.2, 0.2, 2));
  CHECK(waitFor([&] { return calls == 2; }, 2000));
  src.stop();
}

}  // namespace

int main() {
  testFlatJson();
  testDeviceSample();
  testTelnetFilter();
  testLineSplitter();
  testInfoIsWokwi();
  testHappyPath();
  testPartialWritesAndBurst();
  testRejectsBadFrames();
  testRejectsUnsupportedSource();
  testStaleAndNoFallback();
  testDisconnectAndReplace();
  testPortInUseAndMisuse();
  testCallbackThrowDoesNotKillSource();
  return finish("bridge");
}
