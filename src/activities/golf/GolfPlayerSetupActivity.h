#pragma once

#include <atomic>
#include <cstdint>
#include <string_view>

#include "GolfPlayerSetupPolicy.h"
#include "GolfUiLayout.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/CourseStore.h"
#include "util/ButtonNavigator.h"

class GolfPlayerSetupActivity final : public Activity, protected UiAppHost {
 public:
  GolfPlayerSetupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const GolfCourseFile& courseFile);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  using Phase = GolfPlayerSetupPhase;
  static constexpr freeink::ui::ActionId ACTION_ROW = 1;
  static constexpr int FRONT_INDEX = 0;
  static constexpr int BACK_INDEX = 1;
  static constexpr int COUNT_INDEX = 2;
  static constexpr int FIRST_PLAYER_INDEX = 3;
  static constexpr int START_INDEX = FIRST_PLAYER_INDEX + GolfRound::MAX_PLAYERS * 2;
  static constexpr int FIRST_COUNT_TOUCH_INDEX = START_INDEX + 1;
  static constexpr int SETUP_ACTION_COUNT = FIRST_COUNT_TOUCH_INDEX + GolfRound::MAX_PLAYERS;

  GolfCourseFile courseFile{};
  GolfCourse course{};
  GolfNineSelection selection{};
  GolfRound draft{};
  GolfPlayerTeeCache teeCache{};
  Phase phase = Phase::Setup;
  uint8_t playerCount = 1;
  uint8_t editingPlayer = 0;
  std::atomic<int> focusIndex{COUNT_INDEX};
  int setupFocus = COUNT_INDEX;
  ButtonNavigator buttonNavigator;
  bool ignoreKeyboardTouch = false;
  bool loadFailed = false;
  bool saveFailed = false;
  bool teeResolutionFailed = false;

  int listCount() const;
  void buildScreen(UiScreen& screen);
  void drawChoicePanel(UiScreen& screen, int bodyLine, int gap, int focused);
  void activateIndex(int index);
  void onBackButton();
  bool keepTouchFooter() const { return golfPlayerSetupKeepsTouchFooter(phase); }
  golfui::FooterLabels golfFooterLabels() const;
  const char* headerTitle() const;
  void navigateButtons();
  void drawChrome();

  bool rowIsEnabled(int index) const;
  int nextFocusableIndex(int current, int direction) const;
  void stepFocus(int direction);
  void choosePlayerCount(uint8_t count);
  void openChoice(int index, Phase choice, int selected);
  void returnToSetup();
  void editPlayerName(uint8_t player);
  bool applyPlayerName(uint8_t player, std::string_view name);
  void completeRound();
};
