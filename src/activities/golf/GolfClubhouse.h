#pragma once

#if CROSSPOINT_GOLF && FREEINK_DEVICE_X4PRO

#include "GolfMajorPrint.h"
#include "components/UiAppHost.h"

class GolfClubhouse final : private UiAppHost {
 public:
  explicit GolfClubhouse(GfxRenderer& renderer);

  void begin(bool plugins, bool opds);
  int firstTool() const { return resumeDetail[0] ? 2 : 1; }
  bool refreshDate() { return season.refreshDate(); }
  int tapped(const MappedInputManager& input);
  void paint(int selection);

 private:
  GfxRenderer& renderer;
  golfart::HomeSeason season{};
  char resumeDetail[64]{};
  bool hasPlugins = false;
  bool hasExtra = false;
  int selected = 0;

  void draw(UiScreen& screen);
};

#endif
