#include "GolfCareerScan.h"

#if defined(CROSSPOINT_GOLF)

#include <HalStorage.h>
#include <Logging.h>

#include <cstdio>
#include <cstring>

#include "GolfRoundFile.h"
#include "RoundArchive.h"

namespace {

constexpr char INDEX_PATH[] = "/golf/rounds/index.csv";

void logMalformed(const uint32_t lineNumber, void*) {
  LOG_ERR("GOLF", "Malformed index row at line %lu", static_cast<unsigned long>(lineNumber));
}

bool streamIndex(GolfCareerScanScratch& scratch) {
  if (!Storage.exists(INDEX_PATH)) return true;  // no archived rounds is not an error
  HalFile file;
  if (!Storage.openFileForRead("GOLF", INDEX_PATH, file)) return false;
  while (file.available() > 0) {
    const int bytesRead = file.read(scratch.chunk, sizeof(scratch.chunk));
    if (bytesRead <= 0) return false;
    scratch.history.feed(scratch.chunk, static_cast<size_t>(bytesRead), &logMalformed, nullptr);
  }
  scratch.history.finish(&logMalformed, nullptr);
  return true;
}

bool resolveRoundFile(GolfCareerScanScratch& scratch, const uint8_t playerSlot, const uint8_t newestIndex,
                      const char* excludeFilename) {
  HalFile file;
  if (!Storage.openFileForRead("GOLF", INDEX_PATH, file)) return false;
  if (!scratch.locator.reset(playerSlot, newestIndex, scratch.history.totalValidRows())) return false;
  while (file.available() > 0) {
    const int bytesRead = file.read(scratch.chunk, sizeof(scratch.chunk));
    if (bytesRead <= 0) break;
    scratch.locator.feed(scratch.chunk, static_cast<size_t>(bytesRead));
  }
  if (!scratch.locator.finish()) return false;
  if (excludeFilename != nullptr && strcmp(scratch.locator.filename(), excludeFilename) == 0) return false;
  snprintf(scratch.path, sizeof(scratch.path), "/golf/rounds/%s", scratch.locator.filename());
  return loadGolfRoundFile(scratch.path, scratch.round);
}

}  // namespace

bool golfScanCareer(GolfCareerScanScratch& scratch, const uint8_t playerSlot, const char* excludeFilename,
                    GolfCareerTally& tally, const GolfCareerScanStarted started, void* user) {
  if (!scratch.history.reset(playerSlot)) {
    LOG_ERR("GOLF", "Career scan received invalid player slot %u", playerSlot);
    return false;
  }
  if (!RoundArchive::recoverIndex(scratch.recovery)) {
    LOG_ERR("GOLF", "Career scan refused unrecovered index.csv");
    return false;
  }
  if (!streamIndex(scratch)) return false;

  const uint16_t rounds = scratch.history.count();
  if (started != nullptr) started(rounds, user);

  for (uint16_t index = 0; index < rounds; ++index) {
    if (resolveRoundFile(scratch, playerSlot, static_cast<uint8_t>(index), excludeFilename)) {
      golfFoldCareerRound(scratch.round, playerSlot, tally);
    }
  }
  return true;
}

#endif
