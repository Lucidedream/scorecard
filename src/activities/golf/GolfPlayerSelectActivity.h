#pragma once

#include <atomic>
#include <cstdint>

#include "GolfReviewFormat.h"
#include "GolfUiListActivity.h"
#include "golf/GolfHistory.h"
#include "golf/GolfIndexMigrate.h"

class GolfPlayerSelectActivity final : public GolfUiListActivity {
 public:
  GolfPlayerSelectActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : GolfUiListActivity("GolfPlayerSel", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;

 private:
  static constexpr uint8_t ROW_COUNT = GolfRound::MAX_PLAYERS;
  static_assert(sizeof(std::atomic<bool>) == 1, "Selector refresh flag must stay one byte");

  GolfPlayerNamesReader playerNames{};
  GolfIndexMigrator recovery{};
  freeink::ui::ListItem rows[ROW_COUNT]{};
  freeink::ui::ListProps listProps{};
  char playerNamesSnapshot[ROW_COUNT][GolfPlayer::NAME_CAPACITY]{};
  char playerLabels[ROW_COUNT][GOLF_PLAYER_LABEL_CAPACITY]{};
  char roundCountLabels[ROW_COUNT][24]{};
  uint8_t rowSlots[ROW_COUNT]{};
  char chunk[128]{};
  std::atomic<bool> refreshPending{true};
  uint8_t presentMask = 0;
  uint8_t rowCount = 0;
  bool loadError = false;

  int listCount() const override { return rowCount; }
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
  void onRowAction(const freeink::ui::ActionEvent& event) override;
  void drawChrome() override;
  golfui::FooterLabels golfFooterLabels() const override;
  const char* headerTitle() const override;

  void scanPlayers();
  void publishPlayers(bool success);
  bool rowIsEnabled(int index) const;
  bool openPlayer(uint8_t slot, bool finishOnReturn);
};
