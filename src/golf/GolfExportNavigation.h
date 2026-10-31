#pragma once
#include <cstdint>

enum class GolfExportPage : uint8_t { Qr, Join, Report };
constexpr GolfExportPage golfExportPageAfterSwipe(GolfExportPage page, int delta, bool hasQr) {
  const int first = hasQr ? 0 : 1;
  const int next = static_cast<int>(page) + (delta > 0 ? 1 : delta < 0 ? -1 : 0);
  return static_cast<GolfExportPage>(next < first ? first : next > 2 ? 2 : next);
}
