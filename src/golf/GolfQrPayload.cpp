#include "GolfQrPayload.h"

#if defined(CROSSPOINT_GOLF)
#include <cstring>

#include "GolfPenalty.h"

namespace {
struct Writer {
  uint8_t* buffer;
  size_t capacity;
  size_t nibbles = 0;
  bool ok = true;
  void nibble(uint8_t value) {
    if (nibbles / 2 >= capacity) {
      ok = false;
      return;
    }
    if (nibbles % 2)
      buffer[nibbles / 2] |= value & 15;
    else
      buffer[nibbles / 2] = value << 4;
    ++nibbles;
  }
  void byte(uint8_t value) {
    nibble(value >> 4);
    nibble(value & 15);
  }
  void count(uint8_t value) {
    nibble(value < 15 ? value : 15);
    if (value >= 15) byte(value);
  }
  void text(const char* value, size_t capacity) {
    const size_t length = value ? strnlen(value, capacity) : 0;
    if (length >= capacity) {
      ok = false;
      return;
    }
    byte(length);
    for (size_t i = 0; i < length; ++i) byte(static_cast<uint8_t>(value[i]));
  }
};
}  // namespace

bool golfEncodeQrLink(const GolfExportData& data, const char* const (&nineNames)[2], uint8_t* scratch,
                      size_t scratchCapacity, char* link, size_t linkCapacity, size_t& written) {
  written = 0;
  if (link && linkCapacity) link[0] = 0;
  const auto& r = data.round;
  const uint8_t players = golfEnabledPlayerCount(r);
  if (!scratch || !link || !data.detailed || (r.holeCount != 9 && r.holeCount != 18) || !players) return false;
  Writer w{scratch, scratchCapacity < GOLF_QR_BINARY_CAPACITY ? scratchCapacity : GOLF_QR_BINARY_CAPACITY};
  w.byte(1);
  w.byte((r.hasSi ? 1 : 0) | (data.archived ? 2 : 0) | (data.penaltiesRecorded ? 4 : 0) |
         (data.fairwaysRecorded ? 8 : 0) | (data.repaired ? 16 : 0));
  w.byte(r.dateYmd & 255);
  w.byte(r.dateYmd >> 8);
  w.byte(r.holeCount);
  w.byte(players);
  w.byte(r.nines[0]);
  w.byte(r.nines[1]);
  w.text(r.courseName, sizeof(r.courseName));
  for (uint8_t n = 0; n < r.holeCount / 9; ++n) w.text(nineNames[n], GOLF_NINE_NAME_CAPACITY);
  for (const auto& p : r.players) {
    if (!golfPlayerIsEnabled(p)) continue;
    w.byte(&p - r.players);
    w.text(p.name, sizeof(p.name));
    w.text(p.tee, sizeof(p.tee));
  }
  for (uint8_t h = 0; h < r.holeCount; ++h) w.count(r.par[h]);
  if (r.hasSi)
    for (uint8_t h = 0; h < r.holeCount; ++h) w.count(r.si[h]);
  for (const auto& p : r.players) {
    if (!golfPlayerIsEnabled(p)) continue;
    for (uint8_t h = 0; h < r.holeCount; ++h) {
      const auto& s = p.score;
      w.count(s.in100[h]);
      w.count(s.out100[h]);
      w.count(s.putts[h]);
      w.count(golfHazardsForHole(s, h));
      w.count(golfObsForHole(s, h));
      w.nibble(static_cast<uint8_t>(golfFairwayState(s, h)) | (golfGreensideBunker(s, h) ? 4 : 0));
    }
  }
  if (!w.ok) return false;
  const size_t bytes = (w.nibbles + 1) / 2;
  const size_t chars = (bytes * 8 + 5) / 6;
  constexpr size_t PREFIX = sizeof(GOLF_REPORT_BASE_URL) - 1;
  if (PREFIX + chars >= linkCapacity || PREFIX + chars >= GOLF_QR_LINK_CAPACITY) return false;
  memcpy(link, GOLF_REPORT_BASE_URL, PREFIX);
  static constexpr char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  uint32_t bits = 0;
  uint8_t available = 0;
  size_t pos = PREFIX;
  for (size_t i = 0; i < bytes; ++i) {
    bits = (bits << 8) | scratch[i];
    available += 8;
    while (available >= 6) {
      available -= 6;
      link[pos++] = ALPHABET[(bits >> available) & 63];
    }
  }
  if (available) link[pos++] = ALPHABET[(bits << (6 - available)) & 63];
  link[pos] = 0;
  written = bytes;
  return true;
}
#endif
