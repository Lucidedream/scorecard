#include <HalStorage.h>
#include <gtest/gtest.h>

#include "GolfCsv.h"
#include "GolfPenalty.h"
#include "GolfRoundFile.h"
#include "GolfRoundStore.h"
#include "GolfStats.h"
#include "RoundArchive.h"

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
