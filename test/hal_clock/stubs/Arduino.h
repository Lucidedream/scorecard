#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
inline unsigned long millis() { return 1; }
inline void delay(unsigned long) {}
inline char configuredTimezone[64]{};
inline void configTzTime(const char* timezone, const char*, const char*) {
  snprintf(configuredTimezone, sizeof(configuredTimezone), "%s", timezone);
  setenv("TZ", timezone, 1);
  tzset();
}
