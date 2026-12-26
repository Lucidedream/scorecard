#pragma once

#include <cstdint>

#include "GolfRound.h"

// Gross side games (CONTRACTS-V2 §50.1). Everything is derived from the stored
// scores on demand; nothing here is persisted.

struct GolfSkins {
  uint8_t won[GolfRound::MAX_PLAYERS];
  uint8_t carried;  // skins riding on the next counted hole
  uint8_t holes;    // counted holes
};

// Participants are enabled players with a score on at least one hole; all zero
// with fewer than two. A hole some participants lack counts only once finished
// (the round is archived, or a later hole has a score); they cannot win it.
GolfSkins golfSkins(const GolfRound& round, bool archived);

// 2 points for par, one more per stroke under, one less per stroke over, never
// below 0. 0 on a par-free round.
uint16_t golfStablefordPoints(const GolfRound& round, uint8_t slot);

struct GolfMatch {
  int8_t lead;        // holes up (positive) or down for the first slot
  uint8_t remaining;  // holes not counted when the match was decided or last scored
  uint8_t played;     // counted holes
};

constexpr bool golfMatchClosed(const GolfMatch& match) {
  return (match.lead < 0 ? -match.lead : match.lead) > match.remaining;
}

// Holes count only when both players have entered them, and stop counting once
// the match cannot be caught.
GolfMatch golfMatchPlay(const GolfRound& round, uint8_t slot, uint8_t opponent);
