#include "GolfRoundMenuActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FreeInkUIIcon.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>

#include "GolfCardActivity.h"
#include "GolfGamesActivity.h"
#include "GolfNavigation.h"
#include "GolfReviewFormat.h"
#include "GolfRoundExportActivity.h"
#include "GolfTiles.h"
#include "GolfTipListActivity.h"
#include "GolfUiLayout.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"
#include "components/icons/listIcons.h"
#include "golf/GolfRoundStore.h"

namespace fui = freeink::ui;

namespace {
const char* actionLabel(const golfmenu::Row action) {
  switch (action) {
    case golfmenu::VIEW_CARD:
      return tr(STR_GOLF_VIEW_CARD);
    case golfmenu::HOLE_MAP:
      return tr(STR_GOLF_HOLE_MAP);
    case golfmenu::SEND:
      return tr(STR_GOLF_EXPORT_SEND);
    case golfmenu::TIPS:
      return tr(STR_GOLF_TIPS);
    case golfmenu::GAMES:
      return tr(STR_GOLF_GAMES);
    case golfmenu::FINISH:
      return tr(STR_GOLF_FINISH_ROUND);
    case golfmenu::ABANDON:
      return tr(STR_GOLF_ABANDON_ROUND);
    case golfmenu::SAVE_CHANGES:
      return tr(STR_GOLF_SAVE_CHANGES);
    case golfmenu::DISCARD_CHANGES:
      return tr(STR_GOLF_DISCARD_CHANGES);
    case golfmenu::ROW_COUNT:
      return "";
  }
  return "";
}

void drawRoundContext(UiAppHost::UiScreen& screen) {
  const auto& round = GOLF_ROUND_STORE.getRound();
  char player[GOLF_PLAYER_LABEL_CAPACITY];
  golfFormatPlayerLabel(round.currentPlayer, round.players[round.currentPlayer].name, tr(STR_GOLF_PLAYER_LABEL_FORMAT),
                        player, sizeof(player));
  char context[80];
  snprintf(context, sizeof(context), tr(STR_GOLF_MENU_CONTEXT_FORMAT), static_cast<unsigned>(round.currentHole + 1),
           player);
  const auto gap = screen.theme().spaceMd;
  auto style = screen.theme().bodyText;
  style.align = fui::TextAlign::Center;
  screen.target().text(screen.takeTop(screen.target().lineHeight(style.font) + gap, gap), context, style);
}
}  // namespace

void GolfRoundMenuActivity::onEnter() {
  editing = GOLF_ROUND_STORE.isEditing();
  for (int i = 0; i < listCount(); ++i) {
    rows[i].label = actionLabel(golfmenu::actionAt(i, editing, mappedInput.hasTouch()));
    rows[i].actionValue = i;
  }
  UiListActivity::onEnter();
}

const char* GolfRoundMenuActivity::headerTitle() const {
  if (errorMessage) return errorMessage;
  if (!mappedInput.hasTouch()) return tr(STR_GOLF_APP_TITLE);
  return editing ? tr(STR_GOLF_EDIT_ROUND) : tr(STR_GOLF_ROUND_MENU);
}

bool GolfRoundMenuActivity::handleCustomInput() {
  if (!mappedInput.hasTouch() || mappedInput.wasBackGesture()) return false;
  const auto swipe = mappedInput.wasSwipe();
  if (swipe != MappedInputManager::SwipeDir::Up && swipe != MappedInputManager::SwipeDir::Down) return false;
  routeTouch(mappedInput);
  return true;
}

void GolfRoundMenuActivity::activateIndex(const int index) {
  app.clearTapFlash();
  switch (golfmenu::actionAt(index, editing, mappedInput.hasTouch())) {
    case golfmenu::VIEW_CARD: {
      auto card = makeUniqueNoThrow<GolfCardActivity>(renderer, mappedInput);
      if (!card) {
        LOG_ERR("GOLF", "OOM: card activity");
        return;
      }
      startActivityForResult(std::move(card), nullptr);
      return;
    }
    case golfmenu::HOLE_MAP:
      openGolfCourseMap(*this, renderer, mappedInput);
      return;
    case golfmenu::SEND: {
      const auto& round = GOLF_ROUND_STORE.getRound();
      auto transfer =
          makeUniqueNoThrow<GolfRoundExportActivity>(renderer, mappedInput, round, round.currentPlayer, false);
      if (!transfer) {
        LOG_ERR("GOLF", "OOM: export activity");
        {
          RenderLock lock(*this);
          errorMessage = tr(STR_GOLF_EXPORT_ERROR);
        }
        requestUpdate();
        return;
      }
      startActivityForResult(std::move(transfer), nullptr);
      return;
    }
    case golfmenu::TIPS: {
      auto tips = makeUniqueNoThrow<GolfTipListActivity>(renderer, mappedInput);
      if (!tips) {
        LOG_ERR("GOLF", "OOM: tip list activity");
        return;
      }
      startActivityForResult(std::move(tips), nullptr);
      return;
    }
    case golfmenu::GAMES: {
      auto games = makeUniqueNoThrow<GolfGamesActivity>(renderer, mappedInput);
      if (!games) {
        LOG_ERR("GOLF", "OOM: side games activity (%u bytes)", static_cast<unsigned>(sizeof(GolfGamesActivity)));
        return;
      }
      startActivityForResult(std::move(games), nullptr);
      return;
    }
    case golfmenu::SAVE_CHANGES:
      confirmAction(PendingAction::Save);
      return;
    case golfmenu::DISCARD_CHANGES:
      confirmAction(PendingAction::Discard);
      return;
    case golfmenu::ABANDON:
      confirmAction(PendingAction::Abandon);
      return;
    case golfmenu::FINISH:
      confirmAction(PendingAction::Finish);
      return;
    case golfmenu::ROW_COUNT:
      return;
  }
}

void GolfRoundMenuActivity::confirmAction(const PendingAction action) {
  pendingAction = action;
  const char* heading = action == PendingAction::Finish ? tr(STR_GOLF_FINISH_ROUND) : tr(STR_GOLF_ABANDON_ROUND);
  const char* body = action == PendingAction::Finish ? tr(STR_GOLF_FINISH_PROMPT) : tr(STR_GOLF_ABANDON_PROMPT);
  if (action == PendingAction::Save) {
    heading = tr(STR_GOLF_SAVE_CHANGES);
    body = tr(STR_GOLF_SAVE_CHANGES_PROMPT);
  }
  if (action == PendingAction::Discard) {
    heading = tr(STR_GOLF_DISCARD_CHANGES);
    body = tr(STR_GOLF_DISCARD_CHANGES_PROMPT);
  }
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, heading, body);
  if (!confirmation) {
    LOG_ERR("GOLF", "OOM: round confirmation");
    pendingAction = PendingAction::None;
    return;
  }
  startActivityForResult(std::move(confirmation),
                         [this](const ActivityResult& result) { completeAction(!result.isCancelled); });
}

void GolfRoundMenuActivity::completeAction(const bool confirmed) {
  if (!confirmed) {
    pendingAction = PendingAction::None;
    return;
  }

  if (editing && (pendingAction == PendingAction::Save || pendingAction == PendingAction::Discard)) {
    const bool save = pendingAction == PendingAction::Save;
    pendingAction = PendingAction::None;
    if (!completeGolfEdit(activityManager, renderer, mappedInput, save)) {
      errorMessage = tr(STR_GOLF_EDIT_SAVE_ERROR);
      requestUpdate();
    }
    return;
  }
  if (pendingAction == PendingAction::Finish) {
    pendingAction = PendingAction::None;
    if (!finishGolfRound(activityManager, renderer, mappedInput)) {
      errorMessage = tr(STR_GOLF_ARCHIVE_ERROR);
      requestUpdate();
    }
    return;
  }

  const bool success = pendingAction == PendingAction::Abandon && GOLF_ROUND_STORE.clear();
  pendingAction = PendingAction::None;
  errorMessage = success ? nullptr : tr(STR_GOLF_ABANDON_ERROR);
  if (success) {
    clearGolfRoundDirty();
    openGolfHome(activityManager, renderer, mappedInput);
  } else {
    requestUpdate();
  }
}

void GolfRoundMenuActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(layout.contentMargins);
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  if (mappedInput.hasTouch()) {
    drawTouchMenu(screen);
    return;
  }
  listProps = {};
  listProps.items = rows;
  listProps.count = listCount();
  listProps.action = ACTION_ROW;
  listProps.inputMask = fui::InputTouch;
  syncListViewport(screen, listProps);
  screen.list(listProps);
}

void GolfRoundMenuActivity::drawTouchMenu(UiScreen& screen) const {
  drawRoundContext(screen);
  const auto gap = screen.theme().spaceMd;
  const auto body = golfui::inset(screen.body(), {0, 0, gap, 0});
  const int selected = nav.selected.load();
  const uint8_t count = listCount();
  for (uint8_t i = 0; i < count; ++i) {
    const auto cell = golfui::roundMenuCell(body, count, i, gap);
    const auto action = golfmenu::actionAt(i, editing, true);
    if (i < count - 2) {
      const auto& icon = action == golfmenu::VIEW_CARD  ? icon_table_32
                         : action == golfmenu::HOLE_MAP ? icon_map_32
                         : action == golfmenu::SEND     ? icon_smartphone_32
                         : action == golfmenu::GAMES    ? icon_land_plot_32
                                                        : icon_lightbulb_32;
      golfui::drawTile(screen, cell, ACTION_ROW, i, selected == i, fui::bitmapFromIcon(icon), rows[i].label);
    } else {
      fui::ButtonProps button{};
      button.action = ACTION_ROW;
      button.value = i;
      button.inputMask = fui::InputTouch;
      button.label = rows[i].label;
      if (action == golfmenu::FINISH) button.icon = fui::bitmapFromIcon(icon_flag_24);
      if (action == golfmenu::ABANDON) button.icon = fui::bitmapFromIcon(icon_circle_x_24);
      if (action == golfmenu::SAVE_CHANGES) button.icon = fui::bitmapFromIcon(icon_circle_check_24);
      if (action == golfmenu::DISCARD_CHANGES) button.icon = fui::bitmapFromIcon(icon_circle_x_24);
      button.text = button.icon && body.width < body.height ? screen.theme().smallText : screen.theme().bodyText;
      button.text.align = fui::TextAlign::Center;
      button.text.bold = true;
      button.state = selected == i ? fui::StateSelected : fui::StateNormal;
      screen.button(button, cell);
    }
  }
}

void GolfRoundMenuActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, headerTitle());
}

#endif
