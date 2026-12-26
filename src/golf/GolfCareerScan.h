#pragma once

#include <cstdint>

#include "GolfCareerStats.h"
#include "GolfHistory.h"
#include "GolfIndexMigrate.h"
#include "GolfPaths.h"
#include "GolfRound.h"

// Working memory for one scan. Heap-allocate it once per scan, never per round.
struct GolfCareerScanScratch {
  GolfHistoryReader history{};
  GolfIndexMigrator recovery{};
  GolfIndexFileLocator locator{};
  GolfRound round{};
  char chunk[128]{};
  char path[sizeof("/golf/rounds/") + GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
};

// Called once, before the round files are read.
using GolfCareerScanStarted = void (*)(uint16_t rounds, void* user);

// Folds every archived round of `playerSlot`, except `excludeFilename` when
// given, into `tally`. Returns false when the index cannot be read; unreadable
// round files are skipped. Blocks on SD reads.
bool golfScanCareer(GolfCareerScanScratch& scratch, uint8_t playerSlot, const char* excludeFilename,
                    GolfCareerTally& tally, GolfCareerScanStarted started, void* user);
