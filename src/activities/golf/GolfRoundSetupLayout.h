#pragma once

#include "GolfUiLayout.h"

namespace golfui {

// All controls are derived from the same safe body used by the golf chrome.
struct RoundSetupLayout {
  fui::Rect summary{};
  fui::Rect nines{};
  fui::Rect countLabel{};
  fui::Rect counts{};
  fui::Rect rosterLabel{};
  fui::Rect roster{};
  fui::Rect error{};
  fui::Rect start{};
  int16_t gap = 0;
  bool landscape = false;
};

constexpr fui::Rect setupTakeTop(fui::Rect& available, const int height, const int gap = 0) {
  const int16_t taken = clampValue(height, 0, available.height);
  const fui::Rect result{available.x, available.y, available.width, taken};
  const int advance = taken + minValue(gap, available.height - taken);
  available.y += advance;
  available.height -= advance;
  return result;
}

constexpr fui::Rect setupTakeBottom(fui::Rect& available, const int height, const int gap = 0) {
  const int16_t taken = clampValue(height, 0, available.height);
  const fui::Rect result{available.x, static_cast<int16_t>((available.y + available.height) - taken), available.width,
                         taken};
  available.height -= taken + minValue(gap, available.height - taken);
  return result;
}

constexpr RoundSetupLayout makeRoundSetupLayout(fui::Rect body, const int bodyLine, const int smallLine,
                                                const int spacing, const bool hasError) {
  RoundSetupLayout result{};
  result.gap = clampValue(spacing, 2, 10);
  const int gap = result.gap;
  body = inset(body, {result.gap, result.gap, result.gap, result.gap});
  result.landscape = body.width > body.height;
  result.summary = setupTakeTop(body, bodyLine + gap, gap);
  result.start = setupTakeBottom(body, maxValue(bodyLine + 2 * gap, 60), gap);
  if (hasError) result.error = setupTakeBottom(body, smallLine + gap, gap);

  fui::Rect left = body;
  fui::Rect right = body;
  if (result.landscape) {
    left.width = clampValue((body.width - gap) * 43 / 100, 0, body.width);
    right.x = (left.x + left.width) + minValue(gap, body.width - left.width);
    right.width = maxValue((body.x + body.width) - right.x, 0);
  }
  const int nineHeight = bodyLine + 2 * smallLine + 2 * gap;
  result.nines = setupTakeTop(left, nineHeight, gap);
  const int countHeight = maxValue(bodyLine + 2 * gap, 44);
  if (result.landscape) {
    result.countLabel = setupTakeTop(left, bodyLine, gap);
    result.counts = setupTakeTop(left, countHeight, gap);
  } else {
    result.counts = setupTakeTop(left, countHeight, gap);
    result.countLabel = result.counts;
    result.countLabel.width = result.counts.width / 4;
    result.counts.x += result.countLabel.width;
    result.counts.width -= result.countLabel.width;
  }
  if (!result.landscape) right = left;
  result.rosterLabel = setupTakeTop(right, smallLine, gap);
  // Keep all four fixed row positions, even when fewer players are active.
  right.height = minValue(right.height, 4 * maxValue(bodyLine + 2 * gap, 52));
  result.roster = right;
  return result;
}

constexpr fui::Rect setupNineCell(const RoundSetupLayout& layout, const uint8_t count, const uint8_t index) {
  fui::Rect cell = tileCell(layout.nines, count, index);
  if (count == 2) {
    const auto gap = clampValue(layout.gap, 0, cell.width);
    if (index == 1) cell.x += gap;
    cell.width -= gap;
  }
  return cell;
}

constexpr fui::Rect setupCountCell(const RoundSetupLayout& layout, const uint8_t index) {
  const auto cell = tileCell(layout.counts, GOLF_MAX_PLAYERS, index);
  const auto gap = clampValue(layout.gap / 2, 0, cell.width / 2);
  return inset(cell, {0, gap, 0, gap});
}

constexpr fui::Rect setupRosterCell(const fui::Rect row, const bool tee, const int gap) {
  // Reserve just over half of every row for the tee label and optional distance.
  const int nameWidth = row.width * 45 / 100;
  const int split = row.x + nameWidth;
  const int halfGap = clampValue(gap / 2, 0, minValue(nameWidth, row.width - nameWidth));
  if (tee) {
    return {static_cast<int16_t>(split + halfGap), row.y, static_cast<int16_t>((row.x + row.width) - split - halfGap),
            row.height};
  }
  return {row.x, row.y, static_cast<int16_t>(nameWidth - halfGap), row.height};
}

constexpr fui::Rect setupPlayerCell(const RoundSetupLayout& layout, const uint8_t index, const bool tee) {
  const auto row = evenRow(layout.roster, GOLF_MAX_PLAYERS, index);
  const int16_t gap = clampValue(layout.gap / 4, 0, row.height / 2);
  return setupRosterCell(inset(row, {gap, 0, gap, 0}), tee, layout.gap);
}

struct RoundSetupChoiceLayout {
  fui::Rect panel{};
  fui::Rect title{};
  fui::Rect choices{};
};

constexpr RoundSetupChoiceLayout makeRoundSetupChoiceLayout(const fui::Rect body, const uint8_t count,
                                                            const int bodyLine, const int spacing) {
  const int16_t gap = clampValue(spacing, 2, 10);
  const int16_t width = clampValue(body.width - 4 * gap, 0, minValue(body.width, 520));
  const int16_t height = clampValue(bodyLine + 4 * gap + count * maxValue(bodyLine + 2 * gap, 44), 0,
                                    body.height - minValue(2 * gap, body.height));
  RoundSetupChoiceLayout result{};
  result.panel = {static_cast<int16_t>(body.x + (body.width - width) / 2),
                  static_cast<int16_t>(body.y + (body.height - height) / 2), width, height};
  result.choices = inset(result.panel, {gap, gap, gap, gap});
  result.title = setupTakeTop(result.choices, bodyLine + gap, gap);
  return result;
}

}  // namespace golfui
