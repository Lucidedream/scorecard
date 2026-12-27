#if defined(CROSSPOINT_GOLF) && FREEINK_DEVICE_X4PRO

#include "GolfStamp.h"

#include <I18n.h>

#include <array>
#include <cstdio>

#include "GolfMajorPrint.h"
#include "GolfStrings.h"
#include "GolfUiLayout.h"
#include "golf/GolfPaths.h"

namespace golfart {
namespace fui = freeink::ui;

// Extract the centered emblems at compile time so small seals can scale without the horizontal rules.
static constexpr auto EMBLEMS = [] {
  constexpr int stride = WIDTH / 8;
  constexpr int bytes = CREST_HEIGHT / 8;
  static_assert(CREST_HEIGHT % 8 == 0 && (WIDTH - CREST_HEIGHT) % 16 == 0);
  std::array<std::array<uint8_t, bytes * CREST_HEIGHT>, std::size(PRINTS)> icons{};
  for (size_t i = 0; i < icons.size(); ++i) {
    for (int y = 0; y < CREST_HEIGHT; ++y) {
      for (int x = 0; x < bytes; ++x) {
        icons[i][y * bytes + x] = PRINTS[i][y * stride + (stride - bytes) / 2 + x];
      }
    }
  }
  return icons;
}();

Imprint makeImprint(const char* filename, const uint16_t date, const uint8_t slot, const bool complete) {
  Imprint imprint{golfArchiveNumber(filename), date, slot};
  const auto today = golfToday();
  if (date && date <= today) {
    imprint.major = golfseason::stampWeek(date, today);
    imprint.earned = complete && imprint.major != golfseason::Major::Count;
    if (imprint.major == golfseason::Major::Count) {
      imprint.major = golfseason::select(date, golfseason::AUTOMATIC, golfseason::Major::Count).major;
    }
  }
  return imprint;
}

void drawSeal(fui::DrawTarget& target, const fui::Rect box, const golfseason::Major major, const bool earned) {
  const auto index = static_cast<uint8_t>(major);
  if (index >= EMBLEMS.size() || box.empty()) return;
  const auto black = fui::Paint::solid(fui::Color::Black);
  const auto white = fui::Paint::solid(fui::Color::White);
  const auto radius = static_cast<uint8_t>(box.width / 2);
  if (earned) {
    target.fill(box, black, radius);
  } else {
    target.stroke(box, black, 1, radius);
  }
  const auto pad = static_cast<int16_t>(box.width / 6);
  const fui::BitmapRef emblem{EMBLEMS[index].data(), CREST_HEIGHT, CREST_HEIGHT, fui::BitmapFormat::Mask1};
  target.bitmap(golfui::inset(box, {pad, pad, pad, pad}), emblem, fui::BitmapMode::Contain, earned ? white : black);
}

void drawImprint(UiAppHost::UiScreen& screen, const Imprint& imprint, const int requiredHeight) {
  if (!imprint.number && !imprint.date) return;
  auto& target = screen.target();
  const auto gap = screen.theme().spaceSm;
  auto style = screen.theme().smallText;
  const int line = target.lineHeight(style.font);
  const auto height = static_cast<int16_t>(golfui::maxValue(CREST_HEIGHT, 2 * line) + 2 * gap);
  if (screen.body().height < requiredHeight + height + gap) return;
  const auto strip = screen.takeBottom(height, gap);
  const auto black = fui::Paint::solid(fui::Color::Black);
  target.line({strip.x, strip.y}, {static_cast<int16_t>(strip.right() - 1), strip.y}, 2, black);
  auto text = golfui::inset(strip, {gap, gap, gap, gap});
  if (imprint.major != golfseason::Major::Count) {
    const auto y = static_cast<int16_t>(text.y + (text.height - CREST_HEIGHT) / 2);
    drawSeal(target, {text.x, y, CREST_HEIGHT, CREST_HEIGHT}, imprint.major, imprint.earned);
    text = golfui::inset(text, {0, 0, 0, static_cast<int16_t>(CREST_HEIGHT + 2 * gap)});
  }
  char date[GOLF_DATE_BUFFER_SIZE]{};
  const bool dated = golfFormatDate(imprint.date, date, sizeof(date));
  char label[80];
  if (imprint.number) {
    snprintf(label, sizeof(label), dated ? tr(STR_GOLF_EDITION_DATE_FORMAT) : tr(STR_GOLF_EDITION_FORMAT),
             static_cast<unsigned>(imprint.number), date);
  } else {
    snprintf(label, sizeof(label), "%s", date);
  }
  style.bold = true;
  if (!imprint.earned) return target.text(text, label, style);
  target.text(golfui::evenRow(text, 2, 0), label, style);
  style.bold = false;
  snprintf(label, sizeof(label), tr(STR_GOLF_STAMP_PLAYER_FORMAT), imprint.slot + 1u,
           I18N.get(golfseason::THEME_LABELS[golfseason::choice(imprint.major)]));
  target.text(golfui::evenRow(text, 2, 1), label, style);
}

}  // namespace golfart

#endif
