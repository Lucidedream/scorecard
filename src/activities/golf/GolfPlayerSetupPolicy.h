#pragma once

#include <cstdint>

#include "golf/CourseOrder.h"
#include "golf/GolfCourse.h"

enum class GolfPlayerSetupPhase : uint8_t { Setup, Count, Front, Back, Tee };
constexpr bool golfPlayerSetupKeepsTouchFooter(const GolfPlayerSetupPhase) { return false; }

using GolfPlayerTeeCache = uint8_t[GOLF_MAX_PLAYERS];

inline uint32_t golfSetupTeeYards(const GolfCourseTee& tee, const GolfNineSelection selection) {
  if (!tee.hasYards || selection.front >= GOLF_MAX_NINES ||
      (selection.back != GOLF_NO_NINE && selection.back >= GOLF_MAX_NINES)) {
    return 0;
  }
  uint32_t yards = 0;
  for (const auto value : tee.yards[selection.front]) yards += value;
  if (selection.back != GOLF_NO_NINE) {
    for (const auto value : tee.yards[selection.back]) yards += value;
  }
  return yards;
}

constexpr uint8_t golfClampPlayerCount(const uint8_t count) {
  return count < 1 ? 1 : (count > GOLF_MAX_PLAYERS ? GOLF_MAX_PLAYERS : count);
}

constexpr uint8_t golfStepPlayerCount(const uint8_t count, const int direction) {
  const int next = static_cast<int>(golfClampPlayerCount(count)) + direction;
  return static_cast<uint8_t>(next < 1 ? 1 : (next > GOLF_MAX_PLAYERS ? GOLF_MAX_PLAYERS : next));
}

inline uint8_t golfFindPlayerTeeIndex(const GolfCourse& course, const char* name) {
  if (name == nullptr || name[0] == '\0') return UINT8_MAX;
  for (uint8_t index = 0; index < course.teeCount && index < GOLF_MAX_TEES; ++index) {
    if (strcmp(course.tees[index].name, name) == 0) return index;
  }
  return UINT8_MAX;
}

inline void golfResetPlayerTeeCache(GolfPlayerTeeCache& cache, const uint8_t defaultTeeIndex) {
  for (auto& index : cache) index = defaultTeeIndex;
}

inline void golfSetPlayerCount(GolfRound& round, uint8_t& playerCount, const uint8_t count, const GolfCourse& course,
                               const GolfPlayerTeeCache& cache) {
  playerCount = golfClampPlayerCount(count);
  for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
    const uint8_t index = cache[slot];
    const bool enabled = slot < playerCount && index < course.teeCount && index < GOLF_MAX_TEES;
    golfSetTee(round.players[slot], enabled ? course.tees[index].name : "");
  }
}

inline bool golfSetPlayerTee(GolfRound& round, const uint8_t playerCount, const uint8_t playerIndex,
                             const uint8_t teeIndex, const GolfCourse& course, GolfPlayerTeeCache& cache) {
  if (playerIndex >= playerCount || playerIndex >= GOLF_MAX_PLAYERS || teeIndex >= course.teeCount ||
      teeIndex >= GOLF_MAX_TEES || course.tees[teeIndex].name[0] == '\0') {
    return false;
  }
  cache[playerIndex] = teeIndex;
  golfSetTee(round.players[playerIndex], course.tees[teeIndex].name);
  return true;
}

#if defined(CROSSPOINT_GOLF)
// Rebuild hole data only at Start. A failed save may leave an earlier selection in the draft.
inline bool golfPrepareNewRound(GolfRound& draft, const GolfCourse& course, const GolfNineSelection selection,
                                const uint8_t count, const GolfPlayerTeeCache& cache) {
  if (count == 0 || count > GOLF_MAX_PLAYERS || !golfNineSelectionValid(course, selection)) return false;
  for (uint8_t slot = 0; slot < count; ++slot) {
    const uint8_t tee = cache[slot];
    if (tee >= course.teeCount || tee >= GOLF_MAX_TEES || !course.tees[tee].name[0]) return false;
  }
  char names[GOLF_MAX_PLAYERS][GolfPlayer::NAME_CAPACITY];
  for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
    memcpy(names[slot], draft.players[slot].name, sizeof(names[slot]));
  }
  if (!golfComposeRound(course, selection, draft.dateYmd, draft)) return false;
  for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
    GolfPlayer& player = draft.players[slot];
    memcpy(player.name, names[slot], sizeof(player.name));
    if (slot >= count) continue;
    const uint8_t tee = cache[slot];
    golfSetTee(player, course.tees[tee].name);
    if (course.tees[tee].hasYards) golfComposeTeeYards(course, tee, selection, player.yards);
  }
  return true;
}
#endif
