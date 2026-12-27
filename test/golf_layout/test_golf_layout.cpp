#include <gtest/gtest.h>

#include <array>

#include "GolfClubhouseLayout.h"
#include "GolfListNav.h"
#include "GolfMajorPrint.h"
#include "GolfPlayerSetupPolicy.h"
#include "GolfUiLayout.h"

namespace {

namespace fui = freeink::ui;

constexpr int16_t FONT_MINIMUM = 24;
constexpr int16_t HINT_RESERVE = 40;
constexpr fui::Insets BEZEL{7, 9, 11, 13};

bool inside(const fui::Rect outer, const fui::Rect inner) {
  return inner.x >= outer.x && inner.y >= outer.y && inner.width >= 0 && inner.height >= 0 &&
         inner.x + inner.width <= outer.x + outer.width && inner.y + inner.height <= outer.y + outer.height;
}

bool overlaps(const fui::Rect a, const fui::Rect b) {
  if (a.width <= 0 || a.height <= 0 || b.width <= 0 || b.height <= 0) return false;
  return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}

TEST(GolfHomePrint, FitsTheRemainingBandWithoutRescalingOrOverlappingControls) {
  constexpr int spacing = 12;
  for (const auto band : {fui::Rect{20, 250, 438, 356}, fui::Rect{20, 258, 750, 145}, fui::Rect{16, 180, 320, 300},
                          fui::Rect{10, 300, 440, 70}}) {
    for (uint8_t i = 0; i < std::size(golfart::PRINTS); ++i) {
      const auto bitmap = golfart::forBand(i, band, spacing);
      if (band.height == 70) {
        EXPECT_FALSE(bitmap);
        continue;
      }
      ASSERT_TRUE(bitmap);
      const bool full = band.height == 356;
      EXPECT_EQ(bitmap.height, full ? golfart::HEIGHT : golfart::CREST_HEIGHT);
      int crestInk = 0;
      int sceneInk = 0;
      const int top = band.y + (band.height - bitmap.height) / 2;
      fui::forEachBitmapPixel(band, bitmap, fui::BitmapMode::Center, [&](int x, int y) {
        EXPECT_TRUE(band.contains(x, y));
        EXPECT_GE(y, band.y + spacing);
        EXPECT_LT(y, band.bottom() - spacing);
        if (y < top + golfart::CREST_HEIGHT) {
          ++crestInk;
        } else {
          ++sceneInk;
        }
      });
      EXPECT_GT(crestInk, 0);
      EXPECT_EQ(sceneInk > 0, full);
    }
  }
}

TEST(GolfHomePrint, TournamentCaptionAdaptsWithoutOverlappingTheArtwork) {
  const golfseason::Edition sunday{golfseason::Major::Masters, 2027, 4, 8, -3};
  const auto portrait = golfart::layout(sunday, {12, 264, 440, 400}, 10, 32, 26);
  EXPECT_EQ(portrait.print.data, golfart::WEEK_PRINTS[0]);
  EXPECT_EQ(portrait.print.height, golfart::HEIGHT);
  const auto landscape = golfart::layout(sunday, {12, 264, 740, 155}, 10, 32, 26);
  EXPECT_EQ(landscape.print.height, golfart::CREST_HEIGHT);
  const auto rotation = golfart::layout({golfseason::Major::Masters}, {12, 264, 440, 300}, 10, 32, 26);
  EXPECT_EQ(rotation.print.data, golfart::PRINTS[0]);
  EXPECT_TRUE(rotation.title.empty());
  EXPECT_TRUE(rotation.timing.empty());
  for (int16_t height = 0; height <= 420; ++height) {
    const fui::Rect band{12, 264, 440, height};
    const auto layout = golfart::layout(sunday, band, 10, 32, 26);
    if (layout.print) EXPECT_TRUE(inside(band, layout.illustration));
    if (layout.title.empty()) continue;
    EXPECT_TRUE(inside(band, layout.title));
    EXPECT_TRUE(inside(band, layout.timing));
    EXPECT_FALSE(overlaps(layout.illustration, layout.title));
    EXPECT_FALSE(overlaps(layout.title, layout.timing));
    EXPECT_LE(layout.timing.bottom(), band.bottom() - 10);
  }
}

TEST(GolfClubhouse, HeroResumeAndReaderToolsUseDisjointTouchTargets) {
  for (const auto screen : {fui::Rect{0, 0, 480, 800}, fui::Rect{0, 0, 800, 480}}) {
    for (const auto bezel : {fui::Insets{}, BEZEL, fui::Insets{11, 13, 7, 9}}) {
      const auto safe = golfui::inset(screen, bezel);
      for (const int header : {40, 56, 64}) {
        for (bool resume : {false, true}) {
          const auto layout = golfui::clubhouseLayout(safe, header, resume);
          EXPECT_GE(layout.hero.y, std::max(44, header));
          EXPECT_TRUE(inside(layout.hero, layout.print));
          EXPECT_TRUE(inside(layout.hero, layout.action));
          EXPECT_FALSE(overlaps(layout.print, layout.action));
          EXPECT_EQ(layout.resume.empty(), !resume);
          const auto art = golfart::forBand(0, layout.print, 2, true);
          EXPECT_EQ(art.height, golfart::HEIGHT);
          EXPECT_EQ(art.data, golfart::WEEK_PRINTS[0]);
          for (bool extra : {false, true}) {
            fui::InteractionBuffer<7> targets;
            targets.beginPublishCycle();
            const auto add = [&](fui::Rect rect) {
              EXPECT_TRUE(inside(safe, rect));
              EXPECT_GE(rect.height, 44);
              EXPECT_GE(rect.width, 44);
              for (size_t i = 0; i < targets.count(); ++i) EXPECT_FALSE(overlaps(rect, targets.data()[i].rect));
              EXPECT_TRUE(targets.addInteraction({rect, 1, static_cast<int16_t>(targets.count()), fui::InputTouch}));
            };
            add(layout.hero);
            if (resume) add(layout.resume);
            for (int index = 0; index < (extra ? 5 : 4); ++index) {
              const auto tile = golfui::clubhouseTool(layout.grid, extra, index);
              EXPECT_GE(tile.height, 32 + 6 + 29);
              add(tile);
            }
            targets.publish();
            const auto tap = [&](int16_t x, int16_t y) {
              fui::InputSnapshot input{};
              input.touchReleased = true;
              input.touchX = x;
              input.touchY = y;
              return targets.routePublished(input);
            };
            EXPECT_FALSE(tap(layout.hero.x, 43));
            EXPECT_FALSE(tap(layout.hero.x, layout.hero.bottom()));
            for (size_t i = 0; i < targets.publishedCount(); ++i) {
              const auto rect = targets.publishedData()[i].rect;
              const auto first = tap(rect.x, rect.y);
              const auto last = tap(rect.right() - 1, rect.bottom() - 1);
              ASSERT_TRUE(first);
              ASSERT_TRUE(last);
              EXPECT_EQ(first.value, i);
              EXPECT_EQ(last.value, i);
            }
          }
        }
      }
    }
  }
}

TEST(GolfClubhouse, DashboardKeepsTheCrestAndCountdownWithoutRepeatingThePrint) {
  const golfseason::Edition sunday{golfseason::Major::Masters, 2027, 4, 8, -3};
  const auto layout = golfart::layout(sunday, {12, 264, 440, 400}, 10, 32, 26, true);
  EXPECT_EQ(layout.print.data, golfart::WEEK_PRINTS[0]);
  EXPECT_EQ(layout.print.height, golfart::CREST_HEIGHT);
  EXPECT_FALSE(layout.title.empty());
  EXPECT_FALSE(layout.timing.empty());
}

TEST(GolfClubhouse, DashboardFitsQuoteAndAuthorAboveCountdownWithResume) {
  const golfseason::Edition masters{golfseason::Major::Masters, 2027, 4, 8, 10};
  for (const bool landscape : {false, true}) {
    const fui::Rect band = landscape ? fui::Rect{334, 207, 457, 186} : fui::Rect{7, 348, 466, 340};
    const int gap = landscape ? 4 : 16;
    const int quoteHeight = landscape ? 4 * 24 + gap + 24 : 4 * 29 + gap + 2 * 24;
    const auto bands = golfart::dashboardBands(band, gap, 29 + 24, quoteHeight);
    ASSERT_GE(bands.quote.height, quoteHeight);
    EXPECT_TRUE(inside(band, bands.quote));
    EXPECT_TRUE(inside(band, bands.season));
    EXPECT_LE(bands.quote.bottom(), bands.season.y);
    const auto layout = golfart::layout(masters, bands.season, gap, 29, 24, true);
    EXPECT_FALSE(layout.title.empty());
    EXPECT_FALSE(layout.timing.empty());
    EXPECT_TRUE(inside(bands.season, layout.timing));
    if (!landscape) EXPECT_EQ(layout.print.height, golfart::CREST_HEIGHT);
  }
}

TEST(GolfClubhouse, MissingQuoteAndShortBandsPreserveSeasonAndRotateOmitsDates) {
  const fui::Rect band{12, 240, 440, 140};
  for (const int quoteHeight : {0, 120}) {
    const auto bands = golfart::dashboardBands(band, 10, 53, quoteHeight);
    EXPECT_TRUE(bands.quote.empty());
    EXPECT_EQ(bands.season.height, band.height);
  }
  const auto rotation = golfart::dashboardBands(band, 10, 0, 65);
  EXPECT_GE(rotation.quote.height, 65);
  const auto layout = golfart::layout({golfseason::Major::Open}, rotation.season, 10, 29, 24, true);
  EXPECT_EQ(layout.print.height, golfart::CREST_HEIGHT);
  EXPECT_TRUE(layout.timing.empty());
}

TEST(GolfMajorsLayout, PreservesTheScoreLineWhenTheCourseDoesNotFit) {
  for (const auto body : {fui::Rect{10, 110, 460, 588}, fui::Rect{18, 107, 764, 288}}) {
    for (uint8_t i = 0; i < 4; ++i) {
      const auto row = golfui::evenRow(body, 4, i);
      const auto layout = golfui::majorRow(row, 8, 32, 26, true);
      EXPECT_TRUE(inside(row, layout.seal));
      EXPECT_TRUE(inside(row, layout.title));
      EXPECT_TRUE(inside(row, layout.detail));
      EXPECT_FALSE(overlaps(layout.seal, layout.title));
      EXPECT_FALSE(overlaps(layout.seal, layout.detail));
      EXPECT_FALSE(overlaps(layout.title, layout.detail));
      EXPECT_EQ(layout.course.empty(), body.width > body.height);
      EXPECT_FALSE(overlaps(layout.title, layout.course));
      EXPECT_FALSE(overlaps(layout.course, layout.detail));
      EXPECT_TRUE(golfui::majorRow(row, 8, 32, 26, false).course.empty());
    }
  }
}

void expectOrderedInside(const fui::Rect safe, const fui::Rect* rects, const size_t count) {
  for (size_t index = 0; index < count; ++index) {
    EXPECT_TRUE(inside(safe, rects[index]));
    if (index > 0) {
      EXPECT_FALSE(overlaps(rects[index - 1], rects[index]));
      EXPECT_LE(rects[index - 1].y + rects[index - 1].height, rects[index].y);
    }
  }
}

struct Case {
  int16_t width;
  int16_t height;
  golfui::HintEdge edge;
};

std::array<Case, 8> cases() {
  return {{{480, 800, golfui::HintEdge::Top},
           {480, 800, golfui::HintEdge::Right},
           {480, 800, golfui::HintEdge::Bottom},
           {480, 800, golfui::HintEdge::Left},
           {800, 480, golfui::HintEdge::Top},
           {800, 480, golfui::HintEdge::Right},
           {800, 480, golfui::HintEdge::Bottom},
           {800, 480, golfui::HintEdge::Left}}};
}

TEST(GolfUiLayout, IntersectsEveryHintEdgeWithBezelAndUsesFrameRelativeMargins) {
  for (const Case test : cases()) {
    const fui::Rect screen{0, 0, test.width, test.height};
    const fui::Rect frameSafe = golfui::inset(screen, BEZEL);
    const fui::Rect hintSafe = golfui::reserveHintEdge(screen, test.edge, HINT_RESERVE);
    const golfui::ChromeLayout layout = golfui::makeChromeLayout(frameSafe, hintSafe, 5, 45);

    EXPECT_TRUE(inside(frameSafe, layout.safe));
    EXPECT_TRUE(inside(hintSafe, layout.safe));
    EXPECT_TRUE(inside(layout.safe, layout.header));
    EXPECT_TRUE(inside(layout.safe, layout.body));
    EXPECT_FALSE(overlaps(layout.header, layout.body));
    EXPECT_EQ(layout.contentMargins.top, layout.body.y - frameSafe.y);
    EXPECT_EQ(layout.contentMargins.left, layout.body.x - frameSafe.x);
    EXPECT_EQ(layout.contentMargins.right, frameSafe.x + frameSafe.width - layout.body.x - layout.body.width);
    EXPECT_EQ(layout.contentMargins.bottom, frameSafe.y + frameSafe.height - layout.body.y - layout.body.height);
  }
}

TEST(GolfUiLayout, CardRowsFitOneThroughFourPlayersInBothOrientationsAndAllHintEdges) {
  for (const Case test : cases()) {
    const fui::Rect screen{0, 0, test.width, test.height};
    const fui::Rect frameSafe = golfui::inset(screen, BEZEL);
    const golfui::ChromeLayout chrome = golfui::makeChromeLayout(
        frameSafe, golfui::reserveHintEdge(screen, test.edge, HINT_RESERVE), 15, golfui::GOLF_HEADER_HEIGHT);
    for (uint8_t players = 1; players <= 4; ++players) {
      for (const bool hasTabs : {false, true}) {
        for (const bool hasPar : {false, true}) {
          const golfui::CardLayout layout =
              golfui::makeCardLayout(chrome.body, hasTabs, 50, 10, players, hasPar, FONT_MINIMUM, true);
          ASSERT_TRUE(layout.valid);
          EXPECT_TRUE(inside(chrome.body, layout.tabs));
          EXPECT_TRUE(inside(chrome.body, layout.table));
          EXPECT_FALSE(overlaps(layout.tabs, layout.table));
          for (uint8_t row = 0; row < layout.rowCount; ++row) {
            const fui::Rect rowRect = golfui::evenRow(layout.table, layout.rowCount, row);
            EXPECT_TRUE(inside(layout.table, rowRect));
            EXPECT_GE(rowRect.height, FONT_MINIMUM);
            if (row > 0) {
              EXPECT_FALSE(overlaps(golfui::evenRow(layout.table, layout.rowCount, row - 1), rowRect));
            }
          }
        }
      }
    }
  }
}

TEST(GolfUiLayout, ScoringBandsStayInsideSafeAreaAtLandscapeHeight) {
  for (const Case test : cases()) {
    const fui::Rect screen{0, 0, test.width, test.height};
    const fui::Rect safe =
        golfui::intersect(golfui::inset(screen, BEZEL), golfui::reserveHintEdge(screen, test.edge, HINT_RESERVE));
    for (uint8_t focused = 0; focused < 3; ++focused) {
      for (const bool penalty : {false, true}) {
        const golfui::ScoringLayout layout = golfui::makeScoringLayout(safe, 15, focused, penalty, FONT_MINIMUM);
        ASSERT_TRUE(layout.valid);
        const fui::Rect rects[] = {layout.header,      layout.hole,    layout.counters[0], layout.counters[1],
                                   layout.counters[2], layout.penalty, layout.totals,      layout.nineStrip};
        expectOrderedInside(safe, rects, std::size(rects));
        EXPECT_GE(layout.header.height, FONT_MINIMUM);
        EXPECT_GE(layout.hole.height, FONT_MINIMUM);
        for (const fui::Rect counter : layout.counters) EXPECT_GE(counter.height, FONT_MINIMUM);
        EXPECT_GE(layout.totals.height, FONT_MINIMUM);
        EXPECT_GE(layout.nineStrip.height, FONT_MINIMUM);
        EXPECT_EQ(layout.penalty.height > 0, penalty);
      }
    }
  }
}

TEST(GolfUiLayout, GolfHeaderIsFixedAtFortySixPixels) {
  const fui::Rect safe{0, 0, 480, 800};
  const golfui::ChromeLayout chrome = golfui::makeChromeLayout(safe, safe, 15, golfui::GOLF_HEADER_HEIGHT);
  const golfui::ScoringLayout scoring = golfui::makeScoringLayout(safe, 15, 1, true, FONT_MINIMUM);

  EXPECT_EQ(chrome.header.height, 46);
  EXPECT_EQ(scoring.header.height, 46);
}

TEST(GolfUiLayout, LyraHeaderRecoveryIsRedistributedToWeightedScoringBands) {
  const golfui::ScoringLayout layout = golfui::makeScoringLayout(fui::Rect{0, 0, 480, 800}, 15, 1, true, FONT_MINIMUM);

  EXPECT_EQ(layout.header.height, 46);
  EXPECT_EQ(layout.hole.height, 87);
  EXPECT_EQ(layout.counters[0].height, 123);
  EXPECT_EQ(layout.counters[1].height, 175);
  EXPECT_EQ(layout.counters[2].height, 123);
  EXPECT_EQ(layout.penalty.height, 52);
  EXPECT_EQ(layout.totals.height, 91);
  EXPECT_EQ(layout.nineStrip.height, 88);
  EXPECT_EQ(golfui::scoringDigitHeight(layout.counters[1].height, true), 100);
  EXPECT_EQ(golfui::scoringDigitHeight(layout.counters[0].height, false), 66);
  const golfui::ScoringLayout withoutPenalty =
      golfui::makeScoringLayout(fui::Rect{0, 0, 480, 800}, 15, 1, false, FONT_MINIMUM);
  EXPECT_EQ(golfui::scoringDigitHeight(withoutPenalty.counters[1].height, true), 100);
  EXPECT_EQ(golfui::scoringDigitHeight(withoutPenalty.counters[0].height, false), 66);
  EXPECT_EQ(golfui::scoringDigitHeight(124, true), 100);
  EXPECT_EQ(golfui::scoringDigitHeight(123, true), 99);
  EXPECT_EQ(golfui::scoringDigitHeight(90, false), 66);
  EXPECT_EQ(golfui::scoringDigitHeight(89, false), 65);
}

TEST(GolfUiLayout, ScoringHoleNumberIsSmallerAndClearsItsRule) {
  const fui::Rect holeBand{0, 46, 480, 87};
  const int digitHeight = golfui::scoringHoleDigitHeight(holeBand.height, 20);
  const int digitTop = golfui::scoringHoleDigitTop(holeBand, digitHeight);

  EXPECT_EQ(digitHeight, 48);
  EXPECT_EQ(holeBand.y + holeBand.height - digitTop - digitHeight, 12);
}

TEST(GolfUiLayout, CounterTapZonesTileBandWithDeterministicBoundaries) {
  constexpr fui::Rect band{7, 11, 10, 60};

  EXPECT_EQ(golfui::counterTapZoneAt(band, 7, 11), golfui::CounterTapZone::Decrement);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 9, 70), golfui::CounterTapZone::Decrement);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 10, 11), golfui::CounterTapZone::Centre);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 12, 70), golfui::CounterTapZone::Centre);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 13, 11), golfui::CounterTapZone::Increment);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 16, 70), golfui::CounterTapZone::Increment);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 6, 11), golfui::CounterTapZone::None);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 17, 11), golfui::CounterTapZone::None);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 7, 10), golfui::CounterTapZone::None);
  EXPECT_EQ(golfui::counterTapZoneAt(band, 7, 71), golfui::CounterTapZone::None);
}

TEST(GolfUiLayout, TotalsBandUsesThreeContiguousCells) {
  const fui::Rect totals{7, 11, 458, 64};
  const fui::Rect first = golfui::totalsCell(totals, 0);
  const fui::Rect second = golfui::totalsCell(totals, 1);
  const fui::Rect third = golfui::totalsCell(totals, 2);

  EXPECT_EQ(first.x, 7);
  EXPECT_EQ(first.width, 152);
  EXPECT_EQ(second.x, 159);
  EXPECT_EQ(second.width, 153);
  EXPECT_EQ(third.x, 312);
  EXPECT_EQ(third.width, 153);
  EXPECT_EQ(first.y, totals.y);
  EXPECT_EQ(second.y, totals.y);
  EXPECT_EQ(third.y, totals.y);
  EXPECT_EQ(first.height, totals.height);
  EXPECT_EQ(second.height, totals.height);
  EXPECT_EQ(third.height, totals.height);
  EXPECT_EQ(third.x + third.width, totals.x + totals.width);
}

TEST(GolfUiLayout, NineStripCellsTileOddWidthAndHitEveryBoundary) {
  constexpr fui::Rect strip{7, 11, 461, 58};
  for (uint8_t index = 0; index < golfui::HOLE_STRIP_PAGE_SIZE; ++index) {
    const auto cell = golfui::nineStripCell(strip, index);
    EXPECT_TRUE(inside(strip, cell));
    EXPECT_EQ(cell.y, strip.y);
    EXPECT_EQ(cell.height, strip.height);
    EXPECT_EQ(cell.x, index == 0 ? strip.x : golfui::nineStripCell(strip, index - 1).right());
    for (const int x : {static_cast<int>(cell.x), cell.x + cell.width / 2, cell.right() - 1}) {
      EXPECT_EQ(golfui::nineStripHoleAt(strip, 0, 18, x, strip.y), index);
      EXPECT_EQ(golfui::nineStripHoleAt(strip, 1, 18, x, strip.bottom() - 1), index + 9);
    }
  }
  EXPECT_EQ(golfui::nineStripCell(strip, 8).right(), strip.right());
  EXPECT_EQ(golfui::nineStripHoleAt(strip, 0, 18, strip.x - 1, strip.y), -1);
  EXPECT_EQ(golfui::nineStripHoleAt(strip, 0, 18, strip.right(), strip.y), -1);
  EXPECT_EQ(golfui::nineStripHoleAt(strip, 0, 18, strip.x, strip.y - 1), -1);
  EXPECT_EQ(golfui::nineStripHoleAt(strip, 0, 18, strip.x, strip.bottom()), -1);
}

TEST(GolfUiLayout, NineStripEmptyCellsAndInvalidPagesMiss) {
  constexpr fui::Rect strip{0, 0, 480, 58};
  for (uint8_t holes = 0; holes <= 18; ++holes) {
    for (uint8_t page = 0; page <= 2; ++page) {
      for (uint8_t index = 0; index < 9; ++index) {
        const auto cell = golfui::nineStripCell(strip, index);
        const int hole = page * 9 + index;
        EXPECT_EQ(golfui::nineStripHoleAt(strip, page, holes, cell.x + cell.width / 2, cell.y),
                  page < golfui::holeStripPageCount(holes) && hole < holes ? hole : -1);
      }
    }
  }
}

TEST(GolfUiLayout, NineStripPageCountAndClampNeverWrap) {
  for (uint8_t holes = 0; holes <= 18; ++holes) {
    const uint8_t lastPage = holes > 9 ? 1 : 0;
    EXPECT_EQ(golfui::holeStripPageCount(holes), lastPage + 1);
    EXPECT_EQ(golfui::clampNineStripPage(-1, holes), 0);
    EXPECT_EQ(golfui::clampNineStripPage(0, holes), 0);
    EXPECT_EQ(golfui::clampNineStripPage(1, holes), lastPage);
    EXPECT_EQ(golfui::clampNineStripPage(2, holes), lastPage);
  }
}

TEST(GolfPlayerSetupPolicy, DefaultSoloSetupEnablesOnlyPlayerOne) {
  GolfCourse course{};
  course.teeCount = 2;
  golfSetTeeString(course.tees[0].name, "White");
  golfSetTeeString(course.tees[1].name, "Blue");
  GolfRound round{};
  initializeGolfPlayerDefaults(round);
  GolfPlayerTeeCache cache{};
  golfResetPlayerTeeCache(cache, golfFindPlayerTeeIndex(course, "Blue"));
  uint8_t playerCount = 0;

  golfSetPlayerCount(round, playerCount, 1, course, cache);

  EXPECT_EQ(playerCount, 1);
  EXPECT_EQ(golfEnabledPlayerCount(round), 1);
  EXPECT_STREQ(round.players[0].tee, "Blue");
  EXPECT_STREQ(round.players[0].name, "Noah");
  for (uint8_t slot = 1; slot < GOLF_MAX_PLAYERS; ++slot) {
    EXPECT_STREQ(round.players[slot].tee, "");
    EXPECT_STREQ(round.players[slot].name, GOLF_DEFAULT_PLAYER_NAMES[slot]);
  }
}

TEST(GolfPlayerSetupPolicy, CountChangesRetainTeeChoicesAndNames) {
  GolfCourse course{};
  course.teeCount = 2;
  golfSetTeeString(course.tees[0].name, "Blue");
  golfSetTeeString(course.tees[1].name, "White");
  GolfRound round{};
  initializeGolfPlayerDefaults(round);
  GolfPlayerTeeCache cache{};
  golfResetPlayerTeeCache(cache, 0);
  uint8_t playerCount = 1;
  golfSetPlayerCount(round, playerCount, 4, course, cache);
  strcpy(round.players[1].name, "Alice");
  ASSERT_TRUE(golfSetPlayerTee(round, playerCount, 1, 1, course, cache));
  ASSERT_TRUE(golfSetPlayerTee(round, playerCount, 3, 1, course, cache));

  golfSetPlayerCount(round, playerCount, 1, course, cache);
  EXPECT_EQ(golfEnabledPlayerCount(round), 1);
  for (uint8_t slot = 1; slot < GOLF_MAX_PLAYERS; ++slot) {
    EXPECT_STREQ(round.players[slot].tee, "");
  }
  EXPECT_STREQ(round.players[1].name, "Alice");
  EXPECT_EQ(cache[1], 1);
  EXPECT_EQ(cache[3], 1);

  golfSetPlayerCount(round, playerCount, 4, course, cache);
  EXPECT_EQ(golfEnabledPlayerCount(round), 4);
  EXPECT_STREQ(round.players[0].tee, "Blue");
  EXPECT_STREQ(round.players[1].tee, "White");
  EXPECT_STREQ(round.players[2].tee, "Blue");
  EXPECT_STREQ(round.players[3].tee, "White");
  EXPECT_STREQ(round.players[1].name, "Alice");
}

TEST(GolfPlayerSetupPolicy, CountsEnableExactlyThatManyPlayers) {
  GolfCourse course{};
  course.teeCount = 1;
  golfSetTeeString(course.tees[0].name, "Blue");
  GolfRound round{};
  initializeGolfPlayerDefaults(round);
  GolfPlayerTeeCache cache{};
  golfResetPlayerTeeCache(cache, 0);
  uint8_t playerCount = 1;

  for (uint8_t count = 1; count <= GOLF_MAX_PLAYERS; ++count) {
    golfSetPlayerCount(round, playerCount, count, course, cache);
    EXPECT_EQ(playerCount, count);
    EXPECT_EQ(golfEnabledPlayerCount(round), count);
    for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
      EXPECT_STREQ(round.players[slot].tee, slot < count ? "Blue" : "");
    }
  }
  golfSetPlayerCount(round, playerCount, 0, course, cache);
  EXPECT_EQ(golfEnabledPlayerCount(round), 1);
  golfSetPlayerCount(round, playerCount, GOLF_MAX_PLAYERS + 1, course, cache);
  EXPECT_EQ(golfEnabledPlayerCount(round), GOLF_MAX_PLAYERS);
}

TEST(GolfPlayerSetupPolicy, InvalidTeeChangesLeaveRememberedChoicesIntact) {
  GolfCourse course{};
  course.teeCount = 2;
  golfSetTeeString(course.tees[0].name, "Blue");
  golfSetTeeString(course.tees[1].name, "White");
  GolfRound round{};
  GolfPlayerTeeCache cache{};
  golfResetPlayerTeeCache(cache, 0);
  uint8_t playerCount = 1;
  golfSetPlayerCount(round, playerCount, 1, course, cache);
  ASSERT_TRUE(golfSetPlayerTee(round, playerCount, 0, 1, course, cache));

  EXPECT_FALSE(golfSetPlayerTee(round, playerCount, 0, 2, course, cache));
  EXPECT_FALSE(golfSetPlayerTee(round, playerCount, 1, 1, course, cache));
  EXPECT_FALSE(golfSetPlayerTee(round, playerCount, GOLF_MAX_PLAYERS, 0, course, cache));
  EXPECT_EQ(cache[0], 1);
  EXPECT_EQ(cache[1], 0);
  EXPECT_STREQ(round.players[0].tee, "White");
  EXPECT_STREQ(round.players[1].tee, "");
}

TEST(GolfPlayerSetupPolicy, NewCourseResetDiscardsRememberedTees) {
  GolfCourse course{};
  course.teeCount = GOLF_MAX_TEES;
  golfSetTeeString(course.tees[0].name, "White");
  golfSetTeeString(course.tees[5].name, "Blue");
  GolfRound round{};
  GolfPlayerTeeCache cache{};
  golfResetPlayerTeeCache(cache, 0);
  uint8_t playerCount = 1;
  golfSetPlayerCount(round, playerCount, 4, course, cache);
  ASSERT_TRUE(golfSetPlayerTee(round, playerCount, 1, 5, course, cache));
  ASSERT_EQ(golfFindPlayerTeeIndex(course, "Blue"), 5);
  EXPECT_EQ(golfFindPlayerTeeIndex(course, "Missing"), UINT8_MAX);
  EXPECT_EQ(golfFindPlayerTeeIndex(course, ""), UINT8_MAX);

  golfResetPlayerTeeCache(cache, golfFindPlayerTeeIndex(course, "Blue"));
  golfSetPlayerCount(round, playerCount, 1, course, cache);
  golfSetPlayerCount(round, playerCount, 4, course, cache);
  for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
    EXPECT_EQ(cache[slot], 5);
    EXPECT_STREQ(round.players[slot].tee, "Blue");
  }
}

TEST(GolfPlayerSetupPolicy, CountStepsStayWithinOneAndFour) {
  EXPECT_EQ(golfClampPlayerCount(0), 1);
  EXPECT_EQ(golfClampPlayerCount(GOLF_MAX_PLAYERS + 1), GOLF_MAX_PLAYERS);
  EXPECT_EQ(golfStepPlayerCount(1, -1), 1);
  EXPECT_EQ(golfStepPlayerCount(1, 1), 2);
  EXPECT_EQ(golfStepPlayerCount(GOLF_MAX_PLAYERS, 1), GOLF_MAX_PLAYERS);
  EXPECT_EQ(golfStepPlayerCount(GOLF_MAX_PLAYERS, -1), GOLF_MAX_PLAYERS - 1);
}

TEST(GolfUiLayout, ReviewStatisticsAndMenuRowsUseAvailableSafeHeight) {
  for (const Case test : cases()) {
    const fui::Rect screen{0, 0, test.width, test.height};
    const fui::Rect frameSafe = golfui::inset(screen, BEZEL);
    const golfui::ChromeLayout chrome = golfui::makeChromeLayout(
        frameSafe, golfui::reserveHintEdge(screen, test.edge, HINT_RESERVE), 15, golfui::GOLF_HEADER_HEIGHT);

    const golfui::HoleReviewLayout review = golfui::makeHoleReviewLayout(chrome.body, true, FONT_MINIMUM);
    ASSERT_TRUE(review.valid);
    const fui::Rect reviewRects[] = {review.hole,       review.score,      review.details[0],
                                     review.details[1], review.details[2], review.penalty};
    expectOrderedInside(chrome.body, reviewRects, std::size(reviewRects));
    for (const fui::Rect rect : reviewRects) EXPECT_GE(rect.height, FONT_MINIMUM);

    const golfui::StatisticsLayout statistics = golfui::makeStatisticsLayout(chrome.body, FONT_MINIMUM);
    ASSERT_TRUE(statistics.valid);
    expectOrderedInside(chrome.body, statistics.rows, std::size(statistics.rows));
    for (uint8_t row = 0; row < golfui::StatisticsLayout::ROW_COUNT; ++row) {
      EXPECT_GE(statistics.rows[row].height,
                statistics.section[row] ? statistics.minimumSectionHeight : statistics.minimumStatHeight);
    }

    const golfui::MenuInfoLayout menu = golfui::makeMenuInfoLayout(chrome.body, 4, FONT_MINIMUM, 48);
    ASSERT_TRUE(menu.valid);
    EXPECT_TRUE(inside(chrome.body, menu.menu));
    EXPECT_TRUE(inside(chrome.body, menu.info));
    EXPECT_FALSE(overlaps(menu.menu, menu.info));
    EXPECT_GE(menu.rowHeight, FONT_MINIMUM);
    for (uint8_t row = 0; row < 4; ++row) {
      const fui::Rect rowRect = golfui::evenRow(menu.menu, 4, row);
      EXPECT_GE(rowRect.height, FONT_MINIMUM);
      EXPECT_TRUE(inside(menu.menu, rowRect));
    }
  }
}

TEST(GolfUiLayout, TouchFooterCellsTileTheBezelSafeWidth) {
  constexpr fui::Rect safe{17, 23, 451, 731};
  constexpr golfui::TouchFooterLayout layout = golfui::makeTouchFooterLayout(safe);

  EXPECT_EQ(layout.footer.x, safe.x);
  EXPECT_EQ(layout.footer.y, safe.y + safe.height - golfui::GOLF_TOUCH_FOOTER_HEIGHT);
  EXPECT_EQ(layout.footer.width, safe.width);
  EXPECT_EQ(layout.footer.height, golfui::GOLF_TOUCH_FOOTER_HEIGHT);
  EXPECT_EQ(layout.cells[0].x, safe.x);
  EXPECT_EQ(layout.cells[3].x + layout.cells[3].width, safe.x + safe.width);
  for (uint8_t index = 1; index < 4; ++index) {
    EXPECT_EQ(layout.cells[index - 1].x + layout.cells[index - 1].width, layout.cells[index].x);
    EXPECT_FALSE(overlaps(layout.cells[index - 1], layout.cells[index]));
  }
}

TEST(GolfUiLayout, TouchFooterHitTestRoundTripsAndRejectsBodyAndBezel) {
  constexpr fui::Rect safe{13, 19, 455, 762};
  constexpr golfui::TouchFooterLayout layout = golfui::makeTouchFooterLayout(safe);

  for (uint8_t index = 0; index < 4; ++index) {
    const fui::Rect cell = layout.cells[index];
    EXPECT_EQ(golfui::touchFooterCellAt(layout, cell.x + cell.width / 2, cell.y + cell.height / 2), index);
  }
  EXPECT_EQ(golfui::touchFooterCellAt(layout, safe.x, layout.footer.y - 1), -1);
  EXPECT_EQ(golfui::touchFooterCellAt(layout, safe.x - 1, layout.footer.y), -1);
  EXPECT_EQ(golfui::touchFooterCellAt(layout, safe.x + safe.width, layout.footer.y), -1);
  EXPECT_EQ(golfui::touchFooterCellAt(layout, safe.x, safe.y + safe.height), -1);
}

TEST(GolfUiLayout, TouchFooterEmptyLabelsAreInert) {
  constexpr golfui::TouchFooterLayout layout = golfui::makeTouchFooterLayout(fui::Rect{10, 20, 460, 760});
  constexpr golfui::FooterLabels labels{"Back", "", "Previous", "Next"};

  EXPECT_EQ(golfui::touchFooterActionAt(layout, labels, layout.cells[0].x + 1, layout.cells[0].y + 1),
            golfui::FooterAction::Back);
  EXPECT_EQ(golfui::touchFooterActionAt(layout, labels, layout.cells[1].x + 1, layout.cells[1].y + 1),
            golfui::FooterAction::None);
}

}  // namespace

TEST(GolfBlocks, X4MainMenuMatchesPreExtractionRects) {
  for (const Case test : cases()) {
    const fui::Rect frame = golfui::inset({0, 0, test.width, test.height}, BEZEL);
    const auto chrome = golfui::makeChromeLayout(frame, golfui::reserveHintEdge(frame, test.edge, HINT_RESERVE), 5, 46);
    for (int spacing : {8, 12, 16}) {
      const fui::Rect strip{chrome.body.x, static_cast<int16_t>(chrome.body.y + spacing), chrome.body.width, 112};
      for (uint8_t count : {3, 4}) {
        for (uint8_t i = 0; i < count; ++i) {
          const int left = strip.x + static_cast<int32_t>(strip.width) * i / count;
          const int right = strip.x + static_cast<int32_t>(strip.width) * (i + 1) / count;
          const auto rect = golfui::tileCell(strip, count, i);
          EXPECT_EQ(rect.x, left);
          EXPECT_EQ(rect.y, strip.y);
          EXPECT_EQ(rect.width, right - left);
          EXPECT_EQ(rect.height, 112);
          const auto geometry = golfui::tileGeometry(rect);
          EXPECT_EQ(geometry.icon.x, left + (right - left - 32) / 2);
          EXPECT_EQ(geometry.icon.y, strip.y + 16);
          EXPECT_EQ(geometry.icon.width, 32);
          EXPECT_EQ(geometry.icon.height, 32);
          EXPECT_EQ(geometry.label.x, left);
          EXPECT_EQ(geometry.label.y, strip.y + 54);
          EXPECT_EQ(geometry.label.width, right - left);
          EXPECT_EQ(geometry.label.height, 54);
        }
      }
      const fui::Rect available{strip.x, static_cast<int16_t>(strip.bottom() + spacing), strip.width, 350};
      for (int bodyHeight : {24, 48, 72}) {
        const auto detail = golfui::detailGeometry(available, 28, bodyHeight, spacing);
        EXPECT_EQ(detail.box.x, available.x);
        EXPECT_EQ(detail.box.y, available.y);
        EXPECT_EQ(detail.box.width, available.width);
        EXPECT_EQ(detail.box.height, 36 + 28 + spacing + bodyHeight);
        EXPECT_EQ(detail.title.x, available.x + 20);
        EXPECT_EQ(detail.title.y, available.y + 18);
        EXPECT_EQ(detail.title.width, available.width - 40);
        EXPECT_EQ(detail.title.height, 28);
        EXPECT_EQ(detail.body.x, available.x + 20);
        EXPECT_EQ(detail.body.y, available.y + 18 + 28 + spacing);
        EXPECT_EQ(detail.body.width, available.width - 40);
        EXPECT_EQ(detail.body.height, bodyHeight);
      }
    }
  }
}

TEST(GolfBlocks, TilesGridCardsAndSortHaveExactHitBoundaries) {
  constexpr fui::Rect strip{13, 47, 453, 190};
  EXPECT_EQ(golfui::tileAt(strip, 3, 13, 47), 0);
  EXPECT_EQ(golfui::tileAt(strip, 3, 164, 47), 1);
  EXPECT_EQ(golfui::tileAt(strip, 3, 466, 47), -1);
  EXPECT_EQ(golfui::tileAt(strip, 3, 13, 237), -1);
  EXPECT_EQ(golfui::tileAt(strip, 0, 13, 47), -1);
  for (const fui::Rect grid : {fui::Rect{13, 47, 453, 680}, fui::Rect{9, 50, 760, 350}}) {
    for (uint8_t i = 0; i < 10; ++i) {
      const auto cell = golfui::regionCell(grid, i);
      EXPECT_TRUE(inside(grid, cell));
      EXPECT_EQ(golfui::regionAt(grid, cell.x, cell.y), i);
      EXPECT_EQ(golfui::regionAt(grid, cell.right() - 1, cell.bottom() - 1), i);
      if (i % 2) EXPECT_EQ(golfui::regionCell(grid, i - 1).right(), cell.x);
    }
    EXPECT_EQ(golfui::regionAt(grid, grid.right(), grid.y), -1);
    EXPECT_EQ(golfui::regionAt(grid, grid.x, grid.bottom()), -1);
    const int count = golfui::courseCardsPerPage(grid);
    for (int i = 0; i < count; ++i) {
      const auto card = golfui::courseCard(grid, i);
      EXPECT_GE(card.height, 96);
      EXPECT_TRUE(inside(grid, card));
      EXPECT_TRUE(golfui::contains(card, card.x, card.y));
      EXPECT_FALSE(golfui::contains(card, card.x, card.bottom()));
    }
  }
  EXPECT_EQ(golfui::sortSegmentCell(strip, 0).right(), golfui::sortSegmentCell(strip, 1).x);
  EXPECT_EQ(golfui::tileAt(strip, 2, golfui::sortSegmentCell(strip, 1).x, strip.y), 1);
  EXPECT_EQ(golfui::pageCount(31, 10), 4);
  EXPECT_EQ(golfui::pageCount(64, 10), 7);
  EXPECT_EQ(golfui::pageCount(0, 10), 0);
}

TEST(GolfBlocks, RestoredCourseWindowOnlyShowsSortOnFirstPage) {
  constexpr fui::Rect body{0, 46, 480, 680};
  EXPECT_TRUE(golfui::courseSortVisible(body, 0, 0));
  EXPECT_TRUE(golfui::courseSortVisible(body, 6, 1));
  EXPECT_FALSE(golfui::courseSortVisible(body, 10, 0));
  EXPECT_FALSE(golfui::courseSortVisible(body, 4, 3));
}

TEST(GolfFooterless, HeightAndPagingExcludeEdgeBack) {
  EXPECT_EQ(golfui::touchFooterHeight(true), 0);
  EXPECT_EQ(golfui::touchFooterHeight(true, true), 56);
  EXPECT_EQ(golfui::touchFooterHeight(false), 0);
  EXPECT_EQ(golfui::touchFooterHeight(false, true), 0);
  EXPECT_EQ(golfui::pagingSwipeDelta(true, false, false), 1);
  EXPECT_EQ(golfui::pagingSwipeDelta(false, true, false), -1);
  EXPECT_EQ(golfui::pagingSwipeDelta(false, false, false), 0);
  EXPECT_EQ(golfui::pagingSwipeDelta(true, false, true), 0);
  EXPECT_EQ(golfui::pagingSwipeDelta(false, true, true), 0);
}

TEST(GolfFooterless, ChromeUsesFullTouchBodyAndRetainsX4HintsOnEveryEdge) {
  for (const Case test : cases()) {
    const fui::Rect screen{0, 0, test.width, test.height};
    const auto physical = golfui::reserveHintEdge(screen, test.edge, HINT_RESERVE);
    const auto touch = golfui::footerSafeRect(screen, physical, true, false);
    EXPECT_EQ(touch.x, screen.x);
    EXPECT_EQ(touch.y, screen.y);
    EXPECT_EQ(touch.width, screen.width);
    EXPECT_EQ(touch.height, screen.height);
    const auto x4 = golfui::footerSafeRect(screen, physical, false, false);
    EXPECT_EQ(x4.x, physical.x);
    EXPECT_EQ(x4.y, physical.y);
    EXPECT_EQ(x4.width, physical.width);
    EXPECT_EQ(x4.height, physical.height);
    const auto scoring = golfui::footerSafeRect(screen, physical, true, true);
    EXPECT_EQ(scoring.height, physical.height - 56);
    EXPECT_EQ(scoring.width, physical.width);
  }
  const auto clipped = golfui::detailGeometry({13, 20, 440, 90}, 28, 72, 12);
  EXPECT_EQ(clipped.box.height, 90);
}

TEST(GolfBlocks, HubAndCourseInfoUseMainMenuStripHeightAndLabelGeometry) {
  for (const Case test : cases()) {
    const fui::Rect body{13, 72, static_cast<int16_t>(test.width - 26), static_cast<int16_t>(test.height - 100)};
    const auto strip = golfui::tileStripRect(body);
    EXPECT_EQ(strip.height, 112);
    EXPECT_EQ(strip.x, body.x);
    EXPECT_EQ(strip.y, body.y);
    EXPECT_EQ(strip.width, body.width);
    for (uint8_t tiles : {2, 3, 4}) {
      for (uint8_t i = 0; i < tiles; ++i) {
        const auto rect = golfui::tileCell(strip, tiles, i);
        const auto geometry = golfui::tileGeometry(rect);
        EXPECT_EQ(rect.height, 112);
        EXPECT_EQ(geometry.icon.y, body.y + 16);
        EXPECT_EQ(geometry.label.y - geometry.icon.bottom(), 6);
        EXPECT_EQ(geometry.label.height, 54);
      }
    }
  }
  EXPECT_EQ(golfui::tileStripRect({0, 0, 480, 80}).height, 80);
}

TEST(GolfFooterless, PlayerSetupHasNoTouchFooterAndKeepsX4Hints) {
  constexpr fui::Rect screen{0, 0, 480, 800};
  constexpr fui::Rect physicalHints{0, 0, 480, 760};
  for (const auto phase : {GolfPlayerSetupPhase::Setup, GolfPlayerSetupPhase::Count, GolfPlayerSetupPhase::Front,
                           GolfPlayerSetupPhase::Back, GolfPlayerSetupPhase::Tee}) {
    const bool keep = golfPlayerSetupKeepsTouchFooter(phase);
    EXPECT_FALSE(keep);
    const auto safe = golfui::footerSafeRect(screen, physicalHints, true, keep);
    EXPECT_EQ(safe.height, 800);
    EXPECT_EQ(golfui::touchFooterHeight(true, keep), 0);
    const auto x4 = golfui::footerSafeRect(screen, physicalHints, false, keep);
    EXPECT_EQ(x4.height, physicalHints.height);
  }
  const auto footer = golfui::makeTouchFooterLayout(screen);
  constexpr golfui::FooterLabels labels{"Back", "Next", "Previous", "Next"};
  constexpr golfui::FooterAction actions[] = {golfui::FooterAction::Back, golfui::FooterAction::Confirm,
                                              golfui::FooterAction::Previous, golfui::FooterAction::Next};
  for (uint8_t i = 0; i < 4; ++i) {
    const auto cell = footer.cells[i];
    EXPECT_EQ(golfui::touchFooterActionAt(footer, labels, cell.x + cell.width / 2, cell.y + cell.height / 2),
              actions[i]);
  }
}

TEST(GolfLayout, RegionSearchBarChoosesRowsByRemainingHeight) {
  EXPECT_EQ(golfui::regionRowsPerPage(280), 5);
  EXPECT_EQ(golfui::regionRowsPerPage(279), 4);
  EXPECT_EQ(golfui::regionRowsPerPage(400), 5);
  for (const int height : {224, 279, 280, 340}) {
    const uint8_t rows = golfui::regionRowsPerPage(height);
    const freeink::ui::Rect grid{0, 48, 400, static_cast<int16_t>(height)};
    const auto last = golfui::regionCell(grid, rows * 2 - 1, rows);
    EXPECT_EQ(last.bottom(), grid.bottom());
    EXPECT_EQ(last.right(), grid.right());
    EXPECT_EQ(golfui::regionCell(grid, rows * 2, rows).height, 0);
  }
}

TEST(GolfFairwayLayout, ChipAndFourPlayerPromptFitScoringSafeArea) {
  for (const auto safe :
       {freeink::ui::Rect{0, 0, 480, 700}, freeink::ui::Rect{0, 0, 800, 380}, freeink::ui::Rect{12, 16, 456, 680}}) {
    const auto scoring = golfui::makeScoringLayout(safe, 0, 2, false, 24);
    const auto row = scoring.counters[2];
    const auto chip = golfui::fairwayChipRect(row);
    EXPECT_GE(chip.width, 44);
    EXPECT_GE(chip.height, 44);
    EXPECT_GE(chip.x, row.x + row.width * 2 / 3);
    EXPECT_EQ(chip.y, row.y);
    EXPECT_EQ(chip.right(), row.right());
    EXPECT_EQ(chip.bottom(), row.bottom());
    const auto sheet = golfui::fairwayPromptSheet(safe, 15);
    for (uint8_t row = 0; row < 4; ++row) {
      const auto playerRow = golfui::fairwayPromptRow(sheet, row);
      EXPECT_EQ(playerRow.x, sheet.x);
      EXPECT_EQ(playerRow.width, sheet.width);
      EXPECT_GE(playerRow.height, 44);
      EXPECT_LE(playerRow.bottom(), sheet.bottom());
    }
  }
}

TEST(GolfFairwayLayout, CounterThirdsAndChipHaveExactEdges) {
  constexpr fui::Rect row{7, 11, 480, 160};
  constexpr auto chip = golfui::fairwayChipRect(row);
  static_assert(chip.width == 80);
  static_assert(golfui::counterTapZoneAt(row, chip.x, row.y, true) == golfui::CounterTapZone::Fairway);
  for (const bool visible : {false, true}) {
    EXPECT_EQ(golfui::counterTapZoneAt(row, 166, 11, visible), golfui::CounterTapZone::Decrement);
    EXPECT_EQ(golfui::counterTapZoneAt(row, 167, 11, visible), golfui::CounterTapZone::Centre);
    EXPECT_EQ(golfui::counterTapZoneAt(row, 326, 11, visible), golfui::CounterTapZone::Centre);
    EXPECT_EQ(golfui::counterTapZoneAt(row, 327, 11, visible), golfui::CounterTapZone::Increment);
    EXPECT_EQ(golfui::counterTapZoneAt(row, chip.x - 1, 11, visible), golfui::CounterTapZone::Increment);
    const auto expected = visible ? golfui::CounterTapZone::Fairway : golfui::CounterTapZone::Increment;
    EXPECT_EQ(golfui::counterTapZoneAt(row, chip.x, 11, visible), expected);
    EXPECT_EQ(golfui::counterTapZoneAt(row, chip.right() - 1, row.bottom() - 1, visible), expected);
    EXPECT_EQ(golfui::counterTapZoneAt(row, chip.right(), 11, visible), golfui::CounterTapZone::None);
    EXPECT_EQ(golfui::counterTapZoneAt(row, chip.x, row.y - 1, visible), golfui::CounterTapZone::None);
    EXPECT_EQ(golfui::counterTapZoneAt(row, chip.x, row.bottom(), visible), golfui::CounterTapZone::None);
  }
}

TEST(GolfFairwayLayout, ChipLeavesCentreUntouchedAtEverySupportedWidthAndHeight) {
  for (const Case test : cases()) {
    const fui::Rect screen{0, 0, test.width, test.height};
    const auto safe =
        golfui::intersect(golfui::inset(screen, BEZEL), golfui::reserveHintEdge(screen, test.edge, HINT_RESERVE));
    const int rightThirdStart = safe.x + safe.width * 2 / 3;
    const int rightThird = safe.right() - rightThirdStart;
    ASSERT_GE(rightThird, 56) << "56 px floor must fit at the narrowest supported width";
    for (int16_t height = 1; height <= 1024; ++height) {
      const fui::Rect row{safe.x, safe.y, safe.width, height};
      const auto chip = golfui::fairwayChipRect(row);
      EXPECT_EQ(chip.width, golfui::maxValue(56, golfui::minValue(height, rightThird / 2)));
      EXPECT_GE(chip.x, rightThirdStart);
      EXPECT_EQ(chip.y, row.y);
      EXPECT_EQ(chip.height, row.height);
      EXPECT_EQ(chip.right(), row.right());
      EXPECT_EQ(golfui::counterTapZoneAt(row, rightThirdStart - 1, row.y, true), golfui::CounterTapZone::Centre);
    }
  }
}

TEST(GolfFairwayLayout, ChipTapKeepsSelectionRegardlessOfFocusedCounter) {
  constexpr fui::Rect row{0, 0, 480, 120};
  const auto chip = golfui::fairwayChipRect(row);
  const auto zone = golfui::counterTapZoneAt(row, chip.x, chip.y, true);
  ASSERT_EQ(zone, golfui::CounterTapZone::Fairway);
  for (const auto selected : {GolfField::Putts, GolfField::In100, GolfField::Out100}) {
    EXPECT_EQ(golfui::counterAction(selected, GolfField::Out100, zone, false), golfui::CounterAction::Fairway);
    EXPECT_EQ(golfui::counterAction(selected, GolfField::Out100, zone, true), golfui::CounterAction::None);
  }
}

TEST(GolfScoringTouch, FirstTapOnlySelectsAndHoldTargetsThePressedField) {
  using Zone = golfui::CounterTapZone;
  using Action = golfui::CounterAction;
  for (const auto zone : {Zone::Decrement, Zone::Centre, Zone::Increment}) {
    EXPECT_EQ(golfui::counterAction(GolfField::Putts, GolfField::Out100, zone, false), Action::Focus);
    EXPECT_EQ(golfui::counterAction(GolfField::Putts, GolfField::Out100, zone, true), Action::Mark);
    EXPECT_EQ(golfui::counterAction(GolfField::Out100, GolfField::In100, zone, true), Action::Mark);
    EXPECT_EQ(golfui::counterAction(GolfField::In100, GolfField::Putts, zone, true), Action::None);
  }
  for (const auto field : {GolfField::Putts, GolfField::In100, GolfField::Out100}) {
    EXPECT_EQ(golfui::counterAction(field, field, Zone::Centre, false), Action::Confirm);
    EXPECT_EQ(golfui::counterAction(field, field, Zone::Decrement, false), Action::Decrement);
    EXPECT_EQ(golfui::counterAction(field, field, Zone::Increment, false), Action::Increment);
  }
}

TEST(GolfScoringTouch, HoleStepsStopAtBothEndsAndCrossTheNineBoundary) {
  EXPECT_EQ(golfui::stepScoringHole(0, 18, -1), 0);
  EXPECT_EQ(golfui::stepScoringHole(8, 9, 1), 8);
  EXPECT_EQ(golfui::stepScoringHole(8, 18, 1), 9);
  EXPECT_EQ(golfui::stepScoringHole(9, 18, -1), 8);
  EXPECT_EQ(golfui::stepScoringHole(17, 18, 1), 17);
}

TEST(GolfScoringTouch, HorizontalSwipeUsesOnlyStartingRowAcrossFullScreenWidth) {
  using Target = golfui::ScoringSwipe;
  for (const auto screen : {fui::Rect{0, 0, 480, 800}, fui::Rect{0, 0, 800, 480}}) {
    const auto safe = golfui::inset(screen, BEZEL);
    for (bool penalty : {false, true}) {
      const auto layout = golfui::makeScoringLayout(safe, 15, 1, penalty, FONT_MINIMUM);
      EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.header.bottom() - 1), Target::None);
      EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.hole.y), Target::Hole);
      for (const auto& row : layout.counters) {
        EXPECT_EQ(golfui::scoringSwipeTarget(layout, row.y), Target::Hole);
        EXPECT_EQ(golfui::scoringSwipeTarget(layout, row.bottom() - 1), Target::Hole);
      }
      if (penalty) EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.penalty.y), Target::Hole);
      EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.totals.bottom() - 1), Target::Hole);
      EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.nineStrip.y), Target::Strip);
      EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.nineStrip.bottom() - 1), Target::Strip);
      EXPECT_EQ(golfui::scoringSwipeTarget(layout, layout.nineStrip.bottom()), Target::None);
    }
  }
}

TEST(GolfScoringTouch, HeaderHoleStripAndMenuTargetsStaySeparateInBothOrientations) {
  for (const auto screen : {fui::Rect{0, 0, 480, 800}, fui::Rect{0, 0, 800, 480}}) {
    const auto safe = golfui::inset(screen, BEZEL);
    const auto scoring = golfui::makeScoringLayout(safe, 15, 2, true, FONT_MINIMUM);
    const auto player = golfui::scoringPlayerCell(scoring.header);
    EXPECT_TRUE(inside(scoring.header, player));
    EXPECT_FALSE(overlaps(player, scoring.hole));
    EXPECT_FALSE(overlaps(scoring.hole, scoring.counters[0]));
    EXPECT_EQ(scoring.nineStrip.bottom(), safe.bottom());
    const auto body = golfui::inset(safe, {110, 0, 8, 0});
    for (const uint8_t count : {5, 6, 7, 8}) {
      for (uint8_t i = 0; i < count; ++i) {
        const auto cell = golfui::roundMenuCell(body, count, i, 8);
        EXPECT_TRUE(inside(body, cell));
        EXPECT_GE(cell.height, 56);
        if (i < count - 2) {
          const auto geometry = golfui::tileGeometry(cell);
          EXPECT_TRUE(inside(cell, geometry.icon));
          EXPECT_TRUE(inside(cell, geometry.label));
          EXPECT_GE(geometry.label.height, FONT_MINIMUM);
        }
        for (uint8_t j = 0; j < i; ++j) EXPECT_FALSE(overlaps(cell, golfui::roundMenuCell(body, count, j, 8)));
      }
    }
  }
}

TEST(GolfUiLayout, ScoreMarksLeaveRoomForGrossStrokesAndStayInsideTheStrip) {
  for (const auto test : cases()) {
    const auto safe =
        golfui::reserveHintEdge(golfui::inset({0, 0, test.width, test.height}, BEZEL), test.edge, HINT_RESERVE);
    const auto layout = golfui::makeScoringLayout(safe, 15, 0, true, FONT_MINIMUM);
    const int numberTop = golfui::nineStripNumberTop(layout.nineStrip, 16);
    EXPECT_GE(numberTop, layout.nineStrip.y);
    if (test.height > test.width) EXPECT_GT(numberTop, layout.nineStrip.y);
    const auto cell = golfui::inset(golfui::nineStripCell(layout.nineStrip, 0), {16, 0, 0, 0});
    for (int delta : {-3, -2, -1, 0, 1, 2, 3, 4, 99}) {
      const auto mark = golfui::scoreMark(cell, delta, golfui::ScoreView::Compact);
      EXPECT_EQ(mark.count, std::min(4, std::abs(delta)));
      EXPECT_LT(mark.side, cell.width);
      EXPECT_LT(mark.side, cell.height);
      if (mark.count > 1) EXPECT_GT(mark.spacing, mark.stroke);
      EXPECT_GE(mark.digitSpace, delta >= 4 ? 17 : 10);
      if (mark.count) {
        EXPECT_LT(numberTop + 16, cell.y + cell.height / 2 - mark.side / 2);
        const int inner = mark.side - 2 * (mark.stroke + (mark.count - 1) * mark.spacing);
        EXPECT_LT(mark.digitSpace * mark.digitSpace * (delta < 0 ? 2 : 1), inner * inner);
      }
    }
  }
}

TEST(GolfUiLayout, StripOutlinesGrowTogetherAndLeaveRoomBetweenHoles) {
  constexpr fui::Rect cell{0, 0, 51, 72};
  for (const int sign : {-1, 1}) {
    const auto single = golfui::scoreMark(cell, sign, golfui::ScoreView::Compact);
    EXPECT_EQ(single.side, sign < 0 ? 40 : 36);
    int previous = 0;
    for (const int count : {1, 2, 3, 4}) {
      const auto mark = golfui::scoreMark(cell, sign * count, golfui::ScoreView::Compact);
      if (count < 4)
        EXPECT_GT(mark.side, previous);
      else
        EXPECT_EQ(mark.side, previous);
      EXPECT_GE(cell.width - mark.side, 5);
      EXPECT_GE(mark.digitSpace, 15);
      EXPECT_LT(mark.side, golfui::scoreMark(cell, sign * count, golfui::ScoreView::Review).side);
      previous = mark.side;
    }
  }
}

TEST(GolfUiLayout, CardMatchesStripAndKeepsPenaltyTagsOutsideTheMark) {
  constexpr fui::Rect strip{0, 0, 51, 72};
  constexpr fui::Rect wide{25, 8, 120, 50};
  constexpr fui::Rect narrow{10, 12, 54, 43};
  for (const int delta : {-3, -2, -1, 0, 1, 2, 3, 4, 10}) {
    const auto marked = golfui::cardScoreArea(wide, delta, 12);
    EXPECT_EQ(marked.x + marked.width / 2, wide.x + wide.width / 2);
    EXPECT_LE(marked.right(), wide.right() - 12);
    if (delta) {
      const auto onStrip = golfui::scoreMark(strip, delta, golfui::ScoreView::Compact);
      const auto onCard = golfui::scoreMark(marked, delta, golfui::ScoreView::Compact);
      EXPECT_EQ(onCard.side, onStrip.side);
      EXPECT_EQ(onCard.stroke, onStrip.stroke);
      EXPECT_EQ(onCard.spacing, onStrip.spacing);
    }
    const auto tight = golfui::cardScoreArea(narrow, delta, 12);
    EXPECT_TRUE(inside(narrow, tight));
    EXPECT_LE(tight.right(), narrow.right() - 12);
    EXPECT_GE(golfui::scoreMark(tight, delta, golfui::ScoreView::Compact).digitSpace, 15);
  }
}

TEST(GolfRecapLayout, TwelveRowsPillsAndButtonFitInBothOrientations) {
  for (const auto screen : {fui::Rect{0, 0, 480, 800}, fui::Rect{0, 0, 800, 480}}) {
    const auto body = golfui::inset(golfui::inset(screen, BEZEL), {golfui::GOLF_HEADER_HEIGHT + 8, 0, 8, 0});
    const auto layout = golfui::makeRecapLayout(body, true, true, 8);
    EXPECT_EQ(layout.twoColumns, screen.width > screen.height);

    const int rows = layout.twoColumns ? 6 : 12;
    const int rowHeight = golfui::recapRowHeight(layout.columns[0], rows);
    EXPECT_GE(rowHeight, FONT_MINIMUM);
    const auto row = golfui::evenRow(layout.columns[0], rows, 0);
    for (const int delta : {-3, -2, -1, 1, 2, 3, 4}) {
      const auto mark =
          golfui::scoreMark({row.x, row.y, static_cast<int16_t>(rowHeight), static_cast<int16_t>(rowHeight)}, delta,
                            golfui::ScoreView::Compact);
      EXPECT_LT(mark.side, rowHeight);
      EXPECT_GE(mark.digitSpace, delta == 4 ? 17 : 15);
    }
    EXPECT_TRUE(inside(body, layout.pills));
    EXPECT_TRUE(inside(body, layout.button));
    for (uint8_t column = 0; column < (layout.twoColumns ? 2 : 1); ++column) {
      const auto area = layout.columns[column];
      EXPECT_TRUE(inside(body, area));
      EXPECT_FALSE(overlaps(layout.pills, area));
      EXPECT_FALSE(overlaps(layout.button, area));
      EXPECT_LE(area.y + rows * rowHeight, layout.button.y);
    }
    if (layout.twoColumns) {
      EXPECT_FALSE(overlaps(layout.columns[0], layout.columns[1]));
      EXPECT_EQ(layout.columns[0].height, layout.columns[1].height);
    } else {
      EXPECT_TRUE(layout.columns[1].empty());
    }
  }
}

TEST(GolfScoringTouch, PortraitScorecardColumnsTileWidthWithoutOverlap) {
  EXPECT_EQ(golfui::portraitCardRowCount(9), 11);
  EXPECT_EQ(golfui::portraitCardRowCount(18), 12);
  const fui::Rect safe = golfui::inset({0, 0, 480, 800}, BEZEL);
  const fui::Rect table{safe.x, static_cast<int16_t>(safe.y + 110), safe.width,
                        static_cast<int16_t>(safe.height - 118)};
  for (const bool hasYards : {false, true}) {
    for (const bool hasPar : {false, true}) {
      for (uint8_t players = 1; players <= 4; ++players) {
        const uint8_t cols = 1 + hasYards + hasPar + players;
        const fui::Rect row = golfui::evenRow(table, golfui::portraitCardRowCount(18), 1);
        EXPECT_GE(row.height, FONT_MINIMUM);
        for (uint8_t c = 0; c < cols; ++c) {
          const fui::Rect cell = golfui::portraitCardColumn(row, c, hasPar, players, hasYards);
          EXPECT_TRUE(inside(row, cell));
          EXPECT_GE(cell.width, 36);
          if (c > 0) {
            const fui::Rect prev =
                golfui::portraitCardColumn(row, static_cast<uint8_t>(c - 1), hasPar, players, hasYards);
            EXPECT_FALSE(overlaps(prev, cell));
            EXPECT_EQ(cell.x, prev.right());
          }
        }
        EXPECT_EQ(golfui::portraitCardColumn(row, static_cast<uint8_t>(cols - 1), hasPar, players, hasYards).right(),
                  row.right());
        EXPECT_TRUE(golfui::portraitCardColumn(row, cols, hasPar, players, hasYards).empty());
      }
    }
  }
}

TEST(GolfBlocks, HubRecentLayoutFitsAllFiveInPortraitAndCompactsInLandscape) {
  const fui::Rect portraitBody{20, 190, 440, 592};
  const auto portrait = golfui::hubRecentLayout(portraitBody, 5, 26, 6);
  EXPECT_FALSE(portrait.compact);
  EXPECT_EQ(portrait.rowHeight, 104);
  EXPECT_TRUE(inside(portraitBody, portrait.heading));
  EXPECT_LE(golfui::courseCard(portrait.list, 4, portrait.rowHeight).bottom(), portraitBody.bottom());

  const fui::Rect x4PortraitBody{20, 190, 440, 544};
  const auto x4Portrait = golfui::hubRecentLayout(x4PortraitBody, 5, 26, 6);
  EXPECT_FALSE(x4Portrait.compact);
  EXPECT_GE(x4Portrait.rowHeight, golfui::GOLF_COMPACT_COURSE_CARD_MIN_HEIGHT);
  EXPECT_LE(golfui::courseCard(x4Portrait.list, 4, x4Portrait.rowHeight).bottom(), x4PortraitBody.bottom());

  const fui::Rect landscapeBody{20, 190, 760, 272};
  const auto landscapeTwo = golfui::hubRecentLayout(landscapeBody, 2, 24, 4);
  EXPECT_FALSE(landscapeTwo.compact);
  EXPECT_EQ(landscapeTwo.rowHeight, 104);

  const auto landscapeFive = golfui::hubRecentLayout(landscapeBody, 5, 24, 4);
  EXPECT_TRUE(landscapeFive.compact);
  EXPECT_GE(landscapeFive.rowHeight, 36);
  EXPECT_LE(golfui::courseCard(landscapeFive.list, 4, landscapeFive.rowHeight).bottom(), landscapeBody.bottom());

  const auto empty = golfui::hubRecentLayout(portraitBody, 0, 26, 6);
  EXPECT_EQ(empty.rowHeight, 0);
  EXPECT_TRUE(empty.list.empty());
}

TEST(GolfFairwayLayout, PromptFooterAlwaysOffersSkipDoneHitMissed) {
  constexpr auto labels = golfui::fairwayPromptFooterLabels("Skip", "Done", "Hit", "Missed");
  static_assert(labels.previous[0] == 'H' && labels.next[0] == 'M');
  EXPECT_STREQ(labels.back, "Skip");
  EXPECT_STREQ(labels.confirm, "Done");
  EXPECT_STREQ(labels.previous, "Hit");
  EXPECT_STREQ(labels.next, "Missed");
  const auto layout = golfui::makeTouchFooterLayout({0, 0, 480, 800});
  constexpr golfui::FooterAction actions[] = {golfui::FooterAction::Back, golfui::FooterAction::Confirm,
                                              golfui::FooterAction::Previous, golfui::FooterAction::Next};
  for (uint8_t cell = 0; cell < 4; ++cell) {
    EXPECT_EQ(golfui::touchFooterActionAt(layout, labels, layout.cells[cell].x + 1, layout.cells[cell].y + 1),
              actions[cell]);
  }
}

TEST(GolfWindowedNav, RequestsFollowSelectionAndPublishPageSize) {
  freeink::ui::ListNav nav;
  golfui::syncWindowedNav(nav, 20, 3);
  EXPECT_EQ(nav.inputPageRows(), 3);
  nav.requestSelection(9);
  golfui::syncWindowedNav(nav, 20, 3);
  EXPECT_GE(nav.top, 7);
  EXPECT_LE(nav.top, 9);
  nav.requestScroll(3);
  const int before = nav.top;
  golfui::syncWindowedNav(nav, 20, 3);
  EXPECT_EQ(nav.top, before + 3);
  EXPECT_EQ(nav.selected.load(), 9);
}

TEST(GolfWindowedNav, ShrinkingRowsClampsSelectionAndViewport) {
  freeink::ui::ListNav nav;
  nav.requestSelection(19);
  golfui::syncWindowedNav(nav, 20, 3);
  golfui::syncWindowedNav(nav, 2, 3);
  EXPECT_EQ(nav.selected.load(), 1);
  EXPECT_EQ(nav.top, 0);
  golfui::syncWindowedNav(nav, 0, 0);
  EXPECT_EQ(nav.inputPageRows(), 1);
  EXPECT_EQ(nav.top, 0);
}
