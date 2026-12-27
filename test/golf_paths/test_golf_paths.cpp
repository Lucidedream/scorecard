#include <gtest/gtest.h>

#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "GolfArchiveMarker.h"
#include "GolfPaths.h"
#include "GolfSeason.h"

namespace {
using golfseason::Major;

golfseason::Edition editionOn(const char* date, const uint8_t preference = golfseason::AUTOMATIC) {
  uint16_t ymd = 0;
  EXPECT_TRUE(golfParseDate(date, ymd));
  return golfseason::select(ymd, preference, Major::Pga);
}
}  // namespace

TEST(GolfSeason, MatchesClubhouseAcrossSeasonBoundariesAndTies) {
  EXPECT_EQ(editionOn("2026-11-27").major, Major::Open);
  EXPECT_EQ(editionOn("2026-11-28").major, Major::Masters);
  const auto winter = editionOn("2026-12-27");
  EXPECT_EQ(winter.year, 2027);
  EXPECT_EQ(winter.month, 4);
  EXPECT_EQ(winter.openingDay, 8);
  EXPECT_EQ(winter.daysToStart, 102);
  EXPECT_EQ(editionOn("2026-04-27").major, Major::Masters);
  EXPECT_EQ(editionOn("2026-04-28").major, Major::Pga);
  EXPECT_EQ(editionOn("2027-06-04").major, Major::Pga);
  EXPECT_EQ(editionOn("2027-06-05").major, Major::UsOpen);
  EXPECT_EQ(editionOn("2027-07-03").major, Major::Open);
}

TEST(GolfSeason, SwitchesArtworkAndRoundsOnLocalCalendarDays) {
  EXPECT_FALSE(editionOn("2027-03-31").tournamentWeek());
  EXPECT_TRUE(editionOn("2027-04-01").tournamentWeek());
  EXPECT_EQ(editionOn("2027-04-07").daysToStart, 1);
  EXPECT_EQ(editionOn("2027-04-08").round(), 1);
  EXPECT_EQ(editionOn("2027-04-09").round(), 2);
  EXPECT_EQ(editionOn("2027-04-10").round(), 3);
  EXPECT_EQ(editionOn("2027-04-11").round(), 4);
  const auto monday = editionOn("2027-04-12");
  EXPECT_EQ(monday.major, Major::Masters);
  EXPECT_EQ(monday.year, 2028);
  EXPECT_EQ(monday.openingDay, 6);
  EXPECT_FALSE(monday.tournamentWeek());
  EXPECT_EQ(monday.round(), 0);
  EXPECT_EQ(editionOn("2028-07-10").major, Major::UsOpen);
  EXPECT_EQ(editionOn("2028-07-11").major, Major::Open);
  EXPECT_EQ(editionOn("2028-08-03").round(), 1);
  EXPECT_EQ(editionOn("2028-08-06").round(), 4);
}

TEST(GolfSeason, ManualRotationAndUnsetClockNeverInventDates) {
  const auto fixed = editionOn("2027-04-08", golfseason::choice(Major::UsOpen));
  EXPECT_EQ(fixed.major, Major::UsOpen);
  EXPECT_EQ(fixed.month, 6);
  EXPECT_EQ(fixed.openingDay, 17);
  const auto rotation = editionOn("2027-04-08", golfseason::ROTATE);
  EXPECT_EQ(rotation.major, Major::Pga);
  EXPECT_EQ(rotation.year, 0);
  EXPECT_FALSE(rotation.tournamentWeek());
  EXPECT_EQ(golfseason::select(0, golfseason::AUTOMATIC, Major::Open).major, Major::Open);
  const auto undated = golfseason::select(0, golfseason::choice(Major::Masters), Major::Open);
  EXPECT_EQ(undated.major, Major::Masters);
  EXPECT_EQ(undated.year, 0);
  EXPECT_EQ(editionOn("2027-04-08", 255).major, Major::Masters);
}

TEST(GolfSeason, StampsRunFromMondayThroughSundayAndRespectHistoricalDates) {
  using golfseason::stampWeek;
  auto stamp = [](const char* date) {
    uint16_t ymd{};
    EXPECT_TRUE(golfParseDate(date, ymd));
    return stampWeek(ymd, ymd);
  };
  EXPECT_EQ(stamp("2027-04-04"), Major::Count);
  EXPECT_EQ(stamp("2027-04-05"), Major::Masters);
  EXPECT_EQ(stamp("2027-04-11"), Major::Masters);
  EXPECT_EQ(stamp("2027-04-12"), Major::Count);
  EXPECT_EQ(stamp("2016-07-31"), Major::Pga);
  EXPECT_EQ(stamp("2018-08-06"), Major::Pga);
  EXPECT_EQ(stamp("2020-04-12"), Major::Count);
  EXPECT_EQ(stamp("2020-07-19"), Major::Count);
  EXPECT_EQ(stamp("2020-08-09"), Major::Pga);
  EXPECT_EQ(stamp("2020-09-14"), Major::UsOpen);
  EXPECT_EQ(stamp("2020-11-15"), Major::Masters);
  EXPECT_EQ(stamp("2028-07-30"), Major::Count);
  EXPECT_EQ(stamp("2028-07-31"), Major::Open);
  EXPECT_EQ(stamp("2028-08-06"), Major::Open);
  EXPECT_EQ(stamp("2028-08-07"), Major::Count);
  uint16_t date = 0;
  ASSERT_TRUE(golfParseDate("2027-04-08", date));
  EXPECT_EQ(stampWeek(date, date - 1), Major::Count);
  EXPECT_EQ(stampWeek(0, date), Major::Count);
}

TEST(GolfPaths, EditionNumberUsesTheArchiveSequenceNotTheCollisionSuffix) {
  EXPECT_EQ(golfArchiveNumber("round-0007-course-3.json"), 7);
  EXPECT_EQ(golfArchiveNumber("round-9999-course.json"), 9999);
  EXPECT_EQ(golfArchiveNumber("round-3"), 0);
  EXPECT_EQ(golfArchiveNumber("round-123a-course.json"), 0);
  EXPECT_EQ(golfArchiveNumber("imported.json"), 0);
}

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
