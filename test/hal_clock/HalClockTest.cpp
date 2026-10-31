#include <gtest/gtest.h>
#include <sys/time.h>

#include "GolfClock.h"
#include "HalClock.h"

namespace {
int setCalls = 0;
int setResult = 0;
timeval seeded{};

class HalClockSeed : public testing::Test {
 protected:
  void SetUp() override {
    Rtc::available = true;
    Rtc::readable = true;
    Rtc::reads = 0;
    Rtc::current = {};
    setCalls = 0;
    setResult = 0;
    seeded = {};
  }
};
}  // namespace

extern "C" int clockTestSettimeofday(const timeval* value, const struct timezone*) {
  ++setCalls;
  seeded = *value;
  return setResult;
}

TEST_F(HalClockSeed, UnsyncedRtcDoesNotReadOrSetSystemClock) {
  HalClock clock;
  clock.begin();
  EXPECT_FALSE(clock.seedSystemTime(false));
  EXPECT_EQ(Rtc::reads, 0);
  EXPECT_EQ(setCalls, 0);
}

TEST_F(HalClockSeed, UnavailableRtcDoesNotReadOrSetSystemClock) {
  Rtc::available = false;
  HalClock clock;
  clock.begin();
  EXPECT_FALSE(clock.seedSystemTime(true));
  EXPECT_EQ(Rtc::reads, 0);
  EXPECT_EQ(setCalls, 0);
}

TEST_F(HalClockSeed, FailedReadDoesNotSetSystemClock) {
  Rtc::readable = false;
  HalClock clock;
  clock.begin();
  EXPECT_FALSE(clock.seedSystemTime(true));
  EXPECT_EQ(Rtc::reads, 1);
  EXPECT_EQ(setCalls, 0);
}

TEST_F(HalClockSeed, SyncedRtcSeedsUtcRegardlessOfLocalTimezone) {
  HalClock clock;
  clock.begin();
  clock.setTimezone("UTC-14");
  ASSERT_TRUE(clock.seedSystemTime(true));
  EXPECT_EQ(setCalls, 1);
  EXPECT_EQ(seeded.tv_usec, 0);
  tm utc{};
  const time_t epoch = seeded.tv_sec;
  ASSERT_NE(gmtime_r(&epoch, &utc), nullptr);
  EXPECT_EQ(utc.tm_year + 1900, 2026);
  EXPECT_EQ(utc.tm_mon + 1, 10);
  EXPECT_EQ(utc.tm_mday, 31);
  EXPECT_EQ(utc.tm_hour, 16);
  EXPECT_EQ(utc.tm_min, 30);
  EXPECT_EQ(utc.tm_sec, 45);
  clock.setTimezone("UTC0");
}

TEST_F(HalClockSeed, LeapDayAndSystemClockFailure) {
  Rtc::current.year = 2024;
  Rtc::current.month = 2;
  Rtc::current.day = 29;
  HalClock clock;
  clock.begin();
  ASSERT_TRUE(clock.seedSystemTime(true));
  tm utc{};
  const time_t epoch = seeded.tv_sec;
  ASSERT_NE(gmtime_r(&epoch, &utc), nullptr);
  EXPECT_EQ(utc.tm_mon, 1);
  EXPECT_EQ(utc.tm_mday, 29);
  setResult = -1;
  EXPECT_FALSE(clock.seedSystemTime(true));
  EXPECT_EQ(setCalls, 2);
}

TEST_F(HalClockSeed, GolfWifiRefreshPreservesTimezone) {
  HalClock clock;
  clock.setTimezone("EST5EDT,M3.2.0,M11.1.0");
  golfSystemClockWifiTick(false);
  golfSystemClockWifiTick(true);
  EXPECT_STREQ(configuredTimezone, "EST5EDT,M3.2.0,M11.1.0");
  EXPECT_STREQ(getenv("TZ"), "EST5EDT,M3.2.0,M11.1.0");
  golfSystemClockWifiTick(false);
  clock.setTimezone("UTC0");
}
