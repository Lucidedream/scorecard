#pragma once

#include "GolfHistory.h"
#include "GolfPaths.h"
#include "GolfTrends.h"

struct GolfTrendsScanScratch {
  GolfRound round{};
  GolfIndexRow row{};
  char line[GOLF_CSV_ROW_BUFFER_SIZE]{};
  char chunk[128]{};
  char path[sizeof("/golf/rounds/") + GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
};

// `history` is the already selected newest-50 window. Scratch is disposable.
bool golfScanTrends(const GolfHistoryReader& history, GolfTrendsScanScratch& scratch, GolfTrendStats& result);
