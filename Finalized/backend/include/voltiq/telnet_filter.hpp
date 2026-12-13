#pragma once

#include <cstddef>
#include <string>

namespace voltiq {

// Wokwi's serial forwarding speaks RFC2217, which is Telnet underneath. Besides
// the serial bytes, the server may send Telnet control sequences
// (IAC = 0xFF, option negotiation, sub-negotiation). This filter removes them
// and returns only the serial payload. It never replies: Telnet allows a peer
// to ignore negotiation requests, and Wokwi streams data to plain TCP clients
// (its docs list PuTTY in Telnet mode and the Serial Monitor TCP mode).
//
// State is kept between calls, so sequences split across reads are handled.
class TelnetFilter {
 public:
  // Feed raw bytes, get payload bytes back.
  std::string feed(const char* data, std::size_t len) {
    std::string out;
    out.reserve(len);
    for (std::size_t i = 0; i < len; ++i) {
      const unsigned char b = static_cast<unsigned char>(data[i]);
      switch (state_) {
        case State::Data:
          if (b == kIac) state_ = State::Iac;
          else out.push_back(static_cast<char>(b));
          break;
        case State::Iac:
          if (b == kIac) {            // IAC IAC = literal 0xFF
            out.push_back(static_cast<char>(0xFF));
            state_ = State::Data;
          } else if (b >= kWill && b <= kDont) {
            state_ = State::Option;   // next byte is the option code
          } else if (b == kSb) {
            state_ = State::Sub;
          } else {
            state_ = State::Data;     // two-byte command (NOP, GA, ...)
          }
          break;
        case State::Option:
          state_ = State::Data;
          break;
        case State::Sub:
          if (b == kIac) state_ = State::SubIac;
          break;
        case State::SubIac:
          if (b == kSe) state_ = State::Data;
          else if (b == kIac) state_ = State::Sub;  // escaped 0xFF inside subneg
          else state_ = State::Sub;
          break;
      }
    }
    return out;
  }

  void reset() { state_ = State::Data; }

 private:
  enum class State { Data, Iac, Option, Sub, SubIac };
  static constexpr unsigned char kIac = 0xFF, kWill = 0xFB, kDont = 0xFE, kSb = 0xFA, kSe = 0xF0;
  State state_ = State::Data;
};

}  // namespace voltiq
