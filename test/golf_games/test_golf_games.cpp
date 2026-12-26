#include <gtest/gtest.h>

#include <initializer_list>

#include "GolfGames.h"
#include "GolfPenalty.h"
#include "GolfRecap.h"
#include "GolfStats.h"

namespace {

GolfRound makeRound(const uint8_t players, const uint8_t holes = 9) {
  GolfRound round{};
  round.holeCount = holes;
  for (uint8_t hole = 0; hole < holes; ++hole) round.par[hole] = 4;
  for (uint8_t slot = 0; slot < players; ++slot) golfSetTee(round.players[slot], "Blue");
  return round;
}

void play(GolfRound& round, const uint8_t slot, const std::initializer_list<uint8_t> strokes) {
  uint8_t hole = 0;
  for (const uint8_t count : strokes) round.players[slot].score.out100[hole++] = count;
}

}  // namespace

TEST(GolfSkins, TiedHolesCarryToTheNextOutrightWinner) {
  GolfRound round = makeRound(3);
  play(round, 0, {4, 4, 3, 5});
  play(round, 1, {4, 4, 4, 5});
  play(round, 2, {5, 5, 4, 5});

  const GolfSkins skins = golfSkins(round, false);
  EXPECT_EQ(skins.won[0], 3);
  EXPECT_EQ(skins.won[1], 0);
  EXPECT_EQ(skins.carried, 1);
  EXPECT_EQ(skins.holes, 4);
}

TEST(GolfSkins, APickedUpHoleCountsOnceALaterHoleHasAScore) {
  GolfRound round = makeRound(2);
  play(round, 0, {5, 4});
  play(round, 1, {0, 4});

  const GolfSkins skins = golfSkins(round, false);
  EXPECT_EQ(skins.won[0], 1);
  EXPECT_EQ(skins.won[1], 0);
  EXPECT_EQ(skins.holes, 2);
  EXPECT_EQ(skins.carried, 1);
}

TEST(GolfSkins, AMissingScoreOnTheLatestHoleCountsOnlyWhenArchived) {
  GolfRound round = makeRound(2);
  play(round, 0, {4, 5});
  play(round, 1, {5, 0});

  const GolfSkins live = golfSkins(round, false);
  EXPECT_EQ(live.won[0], 1);
  EXPECT_EQ(live.holes, 1);

  const GolfSkins archived = golfSkins(round, true);
  EXPECT_EQ(archived.won[0], 2);
  EXPECT_EQ(archived.holes, 2);
}

TEST(GolfSkins, ATieBetweenTheRemainingPlayersCarries) {
  GolfRound round = makeRound(3);
  play(round, 0, {4, 3});
  play(round, 1, {4, 4});
  play(round, 2, {0, 5});

  const GolfSkins skins = golfSkins(round, false);
  EXPECT_EQ(skins.won[0], 2);
  EXPECT_EQ(skins.won[1], 0);
  EXPECT_EQ(skins.won[2], 0);
  EXPECT_EQ(skins.holes, 2);
}

TEST(GolfSkins, AHoleNobodyEnteredAddsNothing) {
  GolfRound round = makeRound(2);
  play(round, 0, {4, 0, 3});
  play(round, 1, {4, 0, 4});

  const GolfSkins skins = golfSkins(round, true);
  EXPECT_EQ(skins.won[0], 2);
  EXPECT_EQ(skins.holes, 2);
  EXPECT_EQ(skins.carried, 0);
}

TEST(GolfSkins, APlayerWithoutAnyScoreNeitherBlocksNorTakesPart) {
  GolfRound round = makeRound(3);
  play(round, 0, {3, 4});
  play(round, 1, {4, 3});

  const GolfSkins skins = golfSkins(round, false);
  EXPECT_EQ(skins.won[0], 1);
  EXPECT_EQ(skins.won[1], 1);
  EXPECT_EQ(skins.won[2], 0);
  EXPECT_EQ(skins.holes, 2);

  GolfRound alone = makeRound(2);
  play(alone, 0, {3, 4});
  EXPECT_EQ(golfSkins(alone, true).won[0], 0);
  EXPECT_EQ(golfSkins(alone, true).holes, 0);
}

TEST(GolfSkins, NeedsTwoPlayers) {
  GolfRound round = makeRound(1);
  play(round, 0, {3, 4});
  EXPECT_EQ(golfSkins(round, false).won[0], 0);
  EXPECT_EQ(golfSkins(round, false).holes, 0);
}

TEST(GolfStableford, ScoresEachEnteredHoleAgainstPar) {
  GolfRound round = makeRound(1);
  play(round, 0, {2, 3, 4, 5, 6, 9});
  EXPECT_EQ(golfStablefordPoints(round, 0), 4 + 3 + 2 + 1 + 0 + 0);

  round.par[8] = 0;
  EXPECT_EQ(golfStablefordPoints(round, 0), 0);
}

TEST(GolfMatchPlay, ClosesWhenTheLeadCannotBeCaughtAndIgnoresLaterHoles) {
  GolfRound round = makeRound(2);
  play(round, 0, {3, 3, 3, 3, 3, 4, 4, 9, 9});
  play(round, 1, {4, 4, 4, 4, 4, 4, 4, 3, 3});

  const GolfMatch match = golfMatchPlay(round, 0, 1);
  EXPECT_EQ(match.lead, 5);
  EXPECT_EQ(match.remaining, 4);
  EXPECT_TRUE(golfMatchClosed(match));
  EXPECT_EQ(golfMatchPlay(round, 1, 0).lead, -5);
}

TEST(GolfMatchPlay, OpenMatchCountsOnlySharedHoles) {
  GolfRound round = makeRound(2);
  play(round, 0, {3, 4, 4});
  play(round, 1, {4, 0, 4});

  const GolfMatch match = golfMatchPlay(round, 0, 1);
  EXPECT_EQ(match.lead, 1);
  EXPECT_EQ(match.played, 2);
  EXPECT_EQ(match.remaining, 7);
  EXPECT_FALSE(golfMatchClosed(match));
}

TEST(GolfRecapTest, FindsBestWorstAndLongestParRun) {
  GolfRound round = makeRound(1);
  play(round, 0, {5, 4, 3, 4, 7, 3, 4, 0, 4});

  const GolfRecap recap = golfRecap(round, 0);
  EXPECT_EQ(recap.birdies, 2);
  EXPECT_EQ(recap.pars, 4);
  EXPECT_EQ(recap.bestHole, 2);
  EXPECT_EQ(recap.bestToPar, -1);
  EXPECT_EQ(recap.worstHole, 4);
  EXPECT_EQ(recap.worstToPar, 3);
  EXPECT_EQ(recap.runStart, 1);
  EXPECT_EQ(recap.runLength, 3);
}

TEST(GolfRecapTest, IsEmptyWithoutParOrScores) {
  GolfRound round = makeRound(1);
  EXPECT_EQ(golfRecap(round, 0).bestHole, GOLF_NO_HOLE);
  play(round, 0, {4});
  round.par[0] = 0;
  EXPECT_EQ(golfRecap(round, 0).bestHole, GOLF_NO_HOLE);
}

TEST(GolfGames, RecapAndSideGamesUseTheSamePenaltyInclusiveScoreAsTheCard) {
  GolfRound round = makeRound(2);
  play(round, 0, {3, 2});
  play(round, 1, {4, 4});
  auto& score = round.players[0].score;
  golfAppendPenalty(score, 1, GolfField::Out100, GolfPenaltyKind::Ob);
  ASSERT_EQ(golfHoleScore(round, score, 1), 5);
  const auto recap = golfRecap(round, 0);
  EXPECT_EQ(recap.bestHole, 0);
  EXPECT_EQ(recap.worstHole, 1);
  EXPECT_EQ(recap.worstToPar, 1);
  EXPECT_EQ(golfStablefordPoints(round, 0), 4);
  EXPECT_EQ(golfMatchPlay(round, 0, 1).lead, 0);
  EXPECT_EQ(golfSkins(round, false).won[1], 1);
}

TEST(GolfPersonalBestsTest, RequiresBeatingEveryOtherRound) {
  GolfCareerTally current{};
  current.rounds = 1;
  current.lowestRound = 80;
  current.lowestNine = 39;
  current.fewestPutts = 30;
  current.mostPars = 9;
  current.longestBogeyFreeRun = 5;
  GolfCareerTally others{};
  EXPECT_FALSE(golfPersonalBests(current, others, true).any());

  others.rounds = 3;
  others.parRounds = 3;
  others.lowestRound = 81;
  others.lowestNine = 39;
  others.fewestPutts = 29;
  others.mostPars = 8;
  others.longestBogeyFreeRun = 5;

  const GolfPersonalBests bests = golfPersonalBests(current, others, true);
  EXPECT_TRUE(bests.lowestRound);
  EXPECT_FALSE(bests.lowestNine);
  EXPECT_FALSE(bests.fewestPutts);
  EXPECT_TRUE(bests.mostPars);
  EXPECT_FALSE(bests.bogeyFreeRun);
  EXPECT_FALSE(golfPersonalBests(current, others, false).mostPars);
}

TEST(GolfPersonalBestsTest, ParRecordsNeedAnotherRoundWithPars) {
  GolfCareerTally current{};
  current.rounds = 1;
  current.lowestRound = 80;
  current.mostPars = 9;
  current.longestBogeyFreeRun = 5;
  GolfCareerTally others{};
  others.rounds = 2;
  others.lowestRound = 90;

  const GolfPersonalBests parFree = golfPersonalBests(current, others, true);
  EXPECT_TRUE(parFree.lowestRound);
  EXPECT_FALSE(parFree.mostPars);
  EXPECT_FALSE(parFree.bogeyFreeRun);

  others.parRounds = 1;  // a real 0 from a round with pars can be beaten
  const GolfPersonalBests withPar = golfPersonalBests(current, others, true);
  EXPECT_TRUE(withPar.mostPars);
  EXPECT_TRUE(withPar.bogeyFreeRun);
}
