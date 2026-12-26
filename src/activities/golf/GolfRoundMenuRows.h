#pragma once

#include <cstdint>

namespace golfmenu {
enum Row : uint8_t {
  VIEW_CARD,
  HOLE_MAP,
  ABANDON,
  FINISH,
  SEND,
  TIPS,
  GAMES,
  ROW_COUNT,
  SAVE_CHANGES,
  DISCARD_CHANGES
};

constexpr Row rowAt(int index) { return index >= 0 && index < ROW_COUNT ? static_cast<Row>(index) : ROW_COUNT; }
constexpr int rowCount(bool editing) { return editing ? 5 : ROW_COUNT; }
constexpr Row rowAt(int index, bool editing) {
  if (!editing) return rowAt(index);
  constexpr Row EDIT_ROWS[] = {VIEW_CARD, HOLE_MAP, SAVE_CHANGES, DISCARD_CHANGES, TIPS};
  return index >= 0 && index < rowCount(true) ? EDIT_ROWS[index] : ROW_COUNT;
}

constexpr Row actionAt(int index, bool editing, bool touch) {
  if (!touch) return rowAt(index, editing);
  if (index < 0 || index >= rowCount(editing)) return ROW_COUNT;
  constexpr Row LIVE[] = {VIEW_CARD, HOLE_MAP, SEND, TIPS, GAMES, FINISH, ABANDON};
  constexpr Row EDIT[] = {VIEW_CARD, HOLE_MAP, TIPS, SAVE_CHANGES, DISCARD_CHANGES};
  return editing ? EDIT[index] : LIVE[index];
}
}  // namespace golfmenu
