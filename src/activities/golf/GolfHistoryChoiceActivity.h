#pragma once

#include <cstdint>

#include "GolfReviewFormat.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfRound.h"

// All History destinations use the stable slot resolved by the player picker.
class GolfHistoryChoiceActivity final : public Activity, protected UiAppHost {
 public:
  GolfHistoryChoiceActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, uint8_t playerSlot,
                            const char* playerName);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr uint8_t TILE_COUNT = FREEINK_DEVICE_X4PRO ? 4 : 3;
  static constexpr freeink::ui::ActionId ACTION_TILE = 1;

  const uint8_t playerSlot;
  char playerName[GolfPlayer::NAME_CAPACITY]{};
  char playerLabel[GOLF_PLAYER_LABEL_CAPACITY]{};
  char roundsDetail[40]{};
  uint8_t selected = 0;
#if FREEINK_DEVICE_X4PRO
  bool indexReady = false;
#endif

  static void screenTrampoline(UiScreen& screen, void* user);
  static void actionTrampoline(const freeink::ui::ActionEvent& event, void* user);
  void buildScreen(UiScreen& screen);
  void moveSelection(int delta);
  void activateIndex(int index);
  const char* tileLabel(uint8_t index) const;
  const char* tileDetail(uint8_t index) const;
  freeink::ui::BitmapRef tileIcon(uint8_t index) const;
  uint32_t readRoundCount();
  void drawFooter() const;
};
