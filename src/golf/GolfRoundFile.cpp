#include "GolfRoundFile.h"

#if defined(CROSSPOINT_GOLF)

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <PersistableStore.h>

#include "GolfJson.h"
#include "GolfRoundDecode.h"
#include "GolfRoundRepairLog.h"

namespace {

bool readRoundFile(const char* path, GolfRound& out, GolfRoundFileInfo* info, const bool preserveOutput) {
  if (!Storage.exists(path)) {
    LOG_INF("GOLF", "Round file absent: %s", path);
    return false;
  }

  JsonDocument doc;
  if (!PersistableStoreBase::readDocFromFile(path, doc)) {
    LOG_ERR("GOLF", "Round file unreadable or malformed: %s", path);
    return false;
  }

  // Ordinary callers need transactional output; scans supply disposable scratch.
  std::unique_ptr<GolfRound> staging;
  if (preserveOutput) staging = makeUniqueNoThrow<GolfRound>();
  if (preserveOutput && !staging) {
    LOG_ERR("GOLF", "OOM: GolfRound file decode (%u bytes)", static_cast<unsigned>(sizeof(GolfRound)));
    return false;
  }
  GolfRound& loaded = staging ? *staging : out;
  GolfValidationResult validation{};
  const GolfRoundDecodeStatus status = golfDecodeRoundJson(doc.as<JsonVariantConst>(), false, loaded, validation);
  if (status != GolfRoundDecodeStatus::Ok) {
    if ((doc["v"] | 0) == 1) {
      LOG_ERR("GOLF", "Rejected v1 round file: in100 semantics changed in v2");
    } else {
      LOG_ERR("GOLF", "Rejected round file (decode status %u): %s", static_cast<unsigned>(status), path);
    }
    return false;
  }

  golfLogRoundRepairs(loaded, validation);
  if (staging) out = loaded;
  if (info != nullptr) {
    info->penaltiesRecorded = (doc["v"] | 0) >= 3;
    info->fairwaysRecorded = (doc["v"] | 0) >= 5;
    info->repaired = false;
    for (const auto& player : validation.players) info->repaired |= player.repaired();
  }
  return true;
}

}  // namespace

bool loadGolfRoundFile(const char* path, GolfRound& out, GolfRoundFileInfo* info) {
  return readRoundFile(path, out, info, true);
}

bool loadGolfRoundFileForScan(const char* path, GolfRound& out) { return readRoundFile(path, out, nullptr, false); }

#endif
