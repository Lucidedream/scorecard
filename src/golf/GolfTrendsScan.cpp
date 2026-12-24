#include "GolfTrendsScan.h"

#if defined(CROSSPOINT_GOLF)

#include <HalStorage.h>
#include <Logging.h>

#include <cstdio>

#include "GolfRoundFile.h"
#include "GolfStats.h"

namespace {

constexpr char INDEX_PATH[] = "/golf/rounds/index.csv";
static_assert(GOLF_HISTORY_CAPACITY <= 64);

struct ScanContext {
  const GolfHistoryReader& history;
  GolfTrendsScanScratch& scratch;
  uint64_t completeMask = 0;
  uint32_t selectedRows = 0;
  uint32_t lineNumber = 1;
  uint16_t lineLength = 0;
  bool lineOverflow = false;
};

void acceptLine(ScanContext& context) {
  auto& scratch = context.scratch;
  scratch.line[context.lineLength] = '\0';
  if (context.lineLength == 0 ||
      (context.lineNumber == 1 && golfIndexHeaderVersion(scratch.line) != GolfIndexVersion::Unknown))
    return;
  GolfIndexRow& row = scratch.row;
  if (context.lineOverflow || !golfParseIndexRow(scratch.line, row) || row.playerSlot != context.history.playerSlot())
    return;

  const uint32_t ordinal = context.selectedRows++;
  const uint32_t totalRows = context.history.totalValidRows();
  if (ordinal >= totalRows || totalRows - ordinal > context.history.count() || row.holes != 18) return;
  const uint8_t newestIndex = static_cast<uint8_t>(totalRows - 1 - ordinal);
  snprintf(scratch.path, sizeof(scratch.path), "/golf/rounds/%s", row.file);
  if (!loadGolfRoundFileForScan(scratch.path, scratch.round)) {
    LOG_ERR("GOLF", "Trends cannot verify round: %s", scratch.path);
    return;
  }
  const uint8_t slot = context.history.playerSlot();
  if (scratch.round.holeCount != 18 || slot >= GolfRound::MAX_PLAYERS ||
      !golfPlayerIsEnabled(scratch.round.players[slot]))
    return;
  if (golfThru(scratch.round, scratch.round.players[slot].score) == 18)
    context.completeMask |= UINT64_C(1) << newestIndex;
}

bool roundComplete(const uint8_t newestIndex, void* user) {
  const auto& context = *static_cast<const ScanContext*>(user);
  return (context.completeMask & (UINT64_C(1) << newestIndex)) != 0;
}

}  // namespace

bool golfScanTrends(const GolfHistoryReader& history, GolfTrendsScanScratch& scratch, GolfTrendStats& result) {
  ScanContext context{history, scratch};
  HalFile file;
  if (!Storage.openFileForRead("GOLF", INDEX_PATH, file)) {
    LOG_ERR("GOLF", "Trends cannot open index for scan");
    return false;
  }
  while (file.available() > 0) {
    const int bytesRead = file.read(scratch.chunk, sizeof(scratch.chunk));
    if (bytesRead <= 0) {
      LOG_ERR("GOLF", "Trends cannot read index for scan");
      return false;
    }
    for (int i = 0; i < bytesRead; ++i) {
      const char value = scratch.chunk[i];
      if (value == '\n') {
        acceptLine(context);
        ++context.lineNumber;
        context.lineLength = 0;
        context.lineOverflow = false;
      } else if (value != '\r') {
        if (static_cast<size_t>(context.lineLength) + 1 < sizeof(scratch.line))
          scratch.line[context.lineLength++] = value;
        else
          context.lineOverflow = true;
      }
    }
  }
  if (context.selectedRows != history.totalValidRows()) {
    LOG_ERR("GOLF", "Trends index changed during scan");
    return false;
  }
  result = golfCalculateTrends(history, roundComplete, &context);
  return true;
}

#endif
