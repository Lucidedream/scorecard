#pragma once

#include "components/UiAppHost.h"
#include "golf/GolfSeason.h"

namespace golfart {

struct Imprint {
  uint16_t number = 0;
  uint16_t date = 0;
  uint8_t slot = 0;
  golfseason::Major major = golfseason::Major::Count;
  bool earned = false;
};

Imprint makeImprint(const char* filename, uint16_t date, uint8_t slot, bool complete);
void drawSeal(freeink::ui::DrawTarget& target, freeink::ui::Rect box, golfseason::Major major, bool earned);
void drawImprint(UiAppHost::UiScreen& screen, const Imprint& imprint, int requiredHeight);

}  // namespace golfart
