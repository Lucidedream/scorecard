#include "GolfClock.h"

#if defined(CROSSPOINT_GOLF)

#include <Arduino.h>
#include <Logging.h>

#include <cstdio>
#include <cstdlib>
#include <ctime>

void golfSystemClockWifiTick(const bool connected) {
  static bool wasConnected = false;
  if (connected && !wasConnected) {
    // SNTP updates the UTC epoch while preserving the configured display timezone.
    char timezone[64];
    const char* configured = getenv("TZ");
    snprintf(timezone, sizeof(timezone), "%s", configured && configured[0] ? configured : "UTC0");
    configTzTime(timezone, "pool.ntp.org", "time.nist.gov");
    const time_t now = time(nullptr);
    LOG_INF("GOLF", "System clock SNTP refresh started (current epoch %lld)", static_cast<long long>(now));
  }
  wasConnected = connected;
}

#endif
