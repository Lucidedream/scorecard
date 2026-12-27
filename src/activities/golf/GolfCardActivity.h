#pragma once

#include "GolfReviewFormat.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfRound.h"
#if FREEINK_DEVICE_X4PRO
#include "GolfStamp.h"
#endif

class GolfCardActivity final : public Activity, protected UiAppHost {
 public:
  // Live round: the card copies the in-progress group round from the store in onEnter().
  GolfCardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("GolfCard", renderer, mappedInput), UiAppHost(renderer) {}

  // Archived round: the card renders this group copy and never touches the store.
  GolfCardActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const GolfRound& archivedRound)
      : Activity("GolfCard", renderer, mappedInput), UiAppHost(renderer), round(archivedRound), archived(true) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
#if FREEINK_DEVICE_X4PRO
  void setImprint(const char* filename, uint8_t slot);
#endif

 private:
  static constexpr freeink::ui::ActionId ACTION_TAB = 1;

  // GolfRound is 922 bytes. Activities are heap-owned, so the live/archive snapshot
  // stays here rather than consuming the embedded activity task stack.
  GolfRound round{};
#if FREEINK_DEVICE_X4PRO
  golfart::Imprint imprint{};
#endif
  freeink::ui::TabItem segmentTabs[2]{};
  freeink::ui::TabBarProps tabProps{};
  freeink::ui::ButtonProps pillProps{};
  uint8_t playerSlots[GolfRound::MAX_PLAYERS]{};
  char playerLabels[GolfRound::MAX_PLAYERS][GOLF_PLAYER_LABEL_CAPACITY]{};
  uint8_t playerCount = 0;
  uint8_t activeTab = 0;
  bool firstPaint = true;
  bool archived = false;
  bool hasYards = false;

  static void screenTrampoline(UiScreen& screen, void* user);
  static void tabTrampoline(const freeink::ui::ActionEvent& event, void* user);
  void buildScreen(UiScreen& screen);
  void buildCard(UiScreen& screen, freeink::ui::Rect table, bool portrait);
  void drawScoreCell(freeink::ui::Rect cell, uint8_t slot, uint8_t hole) const;
  void collectPlayers();
  void changeTab(int delta);
  void drawFooter() const;
};
