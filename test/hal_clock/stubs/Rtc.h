#pragma once
#include <cstdint>
class Rtc {
 public:
  struct DateTime {
    uint16_t year = 2026;
    uint8_t month = 10, day = 31, hour = 16, minute = 30, second = 45, weekday = 6;
  };
  static inline bool available = true;
  static inline bool readable = true;
  static inline int reads = 0;
  static DateTime current;
  bool begin() { return available; }
  bool now(DateTime& out) {
    ++reads;
    out = current;
    return readable;
  }
  bool set(const DateTime&) { return true; }
};
inline Rtc::DateTime Rtc::current{};
