#pragma once

#include "GolfMajorPrint.h"
#include "GolfUiLayout.h"

namespace golfui {

inline constexpr int16_t CLUBHOUSE_GAP = 12;
inline constexpr int16_t CLUBHOUSE_ACTION_HEIGHT = 64;

struct ClubhouseLayout {
  fui::Rect hero{};
  fui::Rect print{};
  fui::Rect action{};
  fui::Rect resume{};
  fui::Rect grid{};
};

constexpr ClubhouseLayout clubhouseLayout(fui::Rect safe, const int headerBottom, const bool resume) {
  constexpr auto gap = CLUBHOUSE_GAP;
  // The control center owns the top 44 pixels, even on themes with a shorter header.
  const auto top = static_cast<int16_t>(maxValue(44, maxValue(headerBottom, safe.y)) - safe.y + gap);
  const auto body = inset(safe, {top, gap, gap, gap});
  const bool wide = body.width > body.height;
  const int extra = resume ? CLUBHOUSE_ACTION_HEIGHT + gap : 0;
  auto primary = body;
  ClubhouseLayout result{};
  if (wide) {
    primary.width = minValue(body.width * 3 / 5, golfart::WIDTH + 2 * gap);
    result.grid = inset(body, {0, 0, 0, static_cast<int16_t>(primary.width + gap)});
  } else {
    primary.height = minValue(body.height / 2 + extra, golfart::HEIGHT + 4 * gap + CLUBHOUSE_ACTION_HEIGHT + extra);
    result.grid = inset(body, {static_cast<int16_t>(primary.height + gap), 0, 0, 0});
  }
  result.hero = inset(primary, {0, 0, static_cast<int16_t>(extra), 0});
  if (resume) result.resume = inset(primary, {static_cast<int16_t>(result.hero.height + gap), 0, 0, 0});
  result.print = inset(result.hero, {0, 0, CLUBHOUSE_ACTION_HEIGHT, 0});
  result.action = inset(result.hero, {result.print.height, 0, 0, 0});
  return result;
}

// The optional Plugins/OPDS slot sits between the two regular pairs in navigation order.
constexpr fui::Rect clubhouseTool(const fui::Rect grid, const bool extraSlot, const uint8_t index) {
  if (index >= (extraSlot ? 5 : 4)) return {};
  const int rows = extraSlot ? 3 : 2;
  constexpr int16_t half = CLUBHOUSE_GAP / 2;
  if (extraSlot && index == 2) return inset(evenRow(grid, rows, 1), {half, 0, half, 0});
  const auto row = index < 2 ? inset(evenRow(grid, rows, 0), {0, 0, half, 0})
                             : inset(evenRow(grid, rows, rows - 1), {half, 0, 0, 0});
  const bool right = index == 1 || index == (extraSlot ? 4 : 3);
  return right ? inset(tileCell(row, 2, 1), {0, 0, 0, half}) : inset(tileCell(row, 2, 0), {0, half, 0, 0});
}

}  // namespace golfui
