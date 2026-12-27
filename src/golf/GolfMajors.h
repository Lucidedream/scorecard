#pragma once

#include "GolfRound.h"
#include "GolfSeason.h"
#include "GolfStats.h"

struct GolfMajorScore {
  char course[sizeof(GolfRound::courseName)]{};
  uint16_t dateYmd = 0;
  uint16_t strokes = 0;
  uint8_t holes = 0;
};

struct GolfMajors {
  static constexpr uint8_t COUNT = static_cast<uint8_t>(golfseason::Major::Count);
  GolfMajorScore latest[COUNT]{};
  bool skipped = false;

  uint8_t earned() const {
    uint8_t count = 0;
    for (const auto& score : latest) {
      if (score.dateYmd) ++count;
    }
    return count;
  }
};

inline bool golfCompletedRound(const GolfRound& round, const uint8_t slot) {
  return slot < GolfRound::MAX_PLAYERS && (round.holeCount == 9 || round.holeCount == 18) &&
         golfPlayerIsEnabled(round.players[slot]) && golfThru(round, round.players[slot].score) == round.holeCount;
}
