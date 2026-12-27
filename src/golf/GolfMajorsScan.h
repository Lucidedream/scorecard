#pragma once

#include <HalStorage.h>

#include "GolfCsv.h"
#include "GolfMajors.h"

// One disposable allocation per visit. Dropping it also closes the index on cancellation.
class GolfMajorsScan {
 public:
  enum class Step { Reading, Ready, Error };

  GolfMajorsScan(uint8_t slot, uint16_t today) : slot(slot), today(today) {}
  Step advance(GolfMajors& result);

 private:
  const uint8_t slot;
  const uint16_t today;
  HalFile file;
  bool headerRead = false;
  GolfRound round{};
  GolfIndexRow row{};
  GolfMajors collected{};
  char path[sizeof("/golf/rounds/") + GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  char line[GOLF_CSV_ROW_BUFFER_SIZE]{};
  char chunk[128]{};
  size_t used = 0;
  bool overflow = false;

  void consider();
};
