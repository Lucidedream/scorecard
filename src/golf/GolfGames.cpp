#include "GolfGames.h"

#if defined(CROSSPOINT_GOLF)

#include "GolfStats.h"

namespace {

uint8_t holesInRound(const GolfRound& round) {
  return round.holeCount < GolfRound::MAX_HOLES ? round.holeCount : GolfRound::MAX_HOLES;
}

}  // namespace

GolfSkins golfSkins(const GolfRound& round, const bool archived) {
  GolfSkins result{};
  uint8_t participants = 0;  // one bit per slot
  uint8_t participantCount = 0;
  uint8_t latest = 0;  // last hole any participant has a score on
  for (uint8_t slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
    const GolfPlayer& player = round.players[slot];
    if (!golfPlayerIsEnabled(player)) continue;
    bool played = false;
    for (uint8_t hole = 0; hole < holesInRound(round); ++hole) {
      if (!golfHoleEntered(player.score, hole)) continue;
      played = true;
      if (hole > latest) latest = hole;
    }
    if (!played) continue;
    participants |= 1 << slot;
    ++participantCount;
  }
  if (participantCount < 2) return result;

  uint8_t pot = 0;
  for (uint8_t hole = 0; hole < holesInRound(round); ++hole) {
    uint16_t best = UINT16_MAX;
    uint8_t winner = GolfRound::NO_PLAYER;
    bool tied = false;
    uint8_t scored = 0;
    for (uint8_t slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
      const GolfPlayerScore& score = round.players[slot].score;
      if (!(participants & (1 << slot)) || !golfHoleEntered(score, hole)) continue;
      ++scored;
      const uint16_t strokes = golfHoleScore(round, score, hole);
      if (strokes < best) {
        best = strokes;
        winner = slot;
        tied = false;
      } else if (strokes == best) {
        tied = true;
      }
    }
    // A missing score means a pickup only once the hole is finished.
    if (scored == 0 || (scored < participantCount && !archived && hole >= latest)) continue;

    ++result.holes;
    ++pot;
    if (!tied) {
      result.won[winner] = static_cast<uint8_t>(result.won[winner] + pot);
      pot = 0;
    }
  }
  result.carried = pot;
  return result;
}

uint16_t golfStablefordPoints(const GolfRound& round, const uint8_t slot) {
  if (slot >= GolfRound::MAX_PLAYERS || !golfPlayerIsEnabled(round.players[slot]) || !golfHasPar(round)) return 0;
  const GolfPlayerScore& score = round.players[slot].score;
  uint16_t points = 0;
  for (uint8_t hole = 0; hole < holesInRound(round); ++hole) {
    if (!golfHoleEntered(score, hole)) continue;
    const int16_t holePoints = static_cast<int16_t>(2 - golfScoreVsPar(round, score, hole));
    if (holePoints > 0) points = static_cast<uint16_t>(points + holePoints);
  }
  return points;
}

GolfMatch golfMatchPlay(const GolfRound& round, const uint8_t slot, const uint8_t opponent) {
  GolfMatch match{0, holesInRound(round), 0};
  if (slot >= GolfRound::MAX_PLAYERS || opponent >= GolfRound::MAX_PLAYERS || slot == opponent) return match;
  const GolfPlayer& player = round.players[slot];
  const GolfPlayer& other = round.players[opponent];
  if (!golfPlayerIsEnabled(player) || !golfPlayerIsEnabled(other)) return match;

  for (uint8_t hole = 0; hole < holesInRound(round) && !golfMatchClosed(match); ++hole) {
    if (!golfHoleEntered(player.score, hole) || !golfHoleEntered(other.score, hole)) continue;
    const uint16_t mine = golfHoleScore(round, player.score, hole);
    const uint16_t theirs = golfHoleScore(round, other.score, hole);
    if (mine < theirs) ++match.lead;
    if (mine > theirs) --match.lead;
    ++match.played;
    --match.remaining;
  }
  return match;
}

#endif
