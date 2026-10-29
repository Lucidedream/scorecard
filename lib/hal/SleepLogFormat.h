#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace SleepLogFormat {
inline constexpr char HEADER[] = "event,rtc,soc_pct,mv,charging,wake_cause,reset_reason,uptime_ms,note\n";
inline constexpr size_t MAX_BYTES = 64 * 1024;
inline constexpr bool shouldRotate(size_t size) { return size > MAX_BYTES; }
inline int64_t seconds(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second) {
  if (year < 2000 || year > 2099 || month < 1 || month > 12 || hour > 23 || minute > 59 || second > 59) return -1;
  constexpr uint8_t DAYS[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = year % 4 == 0;
  if (day < 1 || day > DAYS[month - 1] + (month == 2 && leap)) return -1;
  int64_t days = 0;
  for (uint16_t y = 2000; y < year; ++y) days += y % 4 == 0 ? 366 : 365;
  for (uint8_t m = 1; m < month; ++m) days += DAYS[m - 1] + (m == 2 && leap);
  return ((days + day - 1) * 24 + hour) * 3600 + minute * 60 + second;
}
inline int64_t duration(int64_t sleep, int64_t now) { return sleep >= 0 && now >= sleep ? now - sleep : -1; }
inline size_t row(char* out, size_t capacity, const char* event, int64_t rtc, int soc, int mv, int charging, int wake,
                  int reset, uint32_t uptime, const char* note) {
  const int n = snprintf(out, capacity, "%s,%lld,%d,%d,%d,%d,%d,%lu,%s\n", event, static_cast<long long>(rtc), soc, mv,
                         charging, wake, reset, static_cast<unsigned long>(uptime), note);
  return n > 0 && static_cast<size_t>(n) < capacity ? static_cast<size_t>(n) : 0;
}
}  // namespace SleepLogFormat
