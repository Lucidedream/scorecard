#pragma once

#include "GolfReviewFormat.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfPaths.h"
#include "golf/GolfRecap.h"
#include "golf/GolfRound.h"

// One player's highlights and personal bests for an archived round (CONTRACTS-V2 §50.2).
// Opens on the given slot; the other enabled players can be paged through.
class GolfRecapActivity final : public Activity, protected UiAppHost {
 public:
  GolfRecapActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* filename, uint8_t playerSlot);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return loading; }

 private:
  static constexpr uint8_t MAX_ROWS = 12;
  static constexpr freeink::ui::ActionId ACTION_GAMES = 1;
  static constexpr freeink::ui::ActionId ACTION_PLAYER = 2;

  // A row without a value spans the full width: a section header or a message.
  struct Row {
    bool isHeader = false;
    uint8_t hole = GOLF_NO_HOLE;
    char label[48]{};
    char value[24]{};
  };

  GolfRound round{};
  Row rows[MAX_ROWS]{};
  uint8_t rowCount = 0;
  uint8_t bestsStart = 0;  // first Personal bests row
  char archiveFilename[GOLF_ROUND_FILENAME_BUFFER_SIZE]{};
  char playerLabel[GOLF_PLAYER_LABEL_CAPACITY]{};
  freeink::ui::ButtonProps buttonProps{};
  uint8_t playerSlot;
  uint8_t tappedSlot = GolfRound::NO_PLAYER;  // pill tap waiting for loop()
  // render() reads rows, rowCount, bestsStart and playerLabel only when loaded && !loading.
  bool loading = true;
  bool loaded = false;

  static void screenTrampoline(UiScreen& screen, void* user);
  void buildScreen(UiScreen& screen);
  void drawPills(UiScreen& screen, freeink::ui::Rect rect);
  void drawRow(UiScreen& screen, freeink::ui::Rect rect, const Row& row) const;
  void load();
  void buildRows();
  bool canSwitchPlayer() const;
  void changePlayer(int delta);
  void showPlayer(uint8_t slot);
  Row& addRow(const char* label, bool isHeader = false);
  void addCountRow(const char* label, unsigned value);
  void addHoleRow(const char* label, uint8_t hole, int16_t toPar);
  void addHighlights();
  void addPersonalBests();
  bool hasGames() const;
  void openGames();
};
