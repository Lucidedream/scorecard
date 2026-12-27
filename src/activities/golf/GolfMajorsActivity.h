#pragma once

#include <memory>

#include "GolfReviewFormat.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfMajorsScan.h"

class GolfMajorsActivity final : public Activity, protected UiAppHost {
 public:
  GolfMajorsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, uint8_t slot, const char* label);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::Reading; }
  bool skipLoopDelay() override { return state == State::Reading; }

 private:
  enum class State : uint8_t { Reading, NoClock, Error, Ready };
  State state = State::Reading;
  const uint8_t playerSlot;
  char playerLabel[GOLF_PLAYER_LABEL_CAPACITY]{};
  GolfMajors majors{};
  std::unique_ptr<GolfMajorsScan> scan;

  void buildScreen(UiScreen& screen);
  void drawMajor(UiScreen& screen, freeink::ui::Rect row, uint8_t index) const;
};
