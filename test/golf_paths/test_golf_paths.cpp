#include <gtest/gtest.h>

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "GolfArchiveMarker.h"
#include "GolfPaths.h"

TEST(GolfPaths, SlugCollapsesSpacesAndPunctuation) {
  char slug[GOLF_SLUG_BUFFER_SIZE];
  ASSERT_TRUE(golfSlug("  Pebble -- Beach! Links  ", slug, sizeof(slug)));
  EXPECT_STREQ(slug, "pebble-beach-links");
}

TEST(GolfPaths, SlugTreatsAccentsAsSeparators) {
  char slug[GOLF_SLUG_BUFFER_SIZE];
  ASSERT_TRUE(golfSlug("Crème Brûlée", slug, sizeof(slug)));
  EXPECT_STREQ(slug, "cr-me-br-l-e");
}

TEST(GolfPaths, SlugTruncatesAtFortyCharactersWithoutTrailingSeparator) {
  char slug[GOLF_SLUG_BUFFER_SIZE];
  ASSERT_TRUE(golfSlug("ABCDEFGHIJKLMNOPQRSTUVWXYZ 12345678901234567890", slug, sizeof(slug)));
  EXPECT_EQ(strlen(slug), 40);
  EXPECT_STREQ(slug, "abcdefghijklmnopqrstuvwxyz-1234567890123");
}

TEST(GolfPaths, SlugUsesCourseFallbackWhenNoAlphanumericsExist) {
  char slug[GOLF_SLUG_BUFFER_SIZE];
  ASSERT_TRUE(golfSlug(" !!! ", slug, sizeof(slug)));
  EXPECT_STREQ(slug, "course");
}

TEST(GolfPaths, RejectsUndersizedOutputWithoutOverflow) {
  char slug[4] = {'x', 'x', 'x', '\0'};
  EXPECT_FALSE(golfSlug("Pebble Beach", slug, sizeof(slug)));
  EXPECT_STREQ(slug, "");
}

TEST(GolfPaths, FormatsBaseAndCollisionFilenames) {
  char filename[GOLF_ROUND_FILENAME_BUFFER_SIZE];
  ASSERT_TRUE(golfRoundFilename(12, "Pebble Beach", 0, filename, sizeof(filename)));
  EXPECT_STREQ(filename, "round-0012-pebble-beach.json");
  ASSERT_TRUE(golfRoundFilename(12, "Pebble Beach", 2, filename, sizeof(filename)));
  EXPECT_STREQ(filename, "round-0012-pebble-beach-2.json");
}

TEST(GolfPaths, RejectsInvalidDates) {
  uint16_t date = 0;
  EXPECT_FALSE(golfParseDate("2026-02-29", date));
  EXPECT_TRUE(golfParseDate("2028-02-29", date));
}

TEST(GolfPaths, TimestampBefore2020HasNoDate) {
  uint16_t date = 0x1234;
  EXPECT_FALSE(golfDateFromTimestamp(1577836799, 0, date));
  EXPECT_EQ(date, 0x1234);
}

TEST(GolfPaths, ValidTimestampProducesLocalDate) {
  uint16_t date = 0;
  ASSERT_TRUE(golfDateFromTimestamp(1788134400, 8 * 60, date));  // 2026-08-31 08:00 in Shanghai
  char formatted[GOLF_DATE_BUFFER_SIZE];
  ASSERT_TRUE(golfFormatDate(date, formatted, sizeof(formatted)));
  EXPECT_STREQ(formatted, "2026-08-31");
}

TEST(GolfArchiveMarker, StateWithoutMarkerIsNotArchived) {
  const GolfArchiveMarker marker{};
  EXPECT_FALSE(isGolfArchiveMarked(marker));
  EXPECT_STREQ(golfArchivedFilename(marker), "");
}

TEST(GolfArchiveMarker, StateCarryingMarkerIsRecognisedAsArchived) {
  GolfArchiveMarker marker{};
  ASSERT_TRUE(setGolfArchiveMarker(marker, "round-0001-pebble-beach.json"));
  EXPECT_TRUE(isGolfArchiveMarked(marker));
  EXPECT_STREQ(golfArchivedFilename(marker), "round-0001-pebble-beach.json");
  clearGolfArchiveMarker(marker);
  EXPECT_FALSE(isGolfArchiveMarked(marker));
}

namespace {
class GolfLocalDate : public testing::Test {
  std::string saved;
  bool hadTimezone = false;

 protected:
  void SetUp() override {
    const char* timezone = getenv("TZ");
    hadTimezone = timezone != nullptr;
    if (timezone) saved = timezone;
  }
  void TearDown() override {
    if (hadTimezone)
      setenv("TZ", saved.c_str(), 1);
    else
      unsetenv("TZ");
    tzset();
  }
  void expectDate(const char* timezone, const int64_t epoch, const char* expected) {
    setenv("TZ", timezone, 1);
    tzset();
    uint16_t date = 0;
    ASSERT_TRUE(golfDateFromLocalTimestamp(epoch, date));
    char formatted[GOLF_DATE_BUFFER_SIZE];
    ASSERT_TRUE(golfFormatDate(date, formatted, sizeof(formatted)));
    EXPECT_STREQ(formatted, expected);
  }
};
}  // namespace

TEST_F(GolfLocalDate, UsesConfiguredTimezoneAcrossMidnight) {
  expectDate("UTC-8", 1793464245, "2026-11-01");
  expectDate("UTC12", 1793464245, "2026-10-31");
}

TEST_F(GolfLocalDate, AppliesDstInsteadOfLegacyFixedOffset) {
  expectDate("EST5EDT,M3.2.0,M11.1.0", 1782880200, "2026-07-01");
  expectDate("EST5EDT,M3.2.0,M11.1.0", 1767241800, "2025-12-31");
}

TEST_F(GolfLocalDate, UnsetSystemClockHasNoDate) {
  setenv("TZ", "UTC0", 1);
  tzset();
  uint16_t date = 0x1234;
  EXPECT_FALSE(golfDateFromLocalTimestamp(0, date));
  EXPECT_EQ(date, 0x1234);
}
