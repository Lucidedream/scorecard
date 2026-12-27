#if CROSSPOINT_GOLF && FREEINK_DEVICE_X4PRO

#include "GolfMajorPrint.h"

#include <Arduino.h>
#include <esp_random.h>

#include "CrossPointSettings.h"
#include "activities/RenderLock.h"
#include "golf/GolfPaths.h"

namespace golfart {

void HomeSeason::begin(const bool readerHome) {
  localDay = golfToday();
  lastDateCheck = millis();
  // Only a new reader Home advances rotation. The dashboard keeps the matching crest.
  static uint8_t rotation = esp_random() % std::size(PRINTS);
  const auto preference = SETTINGS.golfMajorTheme;
  edition = golfseason::select(localDay, preference, static_cast<golfseason::Major>(rotation));
  if (readerHome && !edition.year && (preference == golfseason::ROTATE || preference == golfseason::AUTOMATIC)) {
    rotation = (rotation + 1) % std::size(PRINTS);
    edition.major = static_cast<golfseason::Major>(rotation);
  }
}

bool HomeSeason::refreshDate() {
  const uint32_t now = millis();
  if (SETTINGS.golfMajorTheme == golfseason::ROTATE || now - lastDateCheck < 30000) return false;
  lastDateCheck = now;
  const auto today = golfToday();
  if (today == localDay) return false;
  localDay = today;
  RenderLock lock;
  edition = golfseason::select(today, SETTINGS.golfMajorTheme, edition.major);
  return true;
}

}  // namespace golfart
#endif
