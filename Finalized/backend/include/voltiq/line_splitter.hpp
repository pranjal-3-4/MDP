#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace voltiq {

// Turns a byte stream into lines. Terminator is '\n'; a trailing '\r' and any
// NUL bytes (Telnet encodes a bare CR as CR NUL) are removed. A line longer
// than `maxLine` is discarded in full (not truncated) and counted, so a
// runaway sender can't grow memory and a cut-off frame is never parsed.
class LineSplitter {
 public:
  explicit LineSplitter(std::size_t maxLine = 1024) : maxLine_(maxLine) {}

  // Calls onLine(std::string_view) once per complete line. Empty lines are skipped.
  template <typename OnLine>
  void feed(std::string_view data, OnLine&& onLine) {
    for (const char ch : data) {
      if (ch == '\n') {
        if (discarding_) {
          discarding_ = false;
        } else {
          while (!buf_.empty() && buf_.back() == '\r') buf_.pop_back();
          if (!buf_.empty()) onLine(std::string_view(buf_));
        }
        buf_.clear();
      } else if (ch == '\0') {
        continue;
      } else if (!discarding_) {
        if (buf_.size() >= maxLine_) {
          discarding_ = true;
          ++overflows_;
          buf_.clear();
        } else {
          buf_.push_back(ch);
        }
      }
    }
  }

  std::uint64_t overflows() const { return overflows_; }
  void reset() {
    buf_.clear();
    discarding_ = false;
  }

 private:
  std::size_t maxLine_;
  std::string buf_;
  bool discarding_ = false;
  std::uint64_t overflows_ = 0;
};

}  // namespace voltiq
