#pragma once

#include <chrono>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

namespace voltiq::log {

enum class Level { Info, Warn, Error };

// Thread-safe, timestamped logging to stderr.
inline void write(Level level, const std::string& msg) {
  static std::mutex mutex;

  using Clock = std::chrono::system_clock;
  const auto now = Clock::now();
  const std::time_t secs = Clock::to_time_t(now);
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      now.time_since_epoch())
                      .count() %
                  1000;

  std::tm tm{};
  localtime_r(&secs, &tm);
  char stamp[16];
  std::strftime(stamp, sizeof stamp, "%H:%M:%S", &tm);

  const char* tag = level == Level::Info ? "INFO " : level == Level::Warn ? "WARN " : "ERROR";

  std::lock_guard<std::mutex> lock(mutex);
  std::fprintf(stderr, "%s.%03d [%s] %s\n", stamp, static_cast<int>(ms), tag, msg.c_str());
}

inline void info(const std::string& msg) { write(Level::Info, msg); }
inline void warn(const std::string& msg) { write(Level::Warn, msg); }
inline void error(const std::string& msg) { write(Level::Error, msg); }

}  // namespace voltiq::log
