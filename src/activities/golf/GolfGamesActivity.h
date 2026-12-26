#pragma once

#include "GolfReviewFormat.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfRound.h"

// Skins, Stableford points and match play for one group round (CONTRACTS-V2 §50.1).
class GolfGamesActivity final : public Activity, protected UiAppHost {
 public:
  // Live round: copies the in-progress round from the store in onEnter().
  GolfGamesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("GolfGames", renderer, mappedInput), UiAppHost(renderer) {}

  // Archived round: renders this copy and never touches the store.
  GolfGamesActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const GolfRound& archivedRound)
      : Activity("GolfGames", renderer, mappedInput), UiAppHost(renderer), round(archivedRound), archived(true) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr uint8_t MAX_ROWS = GolfRound::MAX_PLAYERS + 1;
  static constexpr uint8_t DATA_COLS = 3;
  static constexpr int16_t CELL_PADDING = 6;

  GolfRound round{};
  char cells[MAX_ROWS][DATA_COLS][16]{};
  char playerLabels[GolfRound::MAX_PLAYERS][GOLF_PLAYER_LABEL_CAPACITY]{};
  char skinsNote[64]{};
  char matchNote[64]{};
  uint8_t rowCount = 1;
  bool archived = false;

  static void screenTrampoline(UiScreen& screen, void* user);
  void buildScreen(UiScreen& screen);
  void fillCells();
};
