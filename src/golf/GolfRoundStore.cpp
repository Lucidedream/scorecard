#include "GolfRoundStore.h"

#if defined(CROSSPOINT_GOLF)

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "GolfIndexMigrate.h"
#include "GolfJson.h"
#include "GolfPaths.h"
#include "GolfRoundDecode.h"
#include "GolfRoundFile.h"
#include "GolfRoundRepairLog.h"
#include "RoundArchive.h"

namespace {

struct EditCleanupScratch {
  GolfRound primary{};
  GolfIndexMigrator index{};
};

bool stateStringsValid(const GolfRound& round) {
  if (round.courseName[0] == '\0' || memchr(round.courseName, '\0', sizeof(round.courseName)) == nullptr ||
      strpbrk(round.courseName, "\r\n") != nullptr || !golfJsonValidUtf8(round.courseName)) {
    return false;
  }
  for (const GolfPlayer& player : round.players) {
    if (player.name[0] == '\0' || memchr(player.name, '\0', sizeof(player.name)) == nullptr ||
        strpbrk(player.name, "\r\n") != nullptr || !golfJsonValidUtf8(player.name)) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool GolfRoundStore::saveToFile() const {
  if (!isArchived() && !stateStringsValid(round)) {
    LOG_ERR("GOLF", "Refused multiline or invalid golf state text");
    return false;
  }
  if (!Storage.ensureDirectoryExists("/golf")) {
    LOG_ERR("GOLF", "Failed to create /golf");
    return false;
  }
  if (!isEditing()) return PersistableStore<GolfRoundStore>::saveToFile();
  std::lock_guard<std::mutex> lock(storeMutex);
  JsonDocument doc;
  toJson(doc);
  return writeDocToFile(getEditFilePath(), doc);
}

bool GolfRoundStore::beginEdit(const char* filename, const GolfRound& source) {
  if (!golfEditFilenameValid(filename) || isArchived() || isEditing()) {
    LOG_ERR("GOLF", "Refused conflicting or invalid edit session");
    return false;
  }
  round = source;
  snprintf(editOf, sizeof(editOf), "%s", filename);
  return saveToFile();
}

bool GolfRoundStore::loadEdit() {
  if (isArchived()) {
    LOG_ERR("GOLF", "Refused edit over committed archive marker");
    return false;
  }
  std::lock_guard<std::mutex> lock(storeMutex);
  JsonDocument doc;
  if (!readDocFromFile(getEditFilePath(), doc) || !golfEditFilenameValid(doc["editOf"] | "") ||
      !doc["archivedAs"].isNull()) {
    LOG_ERR("GOLF", "Invalid edit session");
    return false;
  }
  return fromJson(doc.as<JsonVariantConst>());
}

void GolfRoundStore::releaseEdit() {
  std::lock_guard<std::mutex> lock(storeMutex);
  editOf[0] = '\0';
  round = {};
  initializeGolfPlayerDefaults(round);
  clearGolfArchiveMarker(archiveMarker);
}

bool GolfRoundStore::cleanupSavedEdit() {
  if (!isEditing()) return false;
  // Compare one archive at entry only. A second round cannot fit safely on the
  // activity task stack, and is released before rendering or navigation.
  auto scratch = makeUniqueNoThrow<EditCleanupScratch>();
  if (!scratch) {
    LOG_ERR("GOLF", "OOM: edit cleanup comparison");
    return false;
  }
  // Recover an interrupted group drop before equal scores can release editOf.
  if (!RoundArchive::recoverIndex(scratch->index)) return false;
  char path[sizeof("/golf/rounds/") + GOLF_ROUND_FILENAME_BUFFER_SIZE];
  snprintf(path, sizeof(path), "/golf/rounds/%s", editOf);
  if (!loadGolfRoundFile(path, scratch->primary)) return false;
  for (uint8_t slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
    if (memcmp(&scratch->primary.players[slot].score, &round.players[slot].score, sizeof(GolfPlayerScore)) != 0)
      return false;
  }
  if (!clear()) releaseEdit();
  return true;
}

bool GolfRoundStore::loadFromFile() {
  if (isEditing()) {
    LOG_ERR("GOLF", "Refused live load over edit session");
    return false;
  }
  if (isArchived()) {
    LOG_ERR("GOLF", "Refused to load state over committed archive marker");
    return false;
  }
  return PersistableStore<GolfRoundStore>::loadFromFile();
}

#if FREEINK_DEVICE_X4PRO
std::unique_ptr<GolfRound> GolfRoundStore::previewLiveRound() const {
  // Reader Home may be followed by File Transfer. Never retain the preview or its commit marker in the store.
  std::lock_guard<std::mutex> lock(storeMutex);
  if (isEditing() || isArchived()) return nullptr;
  JsonDocument doc;
  if (!readDocFromFile(getFilePath(), doc) || !doc["archivedAs"].isNull() || !doc["editOf"].isNull()) return nullptr;
  auto preview = makeUniqueNoThrow<GolfRound>();
  if (!preview) {
    LOG_ERR("GOLF", "OOM: Home preview (%u bytes)", static_cast<unsigned>(sizeof(GolfRound)));
    return nullptr;
  }
  GolfValidationResult validation{};
  if (golfDecodeRoundJson(doc.as<JsonVariantConst>(), true, *preview, validation) != GolfRoundDecodeStatus::Ok)
    return nullptr;
  return preview;
}
#endif

bool GolfRoundStore::clear() {
  std::lock_guard<std::mutex> lock(storeMutex);
  if (Storage.exists(activeFilePath()) && !Storage.remove(activeFilePath())) {
    LOG_ERR("GOLF", "Failed to clear %s", activeFilePath());
    return false;
  }
  editOf[0] = '\0';
  round = {};
  initializeGolfPlayerDefaults(round);
  clearGolfArchiveMarker(archiveMarker);
  return true;
}

bool GolfRoundStore::markArchivedAs(const char* filename) {
  if (isEditing()) {
    LOG_ERR("GOLF", "Refused to archive an edit session");
    return false;
  }
  if (!setGolfArchiveMarker(archiveMarker, filename)) {
    LOG_ERR("GOLF", "Invalid archived filename");
    return false;
  }
  // Keep the in-memory marker even if serialization or SD I/O fails. The
  // committed score must remain immutable and a retry may perform cleanup only.
  return saveToFile();
}

void GolfRoundStore::toJson(JsonDocument& doc) const {
  if (isArchived()) {
    doc["archivedAs"] = archivedFilename();
    return;
  }

  if (isEditing()) doc["editOf"] = editOf;
  char date[GOLF_DATE_BUFFER_SIZE];
  doc["v"] = 6;
  if (golfFormatDate(round.dateYmd, date, sizeof(date))) {
    doc["date"] = date;
  } else {
    doc["date"] = nullptr;
  }
  doc["course"] = round.courseName;
  doc["holes"] = round.holeCount;
  golfAddJsonHoleArray(doc, "nines", round.nines, round.holeCount / 9);
  doc["currentHole"] = round.currentHole;
  doc["currentPlayer"] = round.currentPlayer;
  golfAddJsonHoleArray(doc, "par", round.par, round.holeCount);
  doc["hasSi"] = round.hasSi;
  golfAddJsonHoleArray(doc, "si", round.si, round.holeCount, !round.hasSi);
  golfAddJsonPlayers(doc, round);
}

bool GolfRoundStore::fromJson(const JsonVariantConst doc) {
  const char* loadedEdit = doc["editOf"] | "";
  if ((!doc["editOf"].isNull() && !golfEditFilenameValid(loadedEdit)) ||
      (loadedEdit[0] != '\0' && !doc["archivedAs"].isNull())) {
    LOG_ERR("GOLF", "Rejected invalid editOf");
    return false;
  }
  GolfArchiveMarker loadedMarker{};
  // Keep the live commit authority even if a load raced the wrapper check.
  if (isArchived() && doc["archivedAs"].isNull()) {
    LOG_ERR("GOLF", "Rejected unmarked state over committed archive marker");
    return false;
  }
  // The commit marker wins even when every round field is corrupt or allocation
  // fails; resuming an already archived round would duplicate it.
  if (!doc["archivedAs"].isNull()) {
    if (!doc["archivedAs"].is<const char*>() ||
        !setGolfArchiveMarker(loadedMarker, doc["archivedAs"].as<const char*>())) {
      LOG_ERR("GOLF", "Rejected invalid archivedAs marker");
      return false;
    }
    round = {};
    initializeGolfPlayerDefaults(round);
    archiveMarker = loadedMarker;
    return true;
  }

  // Transactional decode needs a second 922-byte round. Heap staging avoids a
  // task-stack overflow and leaves the live member untouched on parse failure.
  auto loaded = makeUniqueNoThrow<GolfRound>();
  if (!loaded) {
    LOG_ERR("GOLF", "OOM: GolfRound state decode (%u bytes)", static_cast<unsigned>(sizeof(GolfRound)));
    return false;
  }
  GolfValidationResult validation{};
  const GolfRoundDecodeStatus status = golfDecodeRoundJson(doc, true, *loaded, validation);
  if (status != GolfRoundDecodeStatus::Ok) {
    if ((doc["v"] | 0) == 1) {
      LOG_ERR("GOLF", "Rejected v1 state: in100 semantics changed in v2");
    } else {
      LOG_ERR("GOLF", "Rejected invalid state: decode status %u", static_cast<unsigned>(status));
    }
    return false;
  }
  golfLogRoundRepairs(*loaded, validation);
  snprintf(editOf, sizeof(editOf), "%s", loadedEdit);
  round = *loaded;
  archiveMarker = loadedMarker;
  return true;
}

#endif
