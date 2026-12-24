#include "GolfPlayerSetupActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstring>
#include <variant>

#include "GolfNavigation.h"
#include "GolfReviewFormat.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "golf/CourseOrder.h"
#include "golf/GolfNinePicker.h"
#include "golf/GolfRoundStore.h"
#include "golf/GolfRules.h"

namespace fui = freeink::ui;

GolfPlayerSetupActivity::GolfPlayerSetupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                 const GolfCourseFile& selectedCourseFile)
    : Activity("GolfPlayerSetup", renderer, mappedInput), UiAppHost(renderer), courseFile(selectedCourseFile) {}

void GolfPlayerSetupActivity::onEnter() {
  Activity::onEnter();
  {
    RenderLock lock(*this);
    phase = Phase::Setup;
    loadFailed = !CourseStore::load(courseFile, course);
    if (!loadFailed) {
      selection = golfDefaultNineSelection(course);
      const uint8_t defaultTee = golfFindPlayerTeeIndex(course, golfDefaultTee(course));
      loadFailed = defaultTee == UINT8_MAX || !golfComposeRound(course, selection, 0, draft);
      if (!loadFailed) {
        golfResetPlayerTeeCache(teeCache, defaultTee);
        golfSetPlayerCount(draft, playerCount, 1, course, teeCache);
      }
    }
    if (loadFailed) LOG_ERR("GOLF", "Player setup: course load or selection failed");
    focusIndex = rowIsEnabled(FRONT_INDEX) ? FRONT_INDEX : COUNT_INDEX;
    resetUi();
    app.on(
        ACTION_ROW,
        [](const fui::ActionEvent& event, void* user) {
          static_cast<GolfPlayerSetupActivity*>(user)->activateIndex(event.value);
        },
        this);
    app.setScreen(
        [](UiScreen& screen, void* user) { static_cast<GolfPlayerSetupActivity*>(user)->buildScreen(screen); }, this);
  }
  requestUpdate();
}

void GolfPlayerSetupActivity::loop() {
  if (ignoreKeyboardTouch) {
    int x = 0, y = 0;
    ignoreKeyboardTouch = mappedInput.isScreenTouchHeld(x, y);
    return;
  }
  golfui::FooterInput input(mappedInput, golfFooterLabels(), keepTouchFooter());
  if (input.wasReleased(golfui::FooterAction::Back)) {
    onBackButton();
    return;
  }
  if (loadFailed) return;
  if (input.wasReleased(golfui::FooterAction::Confirm)) {
    activateIndex(focusIndex);
    return;
  }
  const auto route = routeTouch(mappedInput);
  if (route) return;
  if (route.routed && app.invalidated()) requestUpdate();
  navigateButtons();
}

void GolfPlayerSetupActivity::render(RenderLock&&) {
  renderer.clearScreen();
  drawChrome();
  renderUi();
  golfui::drawFooter(renderer, mappedInput, golfFooterLabels(), keepTouchFooter());
  renderer.displayBuffer();
}

int GolfPlayerSetupActivity::listCount() const {
  if (loadFailed) return 0;
  switch (phase) {
    case Phase::Setup:
      return SETUP_ACTION_COUNT;
    case Phase::Count:
      return GolfRound::MAX_PLAYERS;
    case Phase::Front:
    case Phase::Back:
      return course.nineCount;
    case Phase::Tee:
      return course.teeCount;
  }
  return 0;
}

const char* GolfPlayerSetupActivity::headerTitle() const {
  return loadFailed ? tr(STR_GOLF_COURSE_LOAD_ERROR) : course.courseName;
}

bool GolfPlayerSetupActivity::rowIsEnabled(const int index) const {
  if (index < 0 || index >= listCount()) return false;
  if (phase != Phase::Setup) return true;
  if (index == FRONT_INDEX || index == BACK_INDEX) return course.nineCount > 1;
  if (index == COUNT_INDEX || index == START_INDEX) return true;
  if (index >= FIRST_COUNT_TOUCH_INDEX) return mappedInput.hasTouch();
  const int player = (index - FIRST_PLAYER_INDEX) / 2;
  const bool teeField = (index - FIRST_PLAYER_INDEX) % 2 != 0;
  return player < playerCount && golfPlayerIsEnabled(draft.players[player]) && (!teeField || course.teeCount > 1);
}

int GolfPlayerSetupActivity::nextFocusableIndex(const int current, const int direction) const {
  if (phase == Phase::Count) {
    return golfStepPlayerCount(static_cast<uint8_t>(current + 1), direction) - 1;
  }
  const int count = phase == Phase::Setup ? START_INDEX + 1 : listCount();
  if (count <= 0) return current;
  int candidate = current;
  for (int checked = 0; checked < count; ++checked) {
    candidate = (candidate + direction + count) % count;
    if (rowIsEnabled(candidate)) return candidate;
  }
  return current;
}

void GolfPlayerSetupActivity::stepFocus(const int direction) {
  const int selected = focusIndex;
  const int next = nextFocusableIndex(selected, direction);
  if (next == selected) return;
  focusIndex = next;
  requestUpdate();
}

void GolfPlayerSetupActivity::navigateButtons() {
  if (loadFailed) return;
  buttonNavigator.onNextRelease([this] { stepFocus(1); });
  buttonNavigator.onPreviousRelease([this] { stepFocus(-1); });
  buttonNavigator.onNextContinuous([this] { stepFocus(1); });
  buttonNavigator.onPreviousContinuous([this] { stepFocus(-1); });
}

void GolfPlayerSetupActivity::activateIndex(const int index) {
  if (!rowIsEnabled(index)) return;
  app.clearTapFlash();
  if (phase == Phase::Count) {
    choosePlayerCount(static_cast<uint8_t>(index + 1));
    return;
  }
  if (phase == Phase::Front || phase == Phase::Back || phase == Phase::Tee) {
    {
      RenderLock lock(*this);
      if (phase == Phase::Tee) {
        if (!golfSetPlayerTee(draft, playerCount, editingPlayer, static_cast<uint8_t>(index), course, teeCache)) {
          LOG_ERR("GOLF", "Player setup: invalid tee choice");
          return;
        }
      } else if (!golfChooseNine(course, selection, phase == Phase::Back, static_cast<uint8_t>(index))) {
        LOG_ERR("GOLF", "Player setup: invalid nine choice");
        return;
      }
      phase = Phase::Setup;
      focusIndex = setupFocus;
      saveFailed = false;
      teeResolutionFailed = false;
      closeRouting();
    }
    requestUpdate();
    return;
  }
  if (index >= FIRST_COUNT_TOUCH_INDEX) {
    choosePlayerCount(static_cast<uint8_t>(index - FIRST_COUNT_TOUCH_INDEX + 1));
  } else if (index == START_INDEX) {
    focusIndex = index;
    completeRound();
  } else if (index == COUNT_INDEX) {
    openChoice(index, Phase::Count, playerCount - 1);
  } else if (index == FRONT_INDEX || index == BACK_INDEX) {
    const bool back = index == BACK_INDEX;
    openChoice(index, back ? Phase::Back : Phase::Front, back ? selection.back : selection.front);
  } else {
    const uint8_t player = static_cast<uint8_t>((index - FIRST_PLAYER_INDEX) / 2);
    if ((index - FIRST_PLAYER_INDEX) % 2 == 0) {
      focusIndex = index;
      editPlayerName(player);
    } else {
      openChoice(index, Phase::Tee, teeCache[player]);
    }
  }
}

void GolfPlayerSetupActivity::choosePlayerCount(const uint8_t count) {
  {
    RenderLock lock(*this);
    golfSetPlayerCount(draft, playerCount, count, course, teeCache);
    phase = Phase::Setup;
    focusIndex = COUNT_INDEX;
    saveFailed = false;
    teeResolutionFailed = false;
    closeRouting();
  }
  requestUpdate();
}

void GolfPlayerSetupActivity::openChoice(const int index, const Phase choice, const int selected) {
  {
    RenderLock lock(*this);
    setupFocus = index;
    if (choice == Phase::Tee) editingPlayer = static_cast<uint8_t>((index - FIRST_PLAYER_INDEX) / 2);
    phase = choice;
    focusIndex = selected;
    closeRouting();
  }
  requestUpdate();
}

void GolfPlayerSetupActivity::returnToSetup() {
  {
    RenderLock lock(*this);
    phase = Phase::Setup;
    focusIndex = setupFocus;
    closeRouting();
  }
  requestUpdate();
}

void GolfPlayerSetupActivity::onBackButton() {
  app.clearTapFlash();
  if (phase != Phase::Setup) {
    returnToSetup();
  } else {
    openGolfSetup(activityManager, renderer, mappedInput);
  }
}

golfui::FooterLabels GolfPlayerSetupActivity::golfFooterLabels() const {
  if (loadFailed) return {tr(STR_BACK), "", "", ""};
  const char* confirm = phase == Phase::Setup && focusIndex == START_INDEX ? tr(STR_GOLF_START) : tr(STR_SELECT);
  return {tr(STR_BACK), confirm, tr(STR_DIR_UP), tr(STR_DIR_DOWN)};
}

bool GolfPlayerSetupActivity::applyPlayerName(const uint8_t player, const std::string_view name) {
  if (player >= playerCount || !golfPlayerNameHasVisibleText(name)) return false;
  GolfPlayer& target = draft.players[player];
  const size_t length = golfUtf8PrefixLength(name, GolfPlayer::NAME_CAPACITY - 1);
  if (length == 0) return false;
  memset(target.name, 0, sizeof(target.name));
  memcpy(target.name, name.data(), length);
  return true;
}

void GolfPlayerSetupActivity::editPlayerName(const uint8_t player) {
  if (player >= playerCount || !golfPlayerIsEnabled(draft.players[player])) return;
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(
      renderer, mappedInput, tr(STR_GOLF_PLAYER_NAME), draft.players[player].name,
      static_cast<size_t>(GolfPlayer::NAME_CAPACITY - 1), InputType::Text);
  if (!keyboard) {
    LOG_ERR("GOLF", "OOM: player name keyboard");
    requestUpdate();
    return;
  }
  {
    RenderLock lock(*this);
    closeRouting();
  }
  startActivityForResult(std::move(keyboard), [this, player](const ActivityResult& result) {
    // A held keyboard OK can finish before lift, directly over Start round.
    int x = 0, y = 0;
    ignoreKeyboardTouch = mappedInput.isScreenTouchHeld(x, y);
    if (result.isCancelled || !std::holds_alternative<KeyboardResult>(result.data)) return;
    const std::string& entered = std::get<KeyboardResult>(result.data).text;
    RenderLock lock(*this);
    if (!applyPlayerName(player, entered)) return;
    closeRouting();
    saveFailed = false;
    teeResolutionFailed = false;
  });
}

void GolfPlayerSetupActivity::completeRound() {
  {
    RenderLock lock(*this);
    teeResolutionFailed = !golfPrepareNewRound(draft, course, selection, playerCount, teeCache);
    saveFailed = false;
    closeRouting();
  }
  if (teeResolutionFailed) {
    LOG_ERR("GOLF", "Invalid tee or nine selection at round creation");
    requestUpdate();
    return;
  }

  GOLF_ROUND_STORE.setRound(draft);
  if (!GOLF_ROUND_STORE.saveToFile()) {
    {
      RenderLock lock(*this);
      saveFailed = true;
      closeRouting();
    }
    requestUpdate();
    return;
  }
  if (!openGolfScoring(activityManager, renderer, mappedInput)) requestUpdate();
}

#endif
