// Minimal host-side stand-in for the Arduino/ESP32 API: just enough to run the
// REAL firmware/wokwi/voltiq_wokwi/voltiq_wokwi.ino unmodified on Linux.
// The two potentiometers are read from a text file ("<voltage_adc> <current_adc>",
// 0..4095) so a test can turn them. It is NOT a Wokwi or ESP32 emulation.
#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>

struct String {
  std::string s;
  String() {}
  String(const char* c) : s(c) {}
  String(float v, int d) { char b[48]; snprintf(b, sizeof b, "%.*f", d, (double)v); s = b; }
  String(double v, int d) { char b[48]; snprintf(b, sizeof b, "%.*f", d, v); s = b; }
  unsigned length() const { return (unsigned)s.size(); }
  char operator[](unsigned i) const { return s[i]; }
  String& operator+=(char c) { s += c; return *this; }
  String operator+(const char* c) const { String r; r.s = s + c; return r; }
};

unsigned long millis();
void delay(unsigned long ms);
int analogRead(int pin);
inline void analogReadResolution(int) {}

struct SerialT {
  void begin(long) {}
  void println(const char* t) { puts(t); fflush(stdout); }
};
extern SerialT Serial;
