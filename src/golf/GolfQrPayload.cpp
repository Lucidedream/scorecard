#include "GolfQrPayload.h"

#if defined(CROSSPOINT_GOLF)
#include <cstring>

#include "GolfPenalty.h"

namespace {
struct Writer {
  uint8_t* buffer;
  size_t capacity;
  size_t position = 0;
  bool ok = true;
  void bits(uint16_t value, uint8_t length) {
    for (int8_t bit = length - 1; bit >= 0; --bit) {
      if (position / 8 >= capacity) {
        ok = false;
        return;
      }
      if (position % 8 == 0) buffer[position / 8] = 0;
      buffer[position / 8] |= ((value >> bit) & 1) << (7 - position % 8);
      ++position;
    }
  }
  void nibble(uint8_t value) { bits(value, 4); }
  void byte(uint8_t value) { bits(value, 8); }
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
  uint8_t teeSlots[GOLF_MAX_PLAYERS]{};
  uint8_t teeRefs[GOLF_MAX_PLAYERS]{};
  uint8_t teeCount = 0;
  bool yardsFit = true;
  for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
    const auto& p = r.players[slot];
    if (!golfPlayerIsEnabled(p)) continue;
    if (!memchr(p.tee, 0, sizeof(p.tee))) return false;
    uint8_t tee = 0;
    while (tee < teeCount && strcmp(p.tee, r.players[teeSlots[tee]].tee) != 0) ++tee;
    if (tee == teeCount) teeSlots[teeCount++] = slot;
    teeRefs[slot] = tee;
    for (uint8_t h = 0; h < r.holeCount; ++h)
      if (p.yards[h] > 1023 || p.yards[h] != r.players[teeSlots[tee]].yards[h]) yardsFit = false;
  }
  // Reuse the caller's scratch when yardages exceed the QR budget.
  for (uint8_t attempt = yardsFit ? 0 : 1; attempt < 2; ++attempt) {
    const bool withYards = attempt == 0;
    Writer w{scratch, scratchCapacity < GOLF_QR_BINARY_CAPACITY ? scratchCapacity : GOLF_QR_BINARY_CAPACITY};
    w.byte(2);
    w.byte((r.hasSi ? 1 : 0) | (data.archived ? 2 : 0) | (data.penaltiesRecorded ? 4 : 0) |
           (data.fairwaysRecorded ? 8 : 0) | (data.repaired ? 16 : 0) | (withYards ? 32 : 0));
    w.byte(r.dateYmd & 255);
    w.byte(r.dateYmd >> 8);
    w.byte(r.holeCount);
    w.byte(players);
    w.byte(r.nines[0]);
    w.byte(r.nines[1]);
    w.text(r.courseName, sizeof(r.courseName));
    for (uint8_t n = 0; n < r.holeCount / 9; ++n) w.text(nineNames[n], GOLF_NINE_NAME_CAPACITY);
    w.byte(teeCount);
    for (uint8_t t = 0; t < teeCount; ++t) w.text(r.players[teeSlots[t]].tee, GOLF_TEE_CAPACITY);
    for (uint8_t slot = 0; slot < GOLF_MAX_PLAYERS; ++slot) {
      const auto& p = r.players[slot];
      if (!golfPlayerIsEnabled(p)) continue;
      w.byte(slot);
      w.text(p.name, sizeof(p.name));
      w.byte(teeRefs[slot]);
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
    if (withYards)
      for (uint8_t t = 0; t < teeCount; ++t)
        for (uint8_t h = 0; h < r.holeCount; ++h) w.bits(r.players[teeSlots[t]].yards[h], 10);
    const size_t bytes = (w.position + 7) / 8;
    const size_t chars = (bytes * 8 + 5) / 6;
    constexpr size_t PREFIX = sizeof(GOLF_REPORT_BASE_URL) - 1;
    if (!w.ok || PREFIX + chars >= linkCapacity || PREFIX + chars >= GOLF_QR_LINK_CAPACITY) continue;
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
  return false;
}
#endif
