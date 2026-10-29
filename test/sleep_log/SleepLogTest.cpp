#include <gtest/gtest.h>

#include "lib/hal/SleepLogFormat.h"

TEST(SleepLog, CsvAndUnknownValues) {
  char row[200];
  auto n = SleepLogFormat::row(row, sizeof(row), "sleep", -1, -1, 3700, 0, 0, 1, 4200, "timeout");
  EXPECT_EQ(n, strlen(row));
  EXPECT_STREQ(row, "sleep,-1,-1,3700,0,0,1,4200,timeout\n");
  EXPECT_EQ(SleepLogFormat::row(row, 5, "probe", 1, 2, 3, 0, 4, 5, 6, ""), 0u);
}
TEST(SleepLog, RotationBoundary) {
  EXPECT_FALSE(SleepLogFormat::shouldRotate(65535));
  EXPECT_FALSE(SleepLogFormat::shouldRotate(65536));
  EXPECT_TRUE(SleepLogFormat::shouldRotate(65537));
}
TEST(SleepLog, CalendarAndDuration) {
  using namespace SleepLogFormat;
  EXPECT_EQ(seconds(2000, 1, 1, 0, 0, 0), 0);
  EXPECT_EQ(duration(seconds(2026, 12, 31, 23, 30, 0), seconds(2027, 1, 1, 0, 30, 0)), 3600);
  EXPECT_EQ(duration(seconds(2028, 2, 28, 23, 0, 0), seconds(2028, 3, 1, 0, 0, 0)), 90000);
  EXPECT_EQ(seconds(2026, 2, 29, 0, 0, 0), -1);
  EXPECT_EQ(seconds(2100, 1, 1, 0, 0, 0), -1);
  EXPECT_EQ(duration(-1, 1), -1);
  EXPECT_EQ(duration(5, 4), -1);
  EXPECT_EQ(duration(5, 5), 0);
}
