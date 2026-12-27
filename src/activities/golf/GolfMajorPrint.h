#pragma once

#include <FreeInkUICore.h>

#include <iterator>

#include "golf/GolfSeason.h"
#include "golf/assets/majorPrints.h"

namespace golfart {

static_assert(std::size(PRINTS) == static_cast<unsigned>(golfseason::Major::Count));
static_assert(std::size(WEEK_PRINTS) == std::size(PRINTS));

struct HomeSeason {
  golfseason::Edition edition{};
  uint16_t localDay = 0;
  uint32_t lastDateCheck = 0;

  void begin(bool readerHome);
  bool refreshDate();
};

// The crest occupies the first rows of each print. Keep the halftone at native resolution.
constexpr freeink::ui::BitmapRef forBand(const uint8_t index, const freeink::ui::Rect band, const int spacing,
                                         const bool tournamentWeek = false) {
  const int available = band.height - 2 * spacing;
  if (band.width < CREST_HEIGHT || available < CREST_HEIGHT || index >= std::size(PRINTS)) return {};
  const auto height = band.width >= WIDTH && available >= HEIGHT ? HEIGHT : CREST_HEIGHT;
  return {tournamentWeek ? WEEK_PRINTS[index] : PRINTS[index], WIDTH, height, freeink::ui::BitmapFormat::Mask1};
}

struct Layout {
  freeink::ui::BitmapRef print{};
  freeink::ui::Rect illustration{};
  freeink::ui::Rect title{};
  freeink::ui::Rect timing{};
};

struct DashboardBands {
  freeink::ui::Rect quote{};
  freeink::ui::Rect season{};
};

constexpr DashboardBands dashboardBands(const freeink::ui::Rect band, const int spacing, const int captionHeight,
                                        const int quoteHeight) {
  const int minimum = captionHeight ? captionHeight + 2 * spacing : 0;
  if (!quoteHeight || band.height < minimum + quoteHeight) return {{}, band};

  const int preferred = CREST_HEIGHT + captionHeight + (captionHeight ? 3 : 2) * spacing;
  const int remaining = band.height - quoteHeight;
  const int seasonHeight = remaining < preferred ? remaining : preferred;
  const auto split = static_cast<int16_t>(band.bottom() - seasonHeight);
  return {{band.x, band.y, band.width, static_cast<int16_t>(split - band.y)},
          {band.x, split, band.width, static_cast<int16_t>(seasonHeight)}};
}

constexpr Layout layout(const golfseason::Edition& edition, const freeink::ui::Rect band, const int spacing,
                        const int titleHeight, const int timingHeight, const bool crestOnly = false) {
  Layout result;
  const int textHeight = titleHeight + timingHeight;
  const bool caption = edition.year && band.height >= textHeight + 2 * spacing;
  auto remaining = band;
  if (caption) remaining.height -= textHeight + spacing;
  result.print = forBand(static_cast<uint8_t>(edition.major), remaining, spacing, edition.tournamentWeek());
  if (crestOnly && result.print) result.print.height = CREST_HEIGHT;
  const int gap = caption && result.print ? spacing : 0;
  const int height = result.print.height + gap + (caption ? textHeight : 0);
  const auto top = static_cast<int16_t>(band.y + (band.height - height) / 2);
  result.illustration = {band.x, top, band.width, static_cast<int16_t>(result.print.height)};
  if (caption) {
    result.title = {band.x, static_cast<int16_t>(result.illustration.bottom() + gap), band.width,
                    static_cast<int16_t>(titleHeight)};
    result.timing = {band.x, result.title.bottom(), band.width, static_cast<int16_t>(timingHeight)};
  }
  return result;
}

}  // namespace golfart
