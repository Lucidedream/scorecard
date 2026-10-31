#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "GolfPenalty.h"
#include "GolfQrCode.h"
#include "GolfQrPayload.h"
#include "GolfStats.h"

int main(int argc, char** argv) {
  const unsigned players = argc > 1 ? atoi(argv[1]) : 4;
  const unsigned holes = argc > 2 ? atoi(argv[2]) : 18;
  if (players < 1 || players > 4 || (holes != 9 && holes != 18)) return 1;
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
    golfSetTee(player, "White");
    for (unsigned h = 0; h < holes; ++h) {
      auto& s = player.score;
      if (h == holes - 1) continue;  // Unentered hole.
      s.in100[h] = 2 + h % 3;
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
  uint8_t scratch[GOLF_QR_BINARY_CAPACITY];
  char link[GOLF_QR_LINK_CAPACITY];
  size_t bytes;
  if (!golfEncodeQrLink(data, nines, scratch, sizeof(scratch), link, sizeof(link), bytes)) return 2;
  printf(
      "{\"link\":\"%s\",\"bytes\":%zu,\"version\":%u,\"round\":{\"course\":\"%s\",\"dateYmd\":%u,\"holeCount\":%u,"
      "\"nines\":[2,%u],\"nineNames\":[\"%s\"%s],\"par\":[",
      link, bytes, golfqr::versionForBytes(strlen(link)), r.courseName, r.dateYmd, holes, r.nines[1], nines[0],
      holes == 18 ? ",\"West\"" : "");
  for (unsigned h = 0; h < holes; ++h) printf("%s%u", h ? "," : "", r.par[h]);
  printf("],\"si\":[");
  for (unsigned h = 0; h < holes; ++h) printf("%s%u", h ? "," : "", r.si[h]);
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
    printf(
        "],\"stats\":{\"score\":%u,\"par\":%u,\"toPar\":%d,\"putts\":%u,\"in100\":%u,\"out100\":%u,\"short\":%u,"
        "\"penalties\":%u,\"thru\":%u,\"onePutts\":%u,\"threePutts\":%u,\"fir\":%u,\"firAnswered\":%u,\"firEligible\":%"
        "u,\"gir\":%u,\"girEligible\":%u,\"scrambles\":%u,\"scrambleChances\":%u,\"sandSaves\":%u,\"sandChances\":%u}}",
        golfScore(r, s), golfParTotal(r, s), golfToPar(r, s), golfPuttsTotal(r, s), golfIn100Total(r, s),
        golfLongTotal(r, s), golfShortTotal(r, s), golfPenaltyTotal(r, s), golfThru(r, s), golfOnePutts(r, s),
        golfThreePutts(r, s), golfFairwaysHit(r, s), golfFairwaysAnswered(r, s), golfFairwaysEligible(r, s),
        golfGreensInRegulation(r, s), golfGreensEligible(r, s), golfScrambles(r, s), golfScrambleChances(r, s),
        golfSandSaves(r, s), golfSandSaveChances(r, s));
  }
  puts("]}}");
}
