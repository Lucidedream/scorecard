#include <gtest/gtest.h>

#include <cstring>

#include "GolfCareerStats.h"
#include "GolfPenalty.h"
#include "GolfStats.h"

namespace {

// Builds an 18-hole round, slot 0 enabled, every hole par 4 by default.
GolfRound makeRound(const char* course = "Course") {
  GolfRound round{};
  initializeGolfPlayerDefaults(round);
  round.holeCount = 18;
  golfSetTee(round.players[0], "Blue");
  snprintf(round.courseName, sizeof(round.courseName), "%s", course);
  for (uint8_t hole = 0; hole < round.holeCount; ++hole) round.par[hole] = 4;
  return round;
}

// Marks a hole entered with the given gross strokes (holeScore == strokes) and
// putt count. in100 is always >= 1 so the hole reads as entered.
void playHole(GolfRound& round, const uint8_t hole, const uint8_t strokes, const uint8_t putts = 2) {
  GolfPlayerScore& s = round.players[0].score;
  s.in100[hole] = 1;
  s.out100[hole] = strokes > 1 ? static_cast<uint8_t>(strokes - 1) : 0;
  s.putts[hole] = putts;
}

void fillMissing(GolfRound& round, const uint8_t par, const uint8_t strokes) {
  for (uint8_t hole = 0; hole < round.holeCount; ++hole) {
    if (round.players[0].score.in100[hole] == 0 && round.players[0].score.out100[hole] == 0) {
      round.par[hole] = par;
      playHole(round, hole, strokes);
    }
  }
}

void expectTalliesEqual(const GolfCareerTally& actual, const GolfCareerTally& expected) {
  EXPECT_EQ(actual.rounds, expected.rounds);
  EXPECT_EQ(actual.parRounds, expected.parRounds);
  EXPECT_EQ(actual.strokes, expected.strokes);
  EXPECT_EQ(actual.parTotal, expected.parTotal);
  EXPECT_EQ(actual.toParTotal, expected.toParTotal);
  for (uint8_t i = 0; i < 6; ++i) EXPECT_EQ(actual.dist[i], expected.dist[i]);
  for (uint8_t i = 0; i < 3; ++i) {
    EXPECT_EQ(actual.parStrokes[i], expected.parStrokes[i]);
    EXPECT_EQ(actual.parHoles[i], expected.parHoles[i]);
  }
  EXPECT_EQ(actual.scrambles, expected.scrambles);
  EXPECT_EQ(actual.scrambleChances, expected.scrambleChances);
  EXPECT_EQ(actual.sandSaves, expected.sandSaves);
  EXPECT_EQ(actual.sandSaveChances, expected.sandSaveChances);
  EXPECT_EQ(actual.puttsOnGir, expected.puttsOnGir);
  EXPECT_EQ(actual.girHoles, expected.girHoles);
  EXPECT_EQ(actual.threePuttHoles, expected.threePuttHoles);
  EXPECT_EQ(actual.holesPlayed, expected.holesPlayed);
  EXPECT_EQ(actual.lowestRound, expected.lowestRound);
  EXPECT_STREQ(actual.lowestCourse, expected.lowestCourse);
  EXPECT_EQ(actual.lowestNine, expected.lowestNine);
  EXPECT_EQ(actual.fewestPutts, expected.fewestPutts);
  EXPECT_EQ(actual.mostPars, expected.mostPars);
  EXPECT_EQ(actual.longestBogeyFreeRun, expected.longestBogeyFreeRun);
}

TEST(GolfCareerStats, IncompletePlayerDoesNotChangeAnyMetric) {
  GolfRound complete = makeRound("Complete");
  fillMissing(complete, 4, 8);
  GolfCareerTally tally{};
  golfFoldCareerRound(complete, 0, tally);
  const GolfCareerTally before = tally;

  GolfRound partial = makeRound("Partial");
  fillMissing(partial, 4, 5);
  for (uint8_t hole = 0; hole < 3; ++hole) playHole(partial, hole, 4);
  partial.players[0].score.in100[3] = 3;
  partial.players[0].score.out100[3] = 2;
  partial.players[0].score.putts[3] = 3;
  partial.players[0].score.in100[4] = 0;
  partial.players[0].score.out100[4] = 0;
  partial.players[0].score.putts[4] = 0;
  golfSetGreensideBunker(partial.players[0].score, 0, true);
  ASSERT_GT(golfScore(partial, partial.players[0].score), 72);
  golfFoldCareerRound(partial, 0, tally);
  expectTalliesEqual(tally, before);
}

TEST(GolfCareerStats, HoleCountAndSlotGates) {
  GolfCareerTally tally{};
  GolfRound nine = makeRound();
  nine.holeCount = 9;
  fillMissing(nine, 4, 4);
  golfFoldCareerRound(nine, 0, tally);
  EXPECT_EQ(tally.rounds, 0u);

  GolfRound round = makeRound();
  fillMissing(round, 4, 4);
  golfFoldCareerRound(round, 1, tally);  // slot 1 disabled
  EXPECT_EQ(tally.rounds, 0u);
  golfFoldCareerRound(round, GolfRound::MAX_PLAYERS, tally);
  EXPECT_EQ(tally.rounds, 0u);

  golfFoldCareerRound(round, 0, tally);
  EXPECT_EQ(tally.rounds, 1u);
}

TEST(GolfCareerStats, DistributionBucketsEachOutcome) {
  GolfCareerTally tally{};
  GolfRound round = makeRound();
  playHole(round, 0, 2);  // -2 eagle+
  playHole(round, 1, 3);  // -1 birdie
  playHole(round, 2, 4);  //  0 par
  playHole(round, 3, 5);  // +1 bogey
  playHole(round, 4, 6);  // +2 double
  playHole(round, 5, 7);  // +3 triple+
  playHole(round, 6, 1);  // -3 also eagle+ bucket
  playHole(round, 7, 8);  // +4 also triple+ bucket
  fillMissing(round, 0, 4);
  golfFoldCareerRound(round, 0, tally);

  EXPECT_EQ(tally.dist[0], 2u);
  EXPECT_EQ(tally.dist[1], 1u);
  EXPECT_EQ(tally.dist[2], 1u);
  EXPECT_EQ(tally.dist[3], 1u);
  EXPECT_EQ(tally.dist[4], 1u);
  EXPECT_EQ(tally.dist[5], 2u);
}

TEST(GolfCareerStats, ParTypeSumsAndCounts) {
  GolfCareerTally tally{};
  GolfRound round = makeRound();
  round.par[0] = 3;
  round.par[1] = 3;
  round.par[2] = 3;
  round.par[3] = 4;
  round.par[4] = 4;
  round.par[5] = 5;
  round.par[6] = 6;  // par 6 excluded from the by-par buckets
  playHole(round, 0, 4);
  playHole(round, 1, 3);
  playHole(round, 2, 3);
  playHole(round, 3, 5);
  playHole(round, 4, 4);
  playHole(round, 5, 6);
  playHole(round, 6, 7);
  fillMissing(round, 0, 4);
  golfFoldCareerRound(round, 0, tally);

  EXPECT_EQ(tally.parStrokes[0], 10u);  // 4 + 3 + 3
  EXPECT_EQ(tally.parHoles[0], 3u);
  EXPECT_EQ(tally.parStrokes[1], 9u);  // 5 + 4
  EXPECT_EQ(tally.parHoles[1], 2u);
  EXPECT_EQ(tally.parStrokes[2], 6u);  // 6
  EXPECT_EQ(tally.parHoles[2], 1u);
}

TEST(GolfCareerStats, ScrambleAndSandSaveSummedAcrossRounds) {
  GolfCareerTally tally{};

  GolfRound a = makeRound();
  playHole(a, 0, 4, 1);                                 // GIR missed (4-1=3 > par-2), made par -> scramble
  golfSetGreensideBunker(a.players[0].score, 0, true);  // sand-save chance + save
  playHole(a, 1, 5, 2);                                 // GIR missed, over par -> chance only
  golfSetGreensideBunker(a.players[0].score, 1, true);  // sand-save chance, no save
  fillMissing(a, 0, 4);
  golfFoldCareerRound(a, 0, tally);

  GolfRound b = makeRound("Other");
  playHole(b, 0, 4, 1);
  golfSetGreensideBunker(b.players[0].score, 0, true);
  fillMissing(b, 0, 4);
  golfFoldCareerRound(b, 0, tally);

  EXPECT_EQ(tally.scrambles, 2u);
  EXPECT_EQ(tally.scrambleChances, 3u);
  EXPECT_EQ(tally.sandSaves, 2u);
  EXPECT_EQ(tally.sandSaveChances, 3u);
}

TEST(GolfCareerStats, BogeyFreeRunBreaksOnBogey) {
  GolfCareerTally tally{};
  GolfRound round = makeRound();
  playHole(round, 0, 4);
  playHole(round, 1, 4);
  playHole(round, 2, 4);
  playHole(round, 3, 5);  // bogey breaks the run
  playHole(round, 4, 4);
  playHole(round, 5, 4);
  playHole(round, 6, 5);  // bogey ends the second run
  fillMissing(round, 4, 5);
  golfFoldCareerRound(round, 0, tally);
  EXPECT_EQ(tally.longestBogeyFreeRun, 3u);

  GolfCareerTally filled{};
  GolfRound whole = makeRound();
  for (uint8_t hole = 0; hole < 6; ++hole) playHole(whole, hole, 4);
  playHole(whole, 6, 5);
  fillMissing(whole, 4, 5);
  golfFoldCareerRound(whole, 0, filled);
  EXPECT_EQ(filled.longestBogeyFreeRun, 6u);
}

TEST(GolfCareerStats, ParFreeRoundSetsNoBogeyFreeRun) {
  GolfRound parFree = makeRound("ParFree");
  for (uint8_t hole = 0; hole < 18; ++hole) {
    parFree.par[hole] = 0;
    playHole(parFree, hole, 4);
  }
  GolfCareerTally tally{};
  golfFoldCareerRound(parFree, 0, tally);
  EXPECT_EQ(tally.longestBogeyFreeRun, 0u);

  GolfRound withPar = makeRound("WithPar");
  for (uint8_t hole = 0; hole < 3; ++hole) playHole(withPar, hole, 4);
  fillMissing(withPar, 4, 5);
  golfFoldCareerRound(withPar, 0, tally);
  golfFoldCareerRound(parFree, 0, tally);
  EXPECT_EQ(tally.longestBogeyFreeRun, 3u);
}

TEST(GolfCareerStats, RoundWithoutPuttsNeverChangesFewestPutts) {
  const auto roundWithPutts = [](const uint8_t total) {
    GolfRound round = makeRound();
    for (uint8_t hole = 0; hole < 18; ++hole) {
      const uint8_t putts = total / 18 + (hole < total % 18 ? 1 : 0);
      playHole(round, hole, 5, putts);
    }
    return round;
  };
  const uint8_t orders[][3] = {{28, 0, 34}, {0, 28, 34}, {28, 34, 0}};
  for (const auto& order : orders) {
    GolfCareerTally tally{};
    for (const uint8_t total : order) golfFoldCareerRound(roundWithPutts(total), 0, tally);
    EXPECT_EQ(tally.fewestPutts, 28u);
  }
}

TEST(GolfCareerStats, MostParsKeepsTheMax) {
  GolfCareerTally tally{};

  GolfRound r1 = makeRound();
  for (uint8_t hole = 0; hole < 5; ++hole) playHole(r1, hole, 4);
  fillMissing(r1, 4, 5);
  golfFoldCareerRound(r1, 0, tally);
  EXPECT_EQ(tally.mostPars, 5u);

  GolfRound r2 = makeRound();
  for (uint8_t hole = 0; hole < 8; ++hole) playHole(r2, hole, 4);
  fillMissing(r2, 4, 5);
  golfFoldCareerRound(r2, 0, tally);
  EXPECT_EQ(tally.mostPars, 8u);

  GolfRound r3 = makeRound();
  for (uint8_t hole = 0; hole < 3; ++hole) playHole(r3, hole, 4);
  fillMissing(r3, 4, 5);
  golfFoldCareerRound(r3, 0, tally);
  EXPECT_EQ(tally.mostPars, 8u);
}

TEST(GolfCareerStats, LowestRoundAndFewestPuttsRecords) {
  GolfCareerTally tally{};

  GolfRound alpha = makeRound("Alpha");
  for (uint8_t hole = 0; hole < 18; ++hole) playHole(alpha, hole, 5, 2);  // gross 90, 36 putts
  golfFoldCareerRound(alpha, 0, tally);

  GolfRound bravo = makeRound("Bravo");
  for (uint8_t hole = 0; hole < 18; ++hole) playHole(bravo, hole, 4, 1);  // gross 72, 18 putts
  golfFoldCareerRound(bravo, 0, tally);

  // A partial round must not set a record even though its gross is tiny.
  GolfRound partial = makeRound("Partial");
  for (uint8_t hole = 0; hole < 6; ++hole) playHole(partial, hole, 2, 0);
  golfFoldCareerRound(partial, 0, tally);

  EXPECT_EQ(tally.lowestRound, 72u);
  EXPECT_STREQ(tally.lowestCourse, "Bravo");
  EXPECT_EQ(tally.fewestPutts, 18u);
  EXPECT_EQ(tally.rounds, 2u);
}

TEST(GolfCareerStats, ParFreeRoundCountsForScoreAndRecordsButNotToPar) {
  GolfCareerTally tally{};

  GolfRound withPar = makeRound("WithPar");
  for (uint8_t hole = 0; hole < 18; ++hole) playHole(withPar, hole, 5, 2);  // gross 90, +18 to par
  golfFoldCareerRound(withPar, 0, tally);

  GolfRound parFree = makeRound("ParFree");
  for (uint8_t hole = 0; hole < 18; ++hole) {
    parFree.par[hole] = 0;
    playHole(parFree, hole, 4, 1);  // gross 72
  }
  golfFoldCareerRound(parFree, 0, tally);

  EXPECT_EQ(tally.rounds, 2u);
  EXPECT_EQ(tally.strokes, 90u + 72u);
  EXPECT_EQ(tally.parRounds, 1u);     // only the par round
  EXPECT_EQ(tally.toParTotal, 18);    // par-free round contributes nothing
  EXPECT_EQ(tally.lowestRound, 72u);  // par-free gross still a record
  EXPECT_STREQ(tally.lowestCourse, "ParFree");
}

TEST(GolfCareerStats, PuttsPerGirAndThreePutt) {
  GolfCareerTally tally{};
  GolfRound round = makeRound();
  playHole(round, 0, 4, 2);  // GIR (4-2=2 == par-2), 2 putts
  playHole(round, 1, 3, 1);  // GIR (3-1=2), 1 putt
  playHole(round, 2, 6, 3);  // not GIR, 3-putt
  fillMissing(round, 0, 4);
  golfFoldCareerRound(round, 0, tally);

  EXPECT_EQ(tally.girHoles, 2u);
  EXPECT_EQ(tally.puttsOnGir, 3u);
  EXPECT_EQ(tally.threePuttHoles, 1u);
  EXPECT_EQ(tally.holesPlayed, 18u);
}

}  // namespace
