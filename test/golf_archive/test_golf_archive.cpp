#include <ArduinoJson.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include "GolfCareerScan.h"
#include "GolfCsv.h"
#include "GolfPenalty.h"
#include "GolfRoundFile.h"
#include "GolfRoundStore.h"
#include "GolfStats.h"
#include "GolfTrendsScan.h"
#include "RoundArchive.h"

namespace {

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
