#include "GolfNavigation.h"

#if defined(CROSSPOINT_GOLF)

#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <atomic>
#include <cstdio>

#include "GolfCourseMapActivity.h"
#include "GolfCoursePickerActivity.h"
#include "GolfHistoryRoundMenuActivity.h"
#include "GolfHomeActivity.h"
#include "GolfMessageActivity.h"
#include "GolfNineSelectActivity.h"
#include "GolfPlayerSetupActivity.h"
#include "GolfRoundSummaryActivity.h"
#include "GolfScoringActivity.h"
#include "GolfSetupActivity.h"
#include "GolfSetupReturn.h"
#include "activities/ActivityManager.h"
#include "golf/CourseOrder.h"
#include "golf/GolfPaths.h"
#include "golf/GolfPenalty.h"
#include "golf/GolfRoundStore.h"
#include "golf/GolfStats.h"
#include "golf/RoundArchive.h"

namespace {
GolfSetupReturn setupReturn;
uint8_t editReturnPlayer = GolfRound::NO_PLAYER;
bool roundDirty = false;
std::atomic_bool roundSaveFailed{false};

bool makeSummaryEntry(const GolfRound& round, GolfHistoryEntry& entry) {
  const uint8_t playerSlot =
      round.currentPlayer < GolfRound::MAX_PLAYERS && golfPlayerIsEnabled(round.players[round.currentPlayer])
          ? round.currentPlayer
          : golfFirstEnabledPlayer(round);
  if (playerSlot == GolfRound::NO_PLAYER) return false;

  const GolfPlayer& player = round.players[playerSlot];
  entry = {};
  snprintf(entry.course, sizeof(entry.course), "%s", round.courseName);
  snprintf(entry.playerName, sizeof(entry.playerName), "%s", player.name);
  entry.strokes = golfScore(round, player.score);
  entry.par = golfParTotal(round, player.score);
  entry.putts = golfPuttsTotal(round, player.score);
  entry.in100 = golfIn100Total(round, player.score);
  entry.out100 = golfLongTotal(round, player.score);
  entry.hazards = golfHazardsForRound(player.score, round.holeCount);
  entry.obs = golfObsForRound(player.score, round.holeCount);
  entry.holes = round.holeCount;
  entry.playerSlot = playerSlot;
  entry.penaltiesRecorded = true;
  entry.dateYmd = round.dateYmd;
  return true;
}

template <typename T>
bool replaceGolfActivity(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput,
                         const char* name) {
  auto activity = makeUniqueNoThrow<T>(renderer, mappedInput);
  if (!activity) {
    LOG_ERR("GOLF", "OOM: %s activity", name);
    return false;
  }
  manager.replaceActivity(std::move(activity));
  return true;
}
}  // namespace

bool openGolfHome(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  // A committed archive whose marker/state cleanup failed must retain its RAM
  // marker and retry state while the caller leaves the scoring screen.
  if (!GOLF_ROUND_STORE.isArchived() && !GOLF_ROUND_STORE.isEditing()) {
    roundDirty = false;
    roundSaveFailed.store(false, std::memory_order_relaxed);
  }
  return replaceGolfActivity<GolfHomeActivity>(manager, renderer, mappedInput, "home");
}

GolfPickerContext golfSetupReturnContext() { return setupReturn.picker; }
void golfSetSetupReturnContext(GolfPickerContext context) { setupReturn.selectPicker(context); }
void golfSetInfoReturn(const GolfCourseFile& file, uint16_t selected) { setupReturn.selectInfo(file, selected); }
bool openGolfNewRound(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  if (!golfReadHomeEntry().showNew) return false;
  golfSetSetupReturnContext({});
  return openGolfSetup(manager, renderer, mappedInput);
}
bool openGolfPickerParent(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  if (setupReturn.picker.skipHub) return openGolfHome(manager, renderer, mappedInput);
  setupReturn.parent();
  return openGolfSetup(manager, renderer, mappedInput);
}
bool openGolfSetup(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  if (!setupReturn.toInfo && setupReturn.picker.level == GolfPickerLevel::MyCourses)
    return replaceGolfActivity<GolfSetupActivity>(manager, renderer, mappedInput, "setup");
  auto picker = makeUniqueNoThrow<GolfCoursePickerActivity>(renderer, mappedInput, setupReturn.picker);
  if (!picker) {
    LOG_ERR("GOLF", "OOM: Play picker activity");
    return false;
  }
  if (setupReturn.toInfo) picker->restoreInfo(setupReturn.infoFile, setupReturn.infoRow);
  manager.replaceActivity(std::move(picker));
  return true;
}
bool startGolfCourse(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput,
                     const GolfCourseFile& file, uint8_t nineCount) {
  const auto selection = golfDefaultNineSelection(nineCount);
  return nineCount >= 2 ? openGolfNineSelect(manager, renderer, mappedInput, file, selection)
                        : openGolfPlayerSetup(manager, renderer, mappedInput, file, selection);
}
GolfHomeEntryDecision golfReadHomeEntry() {
  if (GOLF_ROUND_STORE.isEditing() && !GOLF_ROUND_STORE.cleanupSavedEdit()) {
    return golfHomeWithEdit(golfDecideHomeEntry(false, true, false, false, 0), true);
  }
  const bool marked = GOLF_ROUND_STORE.isArchived();
  bool markerSeen = marked;
  bool cleanup = true;
  bool exists = false;
  bool loaded = false;
  if (marked) {
    cleanup = GOLF_ROUND_STORE.clear();
  } else {
    exists = Storage.exists(GolfRoundStore::getFilePath());
    loaded = exists && GOLF_ROUND_STORE.loadFromFile();
    markerSeen = GOLF_ROUND_STORE.isArchived();
    if (markerSeen) cleanup = GOLF_ROUND_STORE.clear();
  }
  const auto live =
      golfDecideHomeEntry(markerSeen, cleanup, exists, loaded, loaded ? GOLF_ROUND_STORE.getRound().holeCount : 0);
  if (!live.showResume && !live.cleanupOnly && Storage.exists(GolfRoundStore::getEditFilePath())) {
    if (GOLF_ROUND_STORE.loadEdit()) {
      return GOLF_ROUND_STORE.cleanupSavedEdit() ? live : golfHomeWithEdit(live, true);
    }
    return {false, false, false, false, true};
  }
  return live;
}

bool openGolfEdit(Activity& parent, GfxRenderer& renderer, MappedInputManager& mappedInput, const char* filename,
                  const GolfRound& round, uint8_t playerSlot) {
  const auto home = golfReadHomeEntry();
  const auto decision =
      golfDecideEditEntry(home.showResume && !home.resumeEdit, GOLF_ROUND_STORE.editedFilename(), filename);
  const char* message = nullptr;
  if (decision == GolfEditEntry::LiveBlocked)
    message = tr(STR_GOLF_EDIT_BLOCKED);
  else if (decision == GolfEditEntry::OtherPending)
    message = tr(STR_GOLF_EDIT_PENDING);
  else if (home.stateError || (decision == GolfEditEntry::Start && !GOLF_ROUND_STORE.beginEdit(filename, round)))
    message = tr(STR_GOLF_EDIT_SAVE_ERROR);
  if (message) {
    auto activity = makeUniqueNoThrow<GolfMessageActivity>(renderer, mappedInput, tr(STR_GOLF_EDIT_ROUND), message);
    if (!activity) {
      LOG_ERR("GOLF", "OOM: edit message");
      return false;
    }
    parent.startActivityForResult(std::move(activity), nullptr);
    return false;
  }
  editReturnPlayer = playerSlot;
  return openGolfScoring(activityManager, renderer, mappedInput);
}

bool completeGolfEdit(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput, bool save) {
  if (!GOLF_ROUND_STORE.isEditing()) return false;
  const auto& round = GOLF_ROUND_STORE.getRound();
  auto history = makeUniqueNoThrow<GolfHistoryRoundMenuActivity>(
      renderer, mappedInput, round, GOLF_ROUND_STORE.editedFilename(),
      editReturnPlayer == GolfRound::NO_PLAYER ? round.currentPlayer : editReturnPlayer);
  if (!history) {
    LOG_ERR("GOLF", "OOM: edit History return");
    return false;
  }
  if (save) {
    if (!golfArchiveCommitted(RoundArchive::replace(GOLF_ROUND_STORE.editedFilename(), round))) return false;
    GOLF_ROUND_STORE.releaseEdit();
  } else if (!GOLF_ROUND_STORE.clear())
    return false;
  editReturnPlayer = GolfRound::NO_PLAYER;
  clearGolfRoundDirty();
  manager.replaceActivity(std::move(history));
  return true;
}

bool openGolfNineSelect(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput,
                        const GolfCourseFile& courseFile, GolfNineSelection selection) {
  auto activity = makeUniqueNoThrow<GolfNineSelectActivity>(renderer, mappedInput, courseFile, selection);
  if (!activity) {
    LOG_ERR("GOLF", "OOM: nine picker activity");
    return false;
  }
  manager.replaceActivity(std::move(activity));
  return true;
}

bool openGolfPlayerSetup(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput,
                         const GolfCourseFile& courseFile, GolfNineSelection selection) {
  auto activity = makeUniqueNoThrow<GolfPlayerSetupActivity>(renderer, mappedInput, courseFile, selection);
  if (!activity) {
    LOG_ERR("GOLF", "OOM: player setup activity");
    return false;
  }
  manager.replaceActivity(std::move(activity));
  return true;
}

bool openGolfCourseMap(Activity& parent, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  const GolfRound& round = GOLF_ROUND_STORE.getRound();
  auto map = makeUniqueNoThrow<GolfCourseMapActivity>(renderer, mappedInput, round.currentHole, round.holeCount,
                                                      round.courseName, golfCourseHoleNumber(round, round.currentHole));
  if (!map) {
    LOG_ERR("GOLF", "OOM: course map");
    return false;
  }
  parent.startActivityForResult(std::move(map), nullptr);
  return true;
}

bool openGolfScoring(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  if (GOLF_ROUND_STORE.isArchived()) {
    LOG_ERR("GOLF", "Refused to score a committed archive");
    return false;
  }
  roundDirty = false;
  roundSaveFailed.store(false, std::memory_order_relaxed);
  auto scoring = makeUniqueNoThrow<GolfScoringActivity>(renderer, mappedInput, GOLF_ROUND_STORE);
  if (!scoring) {
    LOG_ERR("GOLF", "OOM: scoring activity");
    return false;
  }
  manager.replaceActivity(std::move(scoring));
  return true;
}

bool resumeGolfRound(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  if (GOLF_ROUND_STORE.isEditing()) return openGolfScoring(manager, renderer, mappedInput);
  if (!Storage.exists(GolfRoundStore::getFilePath()) && Storage.exists(GolfRoundStore::getEditFilePath())) {
    return GOLF_ROUND_STORE.loadEdit() && openGolfScoring(manager, renderer, mappedInput);
  }
  // A failed marker/state cleanup leaves the RAM store authoritative. Never
  // reload the older unmarked state file over it or a retry could duplicate the
  // already committed group.
  if (GOLF_ROUND_STORE.isArchived()) {
    if (!GOLF_ROUND_STORE.clear()) LOG_ERR("GOLF", "Could not clear committed archive state");
    return false;
  }
  if (!Storage.exists(GolfRoundStore::getFilePath())) return false;
  if (!GOLF_ROUND_STORE.loadFromFile()) {
    auto message = makeUniqueNoThrow<GolfMessageActivity>(renderer, mappedInput, tr(STR_GOLF_APP_TITLE),
                                                          tr(STR_GOLF_RESUME_ERROR));
    if (!message) {
      LOG_ERR("GOLF", "OOM: resume error activity");
      return false;
    }
    manager.replaceActivity(std::move(message));
    return true;
  }
  if (GOLF_ROUND_STORE.isArchived()) {
    if (!GOLF_ROUND_STORE.clear()) LOG_ERR("GOLF", "Could not clear archived state marker");
    return false;
  }
  const uint8_t holes = GOLF_ROUND_STORE.getRound().holeCount;
  if (holes != 9 && holes != 18) return false;
  return openGolfScoring(manager, renderer, mappedInput);
}

bool finishGolfRound(ActivityManager& manager, GfxRenderer& renderer, MappedInputManager& mappedInput) {
  const GolfRound& round = GOLF_ROUND_STORE.getRound();
  GolfHistoryEntry summaryEntry{};
  char committedFilename[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  const bool hasSummary = makeSummaryEntry(round, summaryEntry);
  const RoundArchiveResult result = RoundArchive::archive(round, committedFilename);
  if (result == RoundArchiveResult::FailedBeforeCommit) return false;

  // The round file and index group are durable. Never leave the user on a
  // mutable scoring surface just because marker deletion needs another try.
  if (result == RoundArchiveResult::CommittedCleanupPending) {
    markGolfArchiveCleanupPending();
  } else {
    clearGolfRoundDirty();
  }
  if (hasSummary) {
    auto summary =
        makeUniqueNoThrow<GolfRoundSummaryActivity>(renderer, mappedInput, summaryEntry, true, committedFilename);
    if (summary) {
      manager.replaceActivity(std::move(summary));
      return true;
    }
    LOG_ERR("GOLF", "OOM: finished round summary");
  }
  openGolfHome(manager, renderer, mappedInput);
  return true;
}

void markGolfRoundDirty() { roundDirty = true; }

void markGolfArchiveCleanupPending() {
  roundDirty = true;
  roundSaveFailed.store(true, std::memory_order_relaxed);
}

void clearGolfRoundDirty() {
  roundDirty = false;
  roundSaveFailed.store(false, std::memory_order_relaxed);
}

bool isGolfRoundDirty() { return roundDirty; }

bool hasGolfRoundSaveFailed() { return roundSaveFailed.load(std::memory_order_relaxed); }

bool flushGolfRoundIfDirty() {
  if (!roundDirty) return true;
  const uint8_t holes = GOLF_ROUND_STORE.getRound().holeCount;
  if (!GOLF_ROUND_STORE.isArchived() && holes != 9 && holes != 18) {
    clearGolfRoundDirty();
    return true;
  }
  if (!GOLF_ROUND_STORE.saveToFile()) {
    roundSaveFailed.store(true, std::memory_order_relaxed);
    return false;
  }
  clearGolfRoundDirty();
  return true;
}

bool flushGolfRoundForSleep() { return flushGolfRoundIfDirty(); }

#endif
