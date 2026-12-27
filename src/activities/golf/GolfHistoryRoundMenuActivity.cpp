#include "GolfHistoryRoundMenuActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FreeInkUIIcon.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "GolfCardActivity.h"
#include "GolfGamesActivity.h"
#include "GolfHoleReviewActivity.h"
#include "GolfNavigation.h"
#include "GolfRecapActivity.h"
#include "GolfReviewFormat.h"
#include "GolfRoundExportActivity.h"
#include "GolfStatisticsActivity.h"
#include "GolfTiles.h"
#include "GolfUiLayout.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"
#include "components/icons/listIcons.h"
#include "golf/GolfRoundFile.h"
#include "golf/RoundArchive.h"

namespace fui = freeink::ui;

namespace {
enum class HistoryAction : uint8_t {
  ViewCard,
  HoleByHole,
  Statistics,
  Recap,
  SideGames,
  Send,
  EditRound,
  DeleteRound,
  None
};

constexpr HistoryAction historyActionAt(const int index, const bool touch) {
  if (index < 0 || index >= GOLF_HISTORY_MENU_ROWS) return HistoryAction::None;
  constexpr HistoryAction TOUCH[GOLF_HISTORY_MENU_ROWS] = {
      HistoryAction::ViewCard,  HistoryAction::HoleByHole, HistoryAction::Statistics, HistoryAction::Recap,
      HistoryAction::SideGames, HistoryAction::Send,       HistoryAction::EditRound,  HistoryAction::DeleteRound};
  constexpr HistoryAction LIST[GOLF_HISTORY_MENU_ROWS] = {
      HistoryAction::ViewCard, HistoryAction::HoleByHole, HistoryAction::EditRound, HistoryAction::Statistics,
      HistoryAction::Recap,    HistoryAction::SideGames,  HistoryAction::Send,      HistoryAction::DeleteRound};
  return touch ? TOUCH[index] : LIST[index];
}

const char* historyActionLabel(const HistoryAction action, const bool multiplayer) {
  switch (action) {
    case HistoryAction::ViewCard:
      return tr(STR_GOLF_VIEW_CARD);
    case HistoryAction::HoleByHole:
      return tr(STR_GOLF_HOLE_BY_HOLE);
    case HistoryAction::Statistics:
      return tr(STR_GOLF_STATISTICS);
    case HistoryAction::Recap:
      return tr(STR_GOLF_RECAP);
    case HistoryAction::SideGames:
      return tr(STR_GOLF_GAMES);
    case HistoryAction::Send:
      return tr(STR_GOLF_EXPORT_SEND);
    case HistoryAction::EditRound:
      return tr(STR_GOLF_EDIT_ROUND);
    case HistoryAction::DeleteRound:
      return multiplayer ? tr(STR_GOLF_REMOVE_PLAYER) : tr(STR_GOLF_DELETE_ROUND);
    case HistoryAction::None:
      return "";
  }
  return "";
}
}  // namespace

GolfHistoryRoundMenuActivity::GolfHistoryRoundMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                           const GolfRound& archivedRound, const char* filename,
                                                           const uint8_t selectedPlayerSlot)
    : GolfUiListActivity("GolfHistoryMenu", renderer, mappedInput),
      round(archivedRound),
      playerSlot(selectedPlayerSlot) {
  if (filename != nullptr) snprintf(archiveFilename, sizeof(archiveFilename), "%s", filename);
}

void GolfHistoryRoundMenuActivity::onEnter() {
  snprintf(deletePrompt, sizeof(deletePrompt), "/golf/rounds/%s", archiveFilename);
  if (!loadGolfRoundFile(deletePrompt, round)) {
    LOG_ERR("GOLF", "Failed to reload archived menu");
    finish();
    return;
  }
  const bool touch = mappedInput.hasTouch();
  const bool multiplayer = golfEnabledPlayerCount(round) > 1;
  for (uint8_t i = 0; i < ROW_COUNT; ++i) {
    rows[i] = {};
    rows[i].label = historyActionLabel(historyActionAt(i, touch), multiplayer);
    rows[i].value = touch ? nullptr : ">";
    rows[i].actionValue = i;
  }
  if (playerSlot >= GolfRound::MAX_PLAYERS || !golfPlayerIsEnabled(round.players[playerSlot])) {
    LOG_ERR("GOLF", "Archived menu selected invalid player slot %u", playerSlot);
    finish();
    return;
  }
  const GolfPlayer& player = selectedPlayer();
  golfFormatRoundStatus(round, player.score, tr(STR_GOLF_EVEN), tr(STR_GOLF_TO_PAR_POSITIVE_FORMAT),
                        tr(STR_GOLF_TO_PAR_NEGATIVE_FORMAT), tr(STR_GOLF_ROUND_STATUS_FORMAT), status, sizeof(status));
  golfFormatPlayerLabel(playerSlot, player.name, tr(STR_GOLF_PLAYER_LABEL_FORMAT), infoLine1, sizeof(infoLine1));
  snprintf(infoLine2, sizeof(infoLine2), tr(STR_GOLF_ROUND_INFO_HOLES_FORMAT), static_cast<unsigned>(round.holeCount),
           golfTeeDisplayLabel(player.tee));
  UiListActivity::onEnter();
}

bool GolfHistoryRoundMenuActivity::handleCustomInput() {
  if (!mappedInput.hasTouch() || mappedInput.wasBackGesture()) return false;
  const auto swipe = mappedInput.wasSwipe();
  if (swipe != MappedInputManager::SwipeDir::Up && swipe != MappedInputManager::SwipeDir::Down) return false;
  routeTouch(mappedInput);
  return true;
}

void GolfHistoryRoundMenuActivity::activateIndex(const int index) {
  app.clearTapFlash();
  switch (historyActionAt(index, mappedInput.hasTouch())) {
    case HistoryAction::ViewCard: {
      auto card = makeUniqueNoThrow<GolfCardActivity>(renderer, mappedInput, round);
      if (!card) {
        LOG_ERR("GOLF", "OOM: archived card activity");
        return;
      }
#if FREEINK_DEVICE_X4PRO
      card->setImprint(archiveFilename, playerSlot);
#endif
      startActivityForResult(std::move(card), nullptr);
      return;
    }
    case HistoryAction::HoleByHole: {
      auto holes = makeUniqueNoThrow<GolfHoleReviewActivity>(renderer, mappedInput, round, playerSlot);
      if (!holes) {
        LOG_ERR("GOLF", "OOM: hole review activity");
        return;
      }
      startActivityForResult(std::move(holes), nullptr);
      return;
    }
    case HistoryAction::EditRound:
      openGolfEdit(*this, renderer, mappedInput, archiveFilename, round, playerSlot);
      return;
    case HistoryAction::Statistics: {
      auto statistics = makeUniqueNoThrow<GolfStatisticsActivity>(renderer, mappedInput, round, playerSlot);
      if (!statistics) {
        LOG_ERR("GOLF", "OOM: statistics activity");
        return;
      }
      startActivityForResult(std::move(statistics), nullptr);
      return;
    }
    case HistoryAction::Recap: {
      auto recap = makeUniqueNoThrow<GolfRecapActivity>(renderer, mappedInput, archiveFilename, playerSlot);
      if (!recap) {
        LOG_ERR("GOLF", "OOM: recap activity (%u bytes)", static_cast<unsigned>(sizeof(GolfRecapActivity)));
        return;
      }
      startActivityForResult(std::move(recap), nullptr);
      return;
    }
    case HistoryAction::SideGames: {
      auto games = makeUniqueNoThrow<GolfGamesActivity>(renderer, mappedInput, round);
      if (!games) {
        LOG_ERR("GOLF", "OOM: side games activity (%u bytes)", static_cast<unsigned>(sizeof(GolfGamesActivity)));
        return;
      }
      startActivityForResult(std::move(games), nullptr);
      return;
    }
    case HistoryAction::Send: {
      auto transfer =
          makeUniqueNoThrow<GolfRoundExportActivity>(renderer, mappedInput, round, playerSlot, true, archiveFilename);
      if (!transfer) {
        LOG_ERR("GOLF", "OOM: archived export activity");
        {
          RenderLock lock(*this);
          exportFailed = true;
        }
        requestUpdate();
        return;
      }
      {
        RenderLock lock(*this);
        exportFailed = false;
      }
      startActivityForResult(std::move(transfer), nullptr);
      return;
    }
    case HistoryAction::DeleteRound:
      confirmDelete();
      return;
    case HistoryAction::None:
      return;
  }
}

void GolfHistoryRoundMenuActivity::confirmDelete() {
  deleteFailed = false;
  const char* title = nullptr;
  if (golfEnabledPlayerCount(round) <= 1) {
    char date[GOLF_DATE_BUFFER_SIZE];
    if (golfFormatDate(round.dateYmd, date, sizeof(date))) {
      snprintf(deletePrompt, sizeof(deletePrompt), tr(STR_GOLF_DELETE_DATED_PROMPT_FORMAT), round.courseName, date);
    } else {
      snprintf(deletePrompt, sizeof(deletePrompt), tr(STR_GOLF_DELETE_UNDATED_PROMPT_FORMAT), round.courseName);
    }
    title = tr(STR_GOLF_DELETE_ROUND);
  } else {
    snprintf(deletePrompt, sizeof(deletePrompt), tr(STR_GOLF_REMOVE_PLAYER_PROMPT_FORMAT), selectedPlayer().name);
    title = tr(STR_GOLF_REMOVE_PLAYER);
  }
  auto confirmation = makeUniqueNoThrow<ConfirmationActivity>(renderer, mappedInput, title, deletePrompt);
  if (!confirmation) {
    LOG_ERR("GOLF", "OOM: delete confirmation");
    return;
  }
  startActivityForResult(std::move(confirmation),
                         [this](const ActivityResult& result) { completeDelete(!result.isCancelled); });
}

void GolfHistoryRoundMenuActivity::completeDelete(const bool confirmed) {
  if (!confirmed) return;
  const bool wholeRound = golfEnabledPlayerCount(round) <= 1;
  const bool ok =
      wholeRound ? RoundArchive::remove(archiveFilename) : RoundArchive::removePlayer(archiveFilename, playerSlot);
  if (ok) {
    finish();
    return;
  }
  deleteFailed = true;
  requestUpdate();
}

void GolfHistoryRoundMenuActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);
  if (mappedInput.hasTouch()) {
    screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
    drawTouchMenu(screen);
    return;
  }

  const int16_t smallLine = screen.target().lineHeight(screen.theme().smallText.font);
  const int16_t bodyLine = screen.target().lineHeight(screen.theme().bodyText.font);
  const int16_t rowMinimum = bodyLine > smallLine ? bodyLine : smallLine;
  const auto layout = golfui::makeMenuInfoLayout(screen.body(), ROW_COUNT, rowMinimum, smallLine * 2 + 16);
  screen.takeBottom(layout.info.height);

  listProps = {};
  listProps.items = rows;
  listProps.count = ROW_COUNT;
  listProps.action = ACTION_ROW;
  listProps.inputMask = fui::InputTouch;
  listProps.rowHeight = layout.rowHeight;
  listProps.rowGap = 0;
  listProps.scrollIndicator = false;
  syncListViewport(screen, listProps);
  screen.list(listProps, layout.menu.height);

  auto infoStyle = screen.theme().smallText;
  infoStyle.align = fui::TextAlign::Left;
  const fui::Rect band = golfui::inset(layout.info, fui::Insets{8, 18, 8, 18});
  if (deleteFailed || exportFailed) {
    screen.target().text(band, deleteFailed ? tr(STR_GOLF_DELETE_ERROR) : tr(STR_GOLF_EXPORT_ERROR), infoStyle);
    return;
  }
  const int16_t lineHeight = static_cast<int16_t>(band.height / 2);
  screen.target().text(fui::Rect{band.x, band.y, band.width, lineHeight}, infoLine1, infoStyle);
  screen.target().text(fui::Rect{band.x, static_cast<int16_t>(band.y + lineHeight), band.width, lineHeight}, infoLine2,
                       infoStyle);
}

void GolfHistoryRoundMenuActivity::drawTouchMenu(UiScreen& screen) {
  const auto gap = screen.theme().spaceMd;
  auto ctxStyle = screen.theme().smallText;
  ctxStyle.align = fui::TextAlign::Center;
  if (deleteFailed || exportFailed) {
    snprintf(touchContext, sizeof(touchContext), "%s",
             deleteFailed ? tr(STR_GOLF_DELETE_ERROR) : tr(STR_GOLF_EXPORT_ERROR));
  } else {
    snprintf(touchContext, sizeof(touchContext), "%s%s%s", infoLine1, tr(STR_GOLF_TEE_JOIN), infoLine2);
  }
  screen.target().text(screen.takeTop(screen.target().lineHeight(ctxStyle.font) + gap, gap), touchContext, ctxStyle);
  const auto body = golfui::inset(screen.body(), {0, 0, gap, 0});
  const int selected = nav.selected.load();
  for (uint8_t i = 0; i < ROW_COUNT; ++i) {
    const auto cell = golfui::roundMenuCell(body, ROW_COUNT, i, gap);
    const auto action = historyActionAt(i, true);
    if (i < ROW_COUNT - 2) {
      const auto& icon = action == HistoryAction::ViewCard     ? icon_table_32
                         : action == HistoryAction::HoleByHole ? icon_list_32
                         : action == HistoryAction::Statistics ? icon_chart_column_32
                         : action == HistoryAction::Recap      ? icon_book_open_32
                         : action == HistoryAction::SideGames  ? icon_land_plot_32
                                                               : icon_smartphone_32;
      golfui::drawTile(screen, cell, ACTION_ROW, i, selected == i, fui::bitmapFromIcon(icon), rows[i].label);
    } else {
      buttonProps = {};
      buttonProps.action = ACTION_ROW;
      buttonProps.value = i;
      buttonProps.inputMask = fui::InputTouch;
      buttonProps.label = rows[i].label;
      buttonProps.icon =
          fui::bitmapFromIcon(action == HistoryAction::EditRound ? icon_scroll_text_24 : icon_trash_2_24);
      buttonProps.text = body.width < body.height ? screen.theme().smallText : screen.theme().bodyText;
      buttonProps.text.align = fui::TextAlign::Center;
      buttonProps.text.bold = true;
      buttonProps.state = selected == i ? fui::StateSelected : fui::StateNormal;
      screen.button(buttonProps, cell);
    }
  }
}

void GolfHistoryRoundMenuActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, round.courseName, status);
}

void GolfHistoryRoundMenuActivity::drawFooter() {
  golfui::drawFooter(renderer, mappedInput, {tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN)});
}

#endif
