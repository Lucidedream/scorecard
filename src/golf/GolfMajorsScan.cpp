#if defined(CROSSPOINT_GOLF) && FREEINK_DEVICE_X4PRO

#include "GolfMajorsScan.h"

#include <Logging.h>

#include <cstdio>

#include "GolfEditSession.h"
#include "GolfRoundFile.h"

void GolfMajorsScan::consider() {
  if (row.playerSlot != slot) return;
  uint16_t date = 0;
  if (!golfParseDate(row.date, date)) return;
  const auto major = golfseason::stampWeek(date, today);
  if (major == golfseason::Major::Count) return;
  auto& best = collected.latest[static_cast<uint8_t>(major)];
  if (best.dateYmd > date) return;
  if (!golfEditFilenameValid(row.file)) {
    collected.skipped = true;
    return;
  }
  snprintf(path, sizeof(path), "/golf/rounds/%s", row.file);
  if (!loadGolfRoundFileForScan(path, round) || round.dateYmd != date || round.holeCount != row.holes ||
      !golfPlayerIsEnabled(round.players[slot])) {
    collected.skipped = true;
    return;
  }
  if (!golfCompletedRound(round, slot)) return;
  best.dateYmd = date;
  best.holes = round.holeCount;
  best.strokes = golfScore(round, round.players[slot].score);
  snprintf(best.course, sizeof(best.course), "%s", round.courseName);
}

GolfMajorsScan::Step GolfMajorsScan::advance(GolfMajors& result) {
  if (!file) {
    // History has already recovered the live index. Validate it as we go, without another directory scan.
    if (slot >= GolfRound::MAX_PLAYERS || !today || !Storage.openFileForRead("GOLF", "/golf/rounds/index.csv", file)) {
      LOG_ERR("GOLF", "Cannot prepare Majors scan");
      return Step::Error;
    }
  }
  // Yield to input and power management after each bounded block.
  if (file.available() > 0) {
    const int bytes = file.read(chunk, sizeof(chunk));
    if (bytes <= 0) {
      LOG_ERR("GOLF", "Cannot read index for Majors");
      return Step::Error;
    }
    for (int i = 0; i < bytes; ++i) {
      const char c = chunk[i];
      if (c == '\n') {
        line[used] = '\0';
        if (overflow || (!headerRead && golfIndexHeaderVersion(line) != GolfIndexVersion::V5) ||
            (headerRead && used && !golfParseIndexRow(line, row))) {
          LOG_ERR("GOLF", "Invalid Majors index row");
          return Step::Error;
        }
        if (headerRead && used) consider();
        headerRead = true;
        used = 0;
        overflow = false;
      } else if (c != '\r') {
        if (used + 1 < sizeof(line)) line[used++] = c;
        else overflow = true;
      }
    }
    return Step::Reading;
  }
  if (!headerRead || used || overflow) {
    LOG_ERR("GOLF", "Incomplete Majors index");
    return Step::Error;
  }
  result = collected;
  return Step::Ready;
}

#endif
