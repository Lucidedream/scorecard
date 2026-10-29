#pragma once

#include <cstdint>

namespace golfmenu {
enum Row : uint8_t { VIEW_CARD, HOLE_MAP, ABANDON, FINISH, SEND, TIPS, ROW_COUNT, SAVE_CHANGES, DISCARD_CHANGES };

constexpr Row rowAt(int index) { return index >= 0 && index < ROW_COUNT ? static_cast<Row>(index) : ROW_COUNT; }
constexpr int rowCount(bool editing) { return editing ? 5 : ROW_COUNT; }
constexpr Row rowAt(int index, bool editing) {
  if (!editing) return rowAt(index);
  constexpr Row EDIT_ROWS[] = {VIEW_CARD, HOLE_MAP, SAVE_CHANGES, DISCARD_CHANGES, TIPS};
  return index >= 0 && index < rowCount(true) ? EDIT_ROWS[index] : ROW_COUNT;
}
}  // namespace golfmenu
