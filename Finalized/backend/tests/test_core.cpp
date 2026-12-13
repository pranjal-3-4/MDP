#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <string>
#include <vector>

#include "check.hpp"
#include "voltiq/energy_accumulator.hpp"
#include "voltiq/measurement.hpp"
#include "voltiq/protocol.hpp"
#include "voltiq/simulated_source.hpp"
#include "voltiq/simulation_model.hpp"

using namespace voltiq;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

static Measurement goodMeasurement() {
  Measurement m;
  m.voltage = 231.4;
  m.current = 0.212;
  m.power = 46.6;
  m.energy = 0.4821;
  m.powerFactor = 0.95;
  m.frequency = 50.02;
  m.simulated = true;
  m.timestampMs = 1760250000123LL;
  return m;
}

static void testEnergyAccumulator() {
  const auto t0 = Clock::time_point{} + std::chrono::hours(1);

  // 100 W held for one hour = 100 Wh, regardless of how it is sliced.
  {
    EnergyAccumulator acc;
    // 0.5 s steps stay under the outage limit.
    for (int i = 0; i <= 7200; ++i) acc.update(100.0, t0 + milliseconds(500 * i));
    CHECK_NEAR(acc.totalWh(), 100.0, 1e-6);
  }

  // Irregular sample spacing still gives the right answer.
  {
    EnergyAccumulator acc;
    auto t = t0;
    int step = 100;
    for (int i = 0; i < 3000; ++i) {
      acc.update(60.0, t);
      t += milliseconds(step);
      step = step == 100 ? 130 : 100;
    }
    const double elapsedS = std::chrono::duration<double>(t - t0).count();
    // Last sample was at t - last step; allow for that.
    CHECK_NEAR(acc.totalWh(), 60.0 * elapsedS / 3600.0, 60.0 * 0.2 / 3600.0);
  }

  // A linear ramp 0 -> 200 W over 1 s integrates exactly to 100 W*s (trapezoid).
  {
    EnergyAccumulator acc;
    acc.update(0.0, t0);
    acc.update(200.0, t0 + milliseconds(1000));
    CHECK_NEAR(acc.totalWh(), 100.0 / 3600.0, 1e-12);
  }

  // First sample only sets the baseline.
  {
    EnergyAccumulator acc(5.0);
    acc.update(100.0, t0);
    CHECK_NEAR(acc.totalWh(), 5.0, 1e-12);
  }

  // A long gap is an outage and is not integrated.
  {
    EnergyAccumulator acc(0.0, 2.0);
    acc.update(100.0, t0);
    acc.update(100.0, t0 + std::chrono::seconds(60));
    CHECK_NEAR(acc.totalWh(), 0.0, 1e-12);
    acc.update(100.0, t0 + std::chrono::seconds(61));
    CHECK_NEAR(acc.totalWh(), 100.0 / 3600.0, 1e-12);
  }

  // Bad samples are ignored.
  {
    EnergyAccumulator acc;
    acc.update(100.0, t0);
    acc.update(std::nan(""), t0 + milliseconds(500));
    acc.update(-5.0, t0 + milliseconds(600));
    acc.update(100.0, t0 + milliseconds(1000));
    CHECK_NEAR(acc.totalWh(), 100.0 * 1.0 / 3600.0, 1e-12);
  }

  // Time going backwards never subtracts energy.
  {
    EnergyAccumulator acc;
    acc.update(100.0, t0 + milliseconds(1000));
    acc.update(100.0, t0);
    CHECK(acc.totalWh() >= 0.0);
  }
}

static void testValidate() {
  std::string why;
  CHECK(validate(goodMeasurement(), &why));

  auto bad = [&](auto mutate) {
    Measurement m = goodMeasurement();
    mutate(m);
    return !validate(m);
  };
  CHECK(bad([](Measurement& m) { m.voltage = std::nan(""); }));
  CHECK(bad([](Measurement& m) { m.voltage = 400.0; }));
  CHECK(bad([](Measurement& m) { m.voltage = -1.0; }));
  CHECK(bad([](Measurement& m) { m.current = 11.0; }));
  CHECK(bad([](Measurement& m) { m.power = 5000.0; }));
  CHECK(bad([](Measurement& m) { m.energy = -0.1; }));
  CHECK(bad([](Measurement& m) { m.powerFactor = 1.2; }));
  CHECK(bad([](Measurement& m) { m.frequency = 10.0; }));
  CHECK(bad([](Measurement& m) { m.timestampMs = 0; }));
  CHECK(bad([](Measurement& m) { m.current = INFINITY; }));

  Measurement m = goodMeasurement();
  m.voltage = 999.0;
  CHECK(!validate(m, &why));
  CHECK(!why.empty());
}

static void testJson() {
  const SourceInfo demo{SourceKind::Demo, true, "Demo generator"};
  const SourceInfo wokwi{SourceKind::Wokwi, true, "Wokwi ESP32 (simulated)"};
  const SourceInfo pzem{SourceKind::Pzem, false, "PZEM-004T"};

  // Exact frame: the first eight fields are the original flat frame, the
  // trailing "source" object is additive.
  const std::string json = toJson(goodMeasurement(), demo);
  const std::string expected =
      "{\"voltage\":231.4,\"current\":0.212,\"power\":46.6,\"energy\":0.4821,"
      "\"powerFactor\":0.95,\"frequency\":50.02,\"simulated\":true,"
      "\"timestampMs\":1760250000123,"
      "\"source\":{\"kind\":\"demo\",\"label\":\"Demo generator\"}}";
  CHECK(json == expected);

  // Wokwi frames are labelled as such and are still "simulated".
  const std::string w = toJson(goodMeasurement(), wokwi);
  CHECK(w.find("\"source\":{\"kind\":\"wokwi\",\"label\":\"Wokwi ESP32 (simulated)\"}") != std::string::npos);
  CHECK(w.find("\"simulated\":true") != std::string::npos);

  // "simulated":false needs BOTH the measurement and the source to say real.
  Measurement real = goodMeasurement();
  real.simulated = false;
  CHECK(toJson(real, pzem).find("\"simulated\":false") != std::string::npos);
  CHECK(toJson(real, pzem).find("\"kind\":\"pzem\"") != std::string::npos);
  CHECK(toJson(real, wokwi).find("\"simulated\":true") != std::string::npos);
  Measurement sim = goodMeasurement();
  CHECK(toJson(sim, pzem).find("\"simulated\":true") != std::string::npos);

  // Labels are escaped, so they can never break the frame.
  const SourceInfo odd{SourceKind::Demo, true, "a\"b\\c"};
  CHECK(toJson(goodMeasurement(), odd).find("\"label\":\"a\\\"b\\\\c\"") != std::string::npos);

  CHECK(std::string(sourceKindName(SourceKind::Demo)) == "demo");
  CHECK(std::string(sourceKindName(SourceKind::Wokwi)) == "wokwi");
  CHECK(std::string(sourceKindName(SourceKind::Pzem)) == "pzem");
}

static const SourceInfo kDemoInfo{SourceKind::Demo, true, "Demo generator"};

static void testModel() {
  SimulationConfig cfg;
  cfg.seed = 42;

  // Run 5 simulated minutes at 10 Hz with synthetic time.
  SimulationModel model(cfg);
  const auto t0 = Clock::time_point{} + std::chrono::hours(1);
  double prevEnergy = -1.0;
  double refWh = 0.0;      // independent rectangle integration of reported power
  double prevPower = 0.0;
  bool first = true;
  double vMin = 1e9, vMax = -1e9, iMin = 1e9, iMax = -1e9;
  bool allValid = true;
  bool powerConsistent = true;

  for (int i = 0; i < 3000; ++i) {
    const Measurement m = model.sample(t0 + milliseconds(100 * i), 1700000000000LL + 100LL * i);
    allValid = allValid && validate(m);
    vMin = std::min(vMin, m.voltage);
    vMax = std::max(vMax, m.voltage);
    iMin = std::min(iMin, m.current);
    iMax = std::max(iMax, m.current);
    // power = V x I x PF, up to rounding of power to 0.1 W
    powerConsistent = powerConsistent && std::fabs(m.power - m.voltage * m.current * m.powerFactor) <= 0.06;
    CHECK(m.simulated);
    CHECK(m.energy >= prevEnergy);
    prevEnergy = m.energy;
    if (!first) refWh += 0.5 * (prevPower + m.power) * 0.1 / 3600.0;
    prevPower = m.power;
    first = false;
  }
  CHECK(allValid);
  CHECK(powerConsistent);
  CHECK(vMin >= 180.0 && vMax <= 260.0);
  CHECK(iMin >= 0.0 && iMax <= 0.5);
  CHECK(vMax - vMin > 1.0);   // it actually moves
  CHECK(iMax - iMin > 0.05);
  CHECK(prevEnergy > 0.0);
  CHECK_NEAR(prevEnergy, refWh, 1e-9);

  // Same seed + same timeline = identical output.
  SimulationModel a(cfg), b(cfg);
  bool identical = true;
  for (int i = 0; i < 200; ++i) {
    const auto t = t0 + milliseconds(100 * i);
    identical = identical && toJson(a.sample(t, 1700000000000LL + i), kDemoInfo) ==
                             toJson(b.sample(t, 1700000000000LL + i), kDemoInfo);
  }
  CHECK(identical);

  // Initial energy is honoured.
  SimulationConfig withStart = cfg;
  withStart.initialEnergyWh = 12.5;
  SimulationModel c(withStart);
  CHECK(c.sample(t0, 1700000000000LL).energy >= 12.5);
}

static void testSimulatedSource() {
  // Bad rate is rejected.
  bool threw = false;
  try {
    SimulatedSourceConfig bad;
    bad.rateHz = 0.0;
    SimulatedSource s(bad);
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  CHECK(threw);

  SimulatedSourceConfig cfg;
  cfg.rateHz = 10.0;
  cfg.model.seed = 7;
  SimulatedSource source(cfg);
  CHECK(source.info().simulated);

  std::mutex mutex;
  std::vector<Measurement> got;
  source.start([&](const Measurement& m) {
    std::lock_guard<std::mutex> lock(mutex);
    got.push_back(m);
  });

  bool doubleStartThrew = false;
  try {
    source.start([](const Measurement&) {});
  } catch (const std::logic_error&) {
    doubleStartThrew = true;
  }
  CHECK(doubleStartThrew);

  std::this_thread::sleep_for(std::chrono::milliseconds(1550));
  source.stop();
  source.stop();  // idempotent

  std::lock_guard<std::mutex> lock(mutex);
  // ~16 samples expected at 10 Hz in 1.55 s. Allow scheduling slack.
  CHECK(got.size() >= 13 && got.size() <= 18);
  bool ordered = true;
  for (std::size_t i = 1; i < got.size(); ++i) {
    ordered = ordered && got[i].timestampMs >= got[i - 1].timestampMs && got[i].energy >= got[i - 1].energy;
  }
  CHECK(ordered);
  if (got.size() >= 2) {
    const double spanS = double(got.back().timestampMs - got.front().timestampMs) / 1000.0;
    const double rate = double(got.size() - 1) / spanS;
    CHECK(rate > 8.5 && rate < 11.5);
  }

  // A throwing callback must not kill the source thread.
  SimulatedSource second(cfg);
  std::atomic<int> calls{0};
  second.start([&](const Measurement&) {
    ++calls;
    throw std::runtime_error("boom");
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(400));
  second.stop();
  CHECK(calls.load() >= 2);
}

int main() {
  testEnergyAccumulator();
  testValidate();
  testJson();
  testModel();
  testSimulatedSource();
  return finish("core");
}
