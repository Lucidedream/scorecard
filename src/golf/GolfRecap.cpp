#include "GolfRecap.h"

#if defined(CROSSPOINT_GOLF)

#include "GolfStats.h"

GolfRecap golfRecap(const GolfRound& round, const uint8_t slot) {
  GolfRecap recap;
  if (slot >= GolfRound::MAX_PLAYERS || !golfPlayerIsEnabled(round.players[slot]) || !golfHasPar(round)) return recap;
  const GolfPlayerScore& score = round.players[slot].score;
  const uint8_t holes = round.holeCount < GolfRound::MAX_HOLES ? round.holeCount : GolfRound::MAX_HOLES;

  uint8_t run = 0;
  for (uint8_t hole = 0; hole < holes; ++hole) {
    if (!golfHoleEntered(score, hole)) {
      run = 0;
      continue;
    }
    const int16_t toPar = golfScoreVsPar(round, score, hole);
    if (toPar < 0) ++recap.birdies;
    if (toPar == 0) ++recap.pars;
    if (recap.bestHole == GOLF_NO_HOLE || toPar < recap.bestToPar) {
      recap.bestHole = hole;
      recap.bestToPar = toPar;
    }
    if (recap.worstHole == GOLF_NO_HOLE || toPar > recap.worstToPar) {
      recap.worstHole = hole;
      recap.worstToPar = toPar;
    }
    run = toPar <= 0 ? static_cast<uint8_t>(run + 1) : 0;
    if (run > recap.runLength) {
      recap.runLength = run;
      recap.runStart = static_cast<uint8_t>(hole + 1 - run);
    }
  }
  return recap;
}

GolfPersonalBests golfPersonalBests(const GolfCareerTally& round, const GolfCareerTally& others, const bool hasPar) {
  GolfPersonalBests bests;
  if (round.rounds == 0 || others.rounds == 0) return bests;
  bests.lowestRound = round.lowestRound < others.lowestRound;
  bests.lowestNine = round.lowestNine != 0 && others.lowestNine != 0 && round.lowestNine < others.lowestNine;
  bests.fewestPutts = round.fewestPutts != 0 && others.fewestPutts != 0 && round.fewestPutts < others.fewestPutts;
  const bool comparablePar = hasPar && others.parRounds > 0;
  bests.mostPars = comparablePar && round.mostPars > others.mostPars;
  bests.bogeyFreeRun = comparablePar && round.longestBogeyFreeRun > others.longestBogeyFreeRun;
  return bests;
}

#endif
