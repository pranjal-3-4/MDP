// Runs the unmodified firmware sketch on the host, in real time, writing its
// UART output to stdout (pipe it into `voltiq-bridge --stdin`).
//
//   host_sim --pots-file F [--lcd-file L]
//
// F holds "<voltage_adc> <current_adc>" (0..4095); it is re-read continuously,
// so editing it turns the virtual pots. GPIO35 = voltage pot, GPIO34 = current.
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include "Arduino.h"
#include "LiquidCrystal_I2C.h"
#include "Wire.h"

namespace {
using Clock = std::chrono::steady_clock;
const Clock::time_point g_start = Clock::now();
std::string g_potsFile;
int g_voltageAdc = 2048, g_currentAdc = 1024;
Clock::time_point g_lastRead = Clock::time_point{};
volatile std::sig_atomic_t g_stop = 0;
void onSignal(int) { g_stop = 1; }

void refreshPots() {
  const auto now = Clock::now();
  if (g_potsFile.empty() || now - g_lastRead < std::chrono::milliseconds(50)) return;
  g_lastRead = now;
  std::ifstream f(g_potsFile);
  int v, c;
  if (f >> v >> c) {
    g_voltageAdc = v < 0 ? 0 : v > 4095 ? 4095 : v;
    g_currentAdc = c < 0 ? 0 : c > 4095 ? 4095 : c;
  }
}
}  // namespace

unsigned long millis() {
  return (unsigned long)std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - g_start).count();
}
void delay(unsigned long ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
int analogRead(int pin) {
  refreshPots();
  return pin == 35 ? g_voltageAdc : pin == 34 ? g_currentAdc : 0;
}
SerialT Serial;
TwoWire Wire;

#include SKETCH  // the real .ino, unmodified

int main(int argc, char** argv) {
  std::string lcdFile;
  for (int i = 1; i + 1 < argc; ++i) {
    if (!strcmp(argv[i], "--pots-file")) g_potsFile = argv[++i];
    else if (!strcmp(argv[i], "--lcd-file")) lcdFile = argv[++i];
  }
  std::signal(SIGTERM, onSignal);
  std::signal(SIGINT, onSignal);
  std::signal(SIGPIPE, SIG_IGN);

  setup();
  auto lastDump = Clock::now() - std::chrono::seconds(1);
  while (!g_stop) {
    loop();
    if (!lcdFile.empty() && Clock::now() - lastDump > std::chrono::milliseconds(300)) {
      lastDump = Clock::now();
      std::ofstream out(lcdFile, std::ios::trunc);
      for (auto& r : lcd.cell) out << std::string(r, 20) << "\n";
    }
  }
  return 0;
}
