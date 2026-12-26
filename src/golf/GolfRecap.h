#pragma once

#include <cstdint>

#include "GolfCareerStats.h"
#include "GolfRound.h"

// Single-round highlights for one player (CONTRACTS-V2 §50.2). Pure.

inline constexpr uint8_t GOLF_NO_HOLE = UINT8_MAX;

struct GolfRecap {
  uint8_t birdies = 0;  // holes under par
  uint8_t pars = 0;
  uint8_t bestHole = GOLF_NO_HOLE;  // round-relative, first one on a tie
  uint8_t worstHole = GOLF_NO_HOLE;
  int16_t bestToPar = 0;
  int16_t worstToPar = 0;
  uint8_t runStart = 0;  // longest run of consecutive holes at par or better
  uint8_t runLength = 0;
};

// All empty on a par-free round, a disabled slot, or before any hole is entered.
GolfRecap golfRecap(const GolfRound& round, uint8_t slot);

struct GolfPersonalBests {
  bool lowestRound = false;
  bool lowestNine = false;
  bool fewestPutts = false;
  bool mostPars = false;
  bool bogeyFreeRun = false;

  bool any() const { return lowestRound || lowestNine || fewestPutts || mostPars || bogeyFreeRun; }
};

// `round` is the tally of this round alone, `others` of every other round. A
// record must beat every other round; ties and a first round do not count.
// Par-based records also need `hasPar` and another round with pars.
GolfPersonalBests golfPersonalBests(const GolfCareerTally& round, const GolfCareerTally& others, bool hasPar);
