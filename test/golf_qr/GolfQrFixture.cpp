#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "GolfPenalty.h"
#include "GolfQrCode.h"
#include "GolfQrPayload.h"
#include "GolfStats.h"

namespace {
void jsonString(const std::string& value) {
  putchar('"');
  for (unsigned char c : value) {
    if (c == '"' || c == '\\') {
      putchar('\\');
      putchar(c);
    } else if (c < 32)
      printf("\\u%04x", c);
    else
      putchar(c);
  }
  putchar('"');
}
std::string exportText(GolfExportData& data, uint8_t slot) {
  data.playerSlot = slot;
  GolfRoundExport cursor;
  if (!cursor.begin(data, GolfExportFormat::Text, golfExportTranslate)) exit(3);
  char block[GolfRoundExport::BLOCK_CAPACITY];
  std::string output;
  while (!cursor.done()) {
    size_t bytes;
    if (!cursor.next(block, sizeof(block), bytes)) exit(4);
    output.append(block, bytes);
  }
  return output;
}
}  // namespace
int main(int argc, char** argv) {
  const unsigned players = argc > 1 ? atoi(argv[1]) : 4;
  const unsigned holes = argc > 2 ? atoi(argv[2]) : 18;
  if (players < 1 || players > 4 || (holes != 9 && holes != 18)) return 1;
  const char* mode = argc > 3 ? argv[3] : "normal";
  const bool legacy = strcmp(mode, "legacy") == 0;
  const bool shared = strcmp(mode, "shared") == 0;
  const bool dropped = strcmp(mode, "drop") == 0;
  const bool unknown = strcmp(mode, "unknown") == 0;
  GolfExportData data{};
  auto& r = data.round;
  r.holeCount = holes;
  r.hasSi = true;
  r.dateYmd = (26 << 9) | (10 << 5) | 31;
  r.nines[0] = 2;
  r.nines[1] = holes == 9 ? 255 : 0;
  strcpy(r.courseName, "Synthetic 山 & <course>");
  const char* nines[2] = {"East 山", "West"};
  for (unsigned h = 0; h < holes; ++h) {
    r.par[h] = 3 + h % 3;
    r.si[h] = h + 1;
  }
  for (unsigned p = 0; p < players; ++p) {
    auto& player = r.players[players == 1 ? 3 : p];
    snprintf(player.name, sizeof(player.name), "Synthetic %u", p + 1);
    static constexpr const char* TEES[] = {"Blue", "White", "Red", "Black"};
    golfSetTee(player, legacy || shared ? "White" : TEES[p]);
    for (unsigned h = 0; h < holes; ++h)
      player.yards[h] = legacy ? 0 : (h == 0 ? 1023 : h == holes - 1 ? 0 : 100 + h * 7 + (shared ? 0 : p * 20));
    for (unsigned h = 0; h < holes; ++h) {
      auto& s = player.score;
      if (h == holes - 1) continue;  // Unentered hole.
      s.in100[h] = legacy ? 2 + h % 3 : (2 + h % 3 < h % 4 ? h % 4 : 2 + h % 3);
      s.out100[h] = 1 + p;
      s.putts[h] = h % 4;
      if (h % 5 == 0) golfAppendPenalty(s, h, GolfField::Out100, GolfPenaltyKind::Ob);
      if (h % 7 == 0) golfAppendPenalty(s, h, GolfField::In100, GolfPenaltyKind::Hazard);
      golfSetFairwayState(s, h, static_cast<GolfFairwayState>(h % 3));
      golfSetGreensideBunker(s, h, h % 4 == 0);
    }
    if (p == 0) {
      player.score.in100[1] = 15;
      player.score.out100[2] = 90;
      player.score.putts[3] = 16;
      player.score.in100[3] = 20;
    }
  }
  if (dropped) {
    memset(r.courseName, 'C', 39);
    nines[0] = "ABCDEFGHIJK";
    nines[1] = "LMNOPQRSTUV";
    for (unsigned p = 0; p < players; ++p) {
      auto& player = r.players[players == 1 ? 3 : p];
      memset(player.name, 'P', 23);
      memset(player.tee, 'T', 11);
      player.tee[0] = 'A' + p;
    }
  }
  if (unknown) {
    r.hasSi = false;
    r.dateYmd = 0;
    for (auto& par : r.par) par = 0;
    data.archived = false;
    data.penaltiesRecorded = false;
    data.fairwaysRecorded = false;
    data.repaired = true;
  }
  uint8_t scratch[GOLF_QR_BINARY_CAPACITY];
  char link[GOLF_QR_LINK_CAPACITY];
  size_t bytes;
  if (!golfEncodeQrLink(data, nines, scratch, sizeof(scratch), link, sizeof(link), bytes)) return 2;
  printf(
      "{\"link\":\"%s\",\"bytes\":%zu,\"version\":%u,\"round\":{\"course\":\"%s\",\"dateYmd\":%u,\"holeCount\":%u,"
      "\"nines\":[2,%u],\"nineNames\":[\"%s\"%s],\"par\":[",
      link, bytes, golfqr::versionForBytes(strlen(link)), r.courseName, r.dateYmd, holes, r.nines[1], nines[0],
      holes == 18 ? (dropped ? ",\"LMNOPQRSTUV\"" : ",\"West\"") : "");
  for (unsigned h = 0; h < holes; ++h) printf("%s%u", h ? "," : "", r.par[h]);
  printf("],\"hasSi\":%s,\"archived\":%s,\"penaltiesRecorded\":%s,\"fairwaysRecorded\":%s,\"repaired\":%s,\"si\":[",
         r.hasSi ? "true" : "false", data.archived ? "true" : "false", data.penaltiesRecorded ? "true" : "false",
         data.fairwaysRecorded ? "true" : "false", data.repaired ? "true" : "false");
  for (unsigned h = 0; h < holes; ++h) printf("%s%u", h ? "," : "", r.hasSi ? r.si[h] : 0);
  printf("],\"players\":[");
  for (unsigned p = 0; p < players; ++p) {
    const auto& player = r.players[players == 1 ? 3 : p];
    const auto& s = player.score;
    printf("%s{\"slot\":%u,\"name\":\"%s\",\"tee\":\"%s\",\"holes\":[", p ? "," : "", players == 1 ? 3 : p, player.name,
           player.tee);
    for (unsigned h = 0; h < holes; ++h)
      printf("%s{\"in100\":%u,\"out100\":%u,\"putts\":%u,\"hazards\":%u,\"obs\":%u,\"fairway\":%u,\"bunker\":%s}",
             h ? "," : "", s.in100[h], s.out100[h], s.putts[h], golfHazardsForHole(s, h), golfObsForHole(s, h),
             static_cast<unsigned>(golfFairwayState(s, h)), golfGreensideBunker(s, h) ? "true" : "false");
    printf("],\"yards\":[");
    for (unsigned h = 0; h < holes; ++h) printf("%s%u", h ? "," : "", (scratch[1] & 32) ? player.yards[h] : 0);
    printf(
        "],\"stats\":{\"score\":%u,\"par\":%u,\"toPar\":%d,\"putts\":%u,\"in100\":%u,\"out100\":%u,\"short\":%u,"
        "\"penalties\":%u,\"thru\":%u,\"onePutts\":%u,\"threePutts\":%u,\"fir\":%u,\"firAnswered\":%u,\"firEligible\":%"
        "u,\"gir\":%u,\"girEligible\":%u,\"scrambles\":%u,\"scrambleChances\":%u,\"sandSaves\":%u,\"sandChances\":%u},"
        "\"text\":",
        golfScore(r, s), golfParTotal(r, s), golfToPar(r, s), golfPuttsTotal(r, s), golfIn100Total(r, s),
        golfLongTotal(r, s), golfShortTotal(r, s), golfPenaltyTotal(r, s), golfThru(r, s), golfOnePutts(r, s),
        golfThreePutts(r, s), golfFairwaysHit(r, s), golfFairwaysAnswered(r, s), golfFairwaysEligible(r, s),
        golfGreensInRegulation(r, s), golfGreensEligible(r, s), golfScrambles(r, s), golfScrambleChances(r, s),
        golfSandSaves(r, s), golfSandSaveChances(r, s));
    auto reference = data;
    if (!(scratch[1] & 32))
      for (auto& candidate : reference.round.players) memset(candidate.yards, 0, sizeof(candidate.yards));
    jsonString(exportText(reference, players == 1 ? 3 : p));
    putchar('}');
  }
  puts("]}}");
}
