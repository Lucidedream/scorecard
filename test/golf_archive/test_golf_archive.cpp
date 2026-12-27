#include <ArduinoJson.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include "GolfCareerScan.h"
#include "GolfCsv.h"
#include "GolfMajorsScan.h"
#include "GolfPenalty.h"
#include "GolfRoundFile.h"
#include "GolfRoundStore.h"
#include "GolfStats.h"
#include "GolfTrendsScan.h"
#include "RoundArchive.h"

namespace {

bool golfScanMajors(uint8_t slot, uint16_t today, GolfMajors& result) {
  GolfMajorsScan scan(slot, today);
  auto step = GolfMajorsScan::Step::Reading;
  while (step == GolfMajorsScan::Step::Reading) step = scan.advance(result);
  return step == GolfMajorsScan::Step::Ready;
}

int indexOpens = 0;
int indexReads = 0;
int failIndexReadAt = 0;

bool countIndexAccess(const char* operation, const char* path, const char*) {
  if (strcmp(path, "/golf/rounds/index.csv") != 0) return false;
  if (strcmp(operation, "open") == 0) ++indexOpens;
  if (strcmp(operation, "read") == 0) {
    ++indexReads;
    return indexReads == failIndexReadAt;
  }
  return false;
}

class GolfTrendsArchiveTest : public ::testing::Test {
 protected:
  void SetUp() override {
    golfTestStorageRoot =
        std::filesystem::temp_directory_path() /
        (std::string("crosspoint-trends-synthetic-") + ::testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::remove_all(golfTestStorageRoot);
    std::filesystem::create_directories(golfTestStorageRoot / "golf");
    ASSERT_TRUE(GOLF_ROUND_STORE.clear());
  }

  void TearDown() override {
    golfStorageFault = nullptr;
    failIndexReadAt = 0;
    GOLF_ROUND_STORE.clear();
    std::filesystem::remove_all(golfTestStorageRoot);
  }

  GolfRound round(bool partial) {
    GolfRound value{};
    initializeGolfPlayerDefaults(value);
    strcpy(value.courseName, "Synthetic course");
    value.holeCount = 18;
    for (uint8_t slot : {0, 2}) {
      golfSetTee(value.players[slot], "Blue");
      for (uint8_t hole = 0; hole < 18; ++hole) {
        value.par[hole] = 4;
        value.players[slot].score.in100[hole] = 2;
        value.players[slot].score.out100[hole] = 3;
        value.players[slot].score.putts[hole] = 2;
        golfSetFairwayState(value.players[slot].score, hole, GolfFairwayState::Hit);
      }
    }
    if (partial) {
      value.players[0].score.in100[7] = 0;
      value.players[0].score.out100[7] = 0;
      value.players[0].score.putts[7] = 0;
    }
    return value;
  }

  // Real edits preserve the file's play date. Seed a historical file before rebuilding its index rows.
  void setPlayDate(const char* name, GolfRound& group, const char* date) {
    ASSERT_TRUE(golfParseDate(date, group.dateYmd));
    const auto path = golfTestStorageRoot / "golf/rounds" / name;
    JsonDocument doc;
    {
      std::ifstream input(path);
      ASSERT_FALSE(deserializeJson(doc, input));
    }
    doc["date"] = date;
    {
      std::ofstream output(path, std::ios::trunc);
      ASSERT_GT(serializeJson(doc, output), 0u);
    }
    ASSERT_EQ(RoundArchive::replace(name, group), RoundArchiveResult::Complete);
  }

  GolfTrendStats scan(uint8_t slot, uint8_t* historyCount = nullptr) {
    GolfHistoryReader history;
    EXPECT_TRUE(history.reset(slot));
    std::ifstream file(golfTestStorageRoot / "golf/rounds/index.csv", std::ios::binary);
    EXPECT_TRUE(file.is_open());
    const std::string contents{std::istreambuf_iterator<char>(file), {}};
    history.feed(contents.data(), contents.size());
    history.finish();
    if (historyCount) *historyCount = history.count();
    GolfTrendsScanScratch scratch{};
    GolfTrendStats result{};
    EXPECT_TRUE(golfScanTrends(history, scratch, result));
    return result;
  }
};

void expectTrendStatsEqual(const GolfTrendStats& actual, const GolfTrendStats& expected) {
  EXPECT_EQ(actual.rounds, expected.rounds);
  EXPECT_EQ(actual.showsToPar, expected.showsToPar);
  EXPECT_EQ(actual.best, expected.best);
  EXPECT_EQ(actual.worst, expected.worst);
  EXPECT_EQ(actual.scoringAverageTenths, expected.scoringAverageTenths);
  EXPECT_EQ(actual.toParAverageTenths, expected.toParAverageTenths);
  EXPECT_EQ(actual.puttsAverageTenths, expected.puttsAverageTenths);
  EXPECT_EQ(actual.longAverageTenths, expected.longAverageTenths);
  EXPECT_EQ(actual.shortAverageTenths, expected.shortAverageTenths);
  EXPECT_EQ(actual.puttingAverageTenths, expected.puttingAverageTenths);
  EXPECT_EQ(actual.longPercentTenths, expected.longPercentTenths);
  EXPECT_EQ(actual.shortPercentTenths, expected.shortPercentTenths);
  EXPECT_EQ(actual.puttingPercentTenths, expected.puttingPercentTenths);
  EXPECT_EQ(actual.penaltyPercentTenths, expected.penaltyPercentTenths);
  EXPECT_EQ(actual.penaltyRounds, expected.penaltyRounds);
  EXPECT_EQ(actual.showsPenalties, expected.showsPenalties);
  EXPECT_EQ(actual.hazardsAverageTenths, expected.hazardsAverageTenths);
  EXPECT_EQ(actual.obsAverageTenths, expected.obsAverageTenths);
  EXPECT_EQ(actual.penaltyStrokesAverageTenths, expected.penaltyStrokesAverageTenths);
  EXPECT_EQ(actual.firPercentTenths, expected.firPercentTenths);
  EXPECT_EQ(actual.girPercentTenths, expected.girPercentTenths);
  EXPECT_EQ(actual.firRounds, expected.firRounds);
  EXPECT_EQ(actual.girRounds, expected.girRounds);
  EXPECT_EQ(actual.showsFir, expected.showsFir);
  EXPECT_EQ(actual.showsGir, expected.showsGir);
}

TEST_F(GolfTrendsArchiveTest, ClubhousePreviewDoesNotRetainMarkersOrReplaceLiveState) {
  auto& store = GOLF_ROUND_STORE;
  const auto path = golfTestStorageRoot / "golf/state.json";
  auto live = round(false);
  live.currentPlayer = 2;
  live.currentHole = 6;
  store.setRound(live);
  ASSERT_TRUE(store.saveToFile());
  std::filesystem::rename(path, path.string() + ".saved");
  store.setRound(round(true));

  EXPECT_FALSE(store.previewLiveRound());
  std::ofstream(path) << R"({"archivedAs":"round-0001.json"})";
  EXPECT_FALSE(store.previewLiveRound());
  EXPECT_FALSE(store.isArchived());
  std::filesystem::rename(path.string() + ".saved", path);
  const auto preview = store.previewLiveRound();
  ASSERT_TRUE(preview);
  EXPECT_EQ(preview->currentHole, 6);
  EXPECT_EQ(preview->currentPlayer, 2);
  EXPECT_EQ(golfScore(*preview, preview->players[2].score), 90);
  EXPECT_EQ(store.getRound().currentHole, 0);
  ASSERT_TRUE(store.loadFromFile());
  EXPECT_TRUE(std::filesystem::exists(path));
  EXPECT_EQ(store.getRound().currentHole, 6);

  JsonDocument doc;
  store.toJson(doc);
  doc["editOf"] = "round-0002.json";
  std::ofstream edit(path);
  serializeJson(doc, edit);
  edit.close();
  EXPECT_FALSE(store.previewLiveRound());
  EXPECT_FALSE(store.isEditing());
  std::ofstream(path) << "{broken";
  EXPECT_FALSE(store.previewLiveRound());
  EXPECT_EQ(store.getRound().currentHole, 6);
}

TEST_F(GolfTrendsArchiveTest, CompletionIsPerPlayerAndRecheckedAfterEditAndDetailLoss) {
  GolfRound complete = round(false);
  char name[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  ASSERT_EQ(RoundArchive::archive(complete), RoundArchiveResult::Complete);
  ASSERT_EQ(RoundArchive::archive(complete), RoundArchiveResult::Complete);
  const GolfTrendStats baseline = scan(0);
  ASSERT_EQ(baseline.rounds, 2);
  ASSERT_TRUE(baseline.showsPenalties);
  ASSERT_TRUE(baseline.showsFir);
  ASSERT_TRUE(baseline.showsGir);

  GolfRound partial = round(true);
  for (uint8_t hole = 0; hole < 18; ++hole) {
    if (hole == 7) continue;
    partial.players[0].score.in100[hole] = 3;
    partial.players[0].score.out100[hole] = 6;
    partial.players[0].score.putts[hole] = 1;
    golfSetFairwayState(partial.players[0].score, hole, GolfFairwayState::Missed);
  }
  ASSERT_EQ(golfAppendPenalty(partial.players[0].score, 0, GolfField::Out100, GolfPenaltyKind::Hazard),
            GolfPenaltyMutationStatus::Changed);
  ASSERT_EQ(golfAppendPenalty(partial.players[0].score, 0, GolfField::Out100, GolfPenaltyKind::Ob),
            GolfPenaltyMutationStatus::Changed);
  ASSERT_GT(golfScore(partial, partial.players[0].score), 72);
  ASSERT_EQ(RoundArchive::archive(partial, name), RoundArchiveResult::Complete);
  uint8_t historyCount = 0;
  expectTrendStatsEqual(scan(0, &historyCount), baseline);
  EXPECT_EQ(historyCount, 3);
  EXPECT_EQ(scan(2).rounds, 3);

  partial.players[0].score.in100[7] = 2;
  partial.players[0].score.out100[7] = 3;
  partial.players[0].score.putts[7] = 2;
  ASSERT_EQ(RoundArchive::replace(name, partial), RoundArchiveResult::Complete);
  const GolfTrendStats edited = scan(0);
  EXPECT_EQ(edited.rounds, 3);
  EXPECT_EQ(edited.penaltyRounds, 3);
  EXPECT_EQ(edited.firRounds, 3);
  EXPECT_EQ(edited.girRounds, 3);
  EXPECT_NE(edited.scoringAverageTenths, baseline.scoringAverageTenths);
  EXPECT_NE(edited.penaltyStrokesAverageTenths, baseline.penaltyStrokesAverageTenths);
  EXPECT_NE(edited.firPercentTenths, baseline.firPercentTenths);

  const auto path = golfTestStorageRoot / "golf/rounds" / name;
  {
    JsonDocument legacy;
    std::ifstream input(path);
    ASSERT_FALSE(deserializeJson(legacy, input));
    input.close();
    legacy["v"] = 4;
    for (JsonObject player : legacy["players"].as<JsonArray>()) {
      player.remove("fairways");
      player.remove("bunkers");
    }
    std::ofstream output(path, std::ios::trunc);
    ASSERT_GT(serializeJson(legacy, output), 0u);
  }
  expectTrendStatsEqual(scan(0), edited);
  {
    std::ofstream corrupt(path, std::ios::trunc);
    corrupt << "{";
  }
  expectTrendStatsEqual(scan(0), baseline);
  ASSERT_TRUE(std::filesystem::remove(path));
  expectTrendStatsEqual(scan(0), baseline);
}

TEST_F(GolfTrendsArchiveTest, PartialRoundCannotTriggerDisplayThresholds) {
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  ASSERT_EQ(RoundArchive::archive(round(true)), RoundArchiveResult::Complete);
  const GolfTrendStats stats = scan(0);
  EXPECT_EQ(stats.rounds, 1);
  EXPECT_FALSE(stats.enoughRounds());
  EXPECT_EQ(stats.penaltyRounds, 1);
  EXPECT_FALSE(stats.showsPenalties);
  EXPECT_EQ(stats.firRounds, 1);
  EXPECT_FALSE(stats.showsFir);
  EXPECT_EQ(stats.girRounds, 1);
  EXPECT_FALSE(stats.showsGir);
}

TEST_F(GolfTrendsArchiveTest, NewestFiftySelectedRowsAreChosenBeforeCompletionFilter) {
  char partialName[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  ASSERT_EQ(RoundArchive::archive(round(true), partialName), RoundArchiveResult::Complete);
  std::ifstream input(golfTestStorageRoot / "golf/rounds/index.csv", std::ios::binary);
  std::string header, complete0, complete2, partial0, partial2;
  std::getline(input, header);
  std::getline(input, complete0);
  std::getline(input, complete2);
  std::getline(input, partial0);
  std::getline(input, partial2);
  ASSERT_FALSE(partial2.empty());
  input.close();
  {
    std::ofstream output(golfTestStorageRoot / "golf/rounds/index.csv", std::ios::binary | std::ios::trunc);
    output << header << '\n' << complete0 << '\n' << complete2 << '\n';
    output << "malformed,row\n" << std::string(GOLF_CSV_ROW_BUFFER_SIZE + 10, 'x') << '\n';
    for (int i = 0; i < 50; ++i) output << partial0 << '\n' << partial2 << '\n';
    output << complete0;
  }
  uint8_t count = 0;
  indexOpens = 0;
  indexReads = 0;
  golfStorageFault = countIndexAccess;
  EXPECT_EQ(scan(0, &count).rounds, 0);
  EXPECT_EQ(indexOpens, 1);
  const auto fileSize = std::filesystem::file_size(golfTestStorageRoot / "golf/rounds/index.csv");
  EXPECT_EQ(indexReads, static_cast<int>((fileSize + 127) / 128));
  golfStorageFault = nullptr;
  EXPECT_EQ(count, 50);
  EXPECT_EQ(scan(2).rounds, 50);
}

TEST_F(GolfTrendsArchiveTest, CareerScanExcludesCurrentArchiveWithoutReopeningIndexPerRound) {
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  ASSERT_EQ(RoundArchive::archive(round(true)), RoundArchiveResult::Complete);
  auto current = round(false);
  current.players[0].score.out100[0] = 1;
  char filename[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  ASSERT_EQ(RoundArchive::archive(current, filename), RoundArchiveResult::Complete);

  GolfCareerScanScratch scratch{};
  GolfCareerTally others{};
  indexOpens = 0;
  golfStorageFault = countIndexAccess;
  ASSERT_TRUE(RoundArchive::recoverIndex(scratch.recovery));
  const int recoveryOpens = indexOpens;
  indexOpens = 0;
  ASSERT_TRUE(golfScanCareer(scratch, 0, filename, others, nullptr, nullptr));
  EXPECT_EQ(indexOpens, recoveryOpens + 1);
  EXPECT_EQ(others.rounds, 1);
  EXPECT_EQ(others.lowestRound, 90);

  GolfCareerTally otherPlayer{};
  ASSERT_TRUE(golfScanCareer(scratch, 2, filename, otherPlayer, nullptr, nullptr));
  EXPECT_EQ(otherPlayer.rounds, 2);
}

TEST_F(GolfTrendsArchiveTest, MajorStampsArePerSlotAndRecomputedAfterEditsAndDeletion) {
  GolfRound group = round(true);
  char name[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  uint16_t committed = 0;
  ASSERT_EQ(RoundArchive::archive(group, name, &committed), RoundArchiveResult::Complete);
  GolfRound saved{};
  ASSERT_TRUE(loadGolfRoundFile(("/golf/rounds/" + std::string(name)).c_str(), saved));
  EXPECT_EQ(committed, saved.dateYmd);
  setPlayDate(name, group, "2026-04-06");
  GolfMajors stamps{};
  ASSERT_TRUE(golfScanMajors(0, group.dateYmd, stamps));
  EXPECT_EQ(stamps.earned(), 0);
  ASSERT_TRUE(golfScanMajors(2, group.dateYmd, stamps));
  EXPECT_EQ(stamps.earned(), 1);
  EXPECT_EQ(stamps.latest[0].strokes, 90);
  group.players[0].score.in100[7] = 2;
  group.players[0].score.out100[7] = 3;
  ASSERT_EQ(RoundArchive::replace(name, group), RoundArchiveResult::Complete);
  ASSERT_TRUE(golfScanMajors(0, group.dateYmd, stamps));
  EXPECT_EQ(stamps.earned(), 1);
  ASSERT_TRUE(RoundArchive::removePlayer(name, 0));
  ASSERT_TRUE(golfScanMajors(0, group.dateYmd, stamps));
  EXPECT_EQ(stamps.earned(), 0);
  ASSERT_TRUE(golfScanMajors(2, group.dateYmd, stamps));
  EXPECT_EQ(stamps.earned(), 1);
}

TEST_F(GolfTrendsArchiveTest, CareerSlamIncludesOlderNinesAndKeepsLatestVerifiedScore) {
  char name[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  auto add = [&](const char* date, bool nine) {
    auto group = round(false);
    if (nine) {
      group.holeCount = 9;
      group.nines[1] = GOLF_NO_NINE;
    }
    ASSERT_EQ(RoundArchive::archive(group, name), RoundArchiveResult::Complete);
    setPlayDate(name, group, date);
  };
  add("2023-04-09", true);
  add("2024-05-13", false);
  add("2025-06-15", true);
  add("2026-07-16", false);
  add("2026-07-19", true);
  const std::string lastOpen = name;
  add("2026-07-20", false);
  const auto path = golfTestStorageRoot / "golf/rounds/index.csv";
  std::ifstream input(path, std::ios::binary);
  std::string row, last;
  while (std::getline(input, row)) {
    GolfIndexRow parsed{};
    if (golfParseIndexRow(row.c_str(), parsed) && parsed.playerSlot == 0) last = row;
  }
  input.close();
  ASSERT_FALSE(last.empty());
  {
    std::ofstream output(path, std::ios::app | std::ios::binary);
    for (int i = 0; i < 50; ++i) output << last << '\n';
  }
  uint16_t today = 0;
  ASSERT_TRUE(golfParseDate("2026-12-27", today));
  GolfMajors stamps{};
  ASSERT_TRUE(golfScanMajors(0, today, stamps));
  ASSERT_EQ(stamps.earned(), 4);
  EXPECT_EQ(stamps.latest[0].holes, 9);
  EXPECT_EQ(stamps.latest[3].strokes, 45);
  EXPECT_FALSE(stamps.skipped);
  std::filesystem::remove(golfTestStorageRoot / "golf/rounds" / lastOpen);
  ASSERT_TRUE(golfScanMajors(0, today, stamps));
  EXPECT_TRUE(stamps.skipped);
  EXPECT_EQ(stamps.latest[3].strokes, 90);
}

TEST_F(GolfTrendsArchiveTest, MajorScanNeverPublishesAPartialCollectionOnReadFailure) {
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  GolfMajors stamps{};
  stamps.latest[1].dateYmd = 123;
  indexReads = 0;
  failIndexReadAt = 1;
  golfStorageFault = countIndexAccess;
  EXPECT_FALSE(golfScanMajors(0, golfToday(), stamps));
  EXPECT_EQ(stamps.latest[1].dateYmd, 123);
}

TEST_F(GolfTrendsArchiveTest, MajorScanCanBeCancelledAndDirectoryFailureIsNotAnEmptyCollection) {
  GolfIndexMigrator recovery{};
  EXPECT_TRUE(RoundArchive::recoverIndex(recovery));
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  GolfMajors result{};
  result.latest[0].dateYmd = 123;
  {
    indexReads = 0;
    golfStorageFault = countIndexAccess;
    GolfMajorsScan scan(0, golfToday());
    EXPECT_EQ(scan.advance(result), GolfMajorsScan::Step::Reading);
    EXPECT_EQ(indexReads, 1);
  }
  EXPECT_EQ(result.latest[0].dateYmd, 123);
  golfStorageFault = [](const char* op, const char* path, const char*) {
    return strcmp(op, "open") == 0 && strcmp(path, "/golf/rounds") == 0;
  };
  EXPECT_FALSE(RoundArchive::recoverIndex(recovery));
  EXPECT_FALSE(golfScanMajors(GolfRound::NO_PLAYER, golfToday(), result));
  golfStorageFault = nullptr;
  std::ofstream(golfTestStorageRoot / "golf/rounds/index.csv", std::ios::app) << "incomplete";
  EXPECT_FALSE(golfScanMajors(0, golfToday(), result));
  EXPECT_EQ(result.latest[0].dateYmd, 123);
}

TEST_F(GolfTrendsArchiveTest, IndexReadFailureDoesNotPublishPartialResults) {
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  std::ifstream input(golfTestStorageRoot / "golf/rounds/index.csv", std::ios::binary);
  const std::string contents{std::istreambuf_iterator<char>(input), {}};
  GolfHistoryReader history;
  ASSERT_TRUE(history.reset(0));
  history.feed(contents.data(), contents.size());
  history.finish();
  GolfTrendsScanScratch scratch{};
  GolfTrendStats result{};
  result.rounds = 9;
  indexReads = 0;
  failIndexReadAt = 3;
  golfStorageFault = countIndexAccess;
  EXPECT_FALSE(golfScanTrends(history, scratch, result));
  EXPECT_EQ(indexReads, 3);
  EXPECT_EQ(result.rounds, 9);
}

TEST_F(GolfTrendsArchiveTest, ChangedIndexDoesNotPublishPartialResults) {
  ASSERT_EQ(RoundArchive::archive(round(false)), RoundArchiveResult::Complete);
  const auto path = golfTestStorageRoot / "golf/rounds/index.csv";
  std::ifstream input(path, std::ios::binary);
  const std::string contents{std::istreambuf_iterator<char>(input), {}};
  GolfHistoryReader history;
  ASSERT_TRUE(history.reset(0));
  history.feed(contents.data(), contents.size());
  history.finish();
  input.close();
  {
    std::ofstream output(path, std::ios::binary | std::ios::app);
    output << contents.substr(contents.find('\n') + 1);
  }
  GolfTrendsScanScratch scratch{};
  GolfTrendStats result{};
  result.rounds = 9;
  EXPECT_FALSE(golfScanTrends(history, scratch, result));
  EXPECT_EQ(result.rounds, 9);
}

}  // namespace

TEST(GolfArchive, FinishReloadKeepsFairwayStatesAndIndexDenominator) {
  golfTestStorageRoot = std::filesystem::temp_directory_path() / "crosspoint-archive-fairways-synthetic";
  std::filesystem::remove_all(golfTestStorageRoot);
  std::filesystem::create_directories(golfTestStorageRoot / "golf");
  ASSERT_TRUE(GOLF_ROUND_STORE.clear());
  GolfRound round{};
  initializeGolfPlayerDefaults(round);
  strcpy(round.courseName, "Synthetic fairway test");
  round.holeCount = 9;
  round.nines[1] = GOLF_NO_NINE;
  golfSetTee(round.players[0], "Blue");
  for (int hole = 0; hole < 9; ++hole) {
    round.par[hole] = 4;
    round.players[0].score.in100[hole] = 3;
    round.players[0].score.out100[hole] = 1;
    round.players[0].score.putts[hole] = 2;
  }
  golfSetFairwayState(round.players[0].score, 0, GolfFairwayState::Hit);
  golfSetFairwayState(round.players[0].score, 1, GolfFairwayState::Missed);
  ASSERT_EQ(golfFairwaysAnswered(round, round.players[0].score), 2);
  GOLF_ROUND_STORE.setRound(round);
  ASSERT_TRUE(GOLF_ROUND_STORE.saveToFile());
  char filename[GOLF_ROUND_FILENAME_BUFFER_SIZE];
  ASSERT_EQ(RoundArchive::archive(round, filename), RoundArchiveResult::Complete);
  GolfRound loaded{};
  ASSERT_TRUE(loadGolfRoundFile((std::string("/golf/rounds/") + filename).c_str(), loaded));
  EXPECT_EQ(golfFairwayState(loaded.players[0].score, 0), GolfFairwayState::Hit);
  EXPECT_EQ(golfFairwayState(loaded.players[0].score, 1), GolfFairwayState::Missed);
  EXPECT_EQ(golfFairwayState(loaded.players[0].score, 2), GolfFairwayState::None);
  EXPECT_EQ(golfFairwaysAnswered(loaded, loaded.players[0].score), 2);
  GolfIndexRow recomputed{};
  ASSERT_TRUE(golfMakeIndexRow(loaded, 0, filename, true, recomputed));
  std::ifstream index(golfTestStorageRoot / "golf/rounds/index.csv");
  std::string line;
  std::getline(index, line);
  std::getline(index, line);
  if (!line.empty() && line.back() == '\r') line.pop_back();
  GolfIndexRow archived{};
  ASSERT_TRUE(golfParseIndexRow(line.c_str(), archived));
  EXPECT_EQ(archived.fairwayHoles, 2);
  EXPECT_EQ(recomputed.fairwayHoles, archived.fairwayHoles);
  EXPECT_EQ(recomputed.fairways, archived.fairways);
  std::filesystem::remove_all(golfTestStorageRoot);
}
