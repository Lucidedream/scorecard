#include "GolfRecapActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FreeInkUIIcon.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "GolfGamesActivity.h"
#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"
#include "fontIds.h"
#include "golf/GolfCareerScan.h"
#include "golf/GolfRoundFile.h"
#include "golf/GolfRules.h"
#include "golf/GolfStats.h"

namespace fui = freeink::ui;

GolfRecapActivity::GolfRecapActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* filename,
                                     const uint8_t playerSlot)
    : Activity("GolfRecap", renderer, mappedInput), UiAppHost(renderer), playerSlot(playerSlot) {
  if (filename != nullptr) snprintf(archiveFilename, sizeof(archiveFilename), "%s", filename);
}

void GolfRecapActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  app.on(
      ACTION_GAMES, [](const fui::ActionEvent&, void* user) { static_cast<GolfRecapActivity*>(user)->openGames(); },
      this);
  // The history scan must not run inside touch dispatch, so only record the tap.
  app.on(
      ACTION_PLAYER,
      [](const fui::ActionEvent& event, void* user) {
        auto* self = static_cast<GolfRecapActivity*>(user);
        if (event.value < 0 || event.value >= GolfRound::MAX_PLAYERS) return;
        self->app.clearTapFlash();
        self->tappedSlot = static_cast<uint8_t>(event.value);
      },
      this);
  app.setScreen(&GolfRecapActivity::screenTrampoline, this);
  // Paint the "Reading rounds…" frame before the blocking SD reads.
  requestUpdateAndWait();
  load();
  requestUpdate();
}

void GolfRecapActivity::load() {
  char path[sizeof("/golf/rounds/") + GOLF_ROUND_FILENAME_BUFFER_SIZE];
  snprintf(path, sizeof(path), "/golf/rounds/%s", archiveFilename);
  // render() reads none of the round or rows until both flags are published.
  const bool ok = loadGolfRoundFile(path, round) && playerSlot < GolfRound::MAX_PLAYERS &&
                  golfPlayerIsEnabled(round.players[playerSlot]);
  if (ok) {
    buildRows();
  } else {
    LOG_ERR("GOLF", "Recap could not load the archived round");
  }
  RenderLock lock(*this);
  loaded = ok;
  loading = false;
}

void GolfRecapActivity::buildRows() {
  rowCount = 0;
  golfFormatPlayerLabel(playerSlot, round.players[playerSlot].name, tr(STR_GOLF_PLAYER_LABEL_FORMAT), playerLabel,
                        sizeof(playerLabel));
  addHighlights();
  addPersonalBests();
}

bool GolfRecapActivity::canSwitchPlayer() const { return loaded && golfEnabledPlayerCount(round) >= 2; }

void GolfRecapActivity::changePlayer(const int delta) {
  showPlayer(delta > 0 ? golfNextEnabledPlayer(round, playerSlot) : golfPreviousEnabledPlayer(round, playerSlot));
}

void GolfRecapActivity::showPlayer(const uint8_t slot) {
  if (slot == playerSlot || slot >= GolfRound::MAX_PLAYERS || !golfPlayerIsEnabled(round.players[slot])) return;
  {
    RenderLock lock(*this);
    playerSlot = slot;
    loading = true;
  }
  // Paint the "Reading rounds…" frame before the new history scan.
  requestUpdateAndWait();
  buildRows();
  {
    RenderLock lock(*this);
    loading = false;
  }
  requestUpdate();
}

GolfRecapActivity::Row& GolfRecapActivity::addRow(const char* label, const bool isHeader) {
  Row& row = rows[rowCount < MAX_ROWS ? rowCount++ : MAX_ROWS - 1];
  row = Row{};
  row.isHeader = isHeader;
  snprintf(row.label, sizeof(row.label), "%s", label);
  return row;
}

void GolfRecapActivity::addCountRow(const char* label, const unsigned value) {
  Row& row = addRow(label);
  snprintf(row.value, sizeof(row.value), "%u", value);
}

void GolfRecapActivity::addHoleRow(const char* label, const uint8_t hole, const int16_t toPar) {
  char score[12];
  golfFormatReviewToPar(toPar, tr(STR_GOLF_EVEN), tr(STR_GOLF_TO_PAR_POSITIVE_FORMAT),
                        tr(STR_GOLF_TO_PAR_NEGATIVE_FORMAT), score, sizeof(score));
  Row& row = addRow(label);
  row.hole = hole;
  snprintf(row.value, sizeof(row.value), tr(STR_GOLF_RECAP_HOLE_FORMAT), static_cast<unsigned>(hole + 1), score);
}

void GolfRecapActivity::addHighlights() {
  addRow(tr(STR_GOLF_RECAP_HIGHLIGHTS), true);
  if (!golfHasPar(round)) {
    addRow(tr(STR_GOLF_RECAP_NEEDS_PAR));
    return;
  }
  const GolfRecap recap = golfRecap(round, playerSlot);
  if (recap.bestHole == GOLF_NO_HOLE) {
    addRow(tr(STR_GOLF_RECAP_NO_HOLES));
    return;
  }
  addCountRow(tr(STR_GOLF_RECAP_BIRDIES), recap.birdies);
  addCountRow(tr(STR_GOLF_RECAP_PARS), recap.pars);
  addHoleRow(tr(STR_GOLF_RECAP_BEST_HOLE), recap.bestHole, recap.bestToPar);
  addHoleRow(tr(STR_GOLF_RECAP_WORST_HOLE), recap.worstHole, recap.worstToPar);
  Row& run = addRow(tr(STR_GOLF_RECAP_PAR_RUN));
  if (recap.runLength == 0) {
    snprintf(run.value, sizeof(run.value), "%s", tr(STR_GOLF_EM_DASH));
  } else {
    snprintf(run.value, sizeof(run.value), tr(STR_GOLF_RECAP_RUN_FORMAT), static_cast<unsigned>(recap.runLength),
             static_cast<unsigned>(recap.runStart + 1), static_cast<unsigned>(recap.runStart + recap.runLength));
  }
}

void GolfRecapActivity::addPersonalBests() {
  bestsStart = rowCount;
  addRow(tr(STR_GOLF_RECAP_PERSONAL_BESTS), true);
  GolfCareerTally current{};
  golfFoldCareerRound(round, playerSlot, current);
  if (current.rounds == 0) {
    addRow(tr(STR_GOLF_RECAP_NEEDS_18));
    return;
  }

  GolfCareerTally others{};
  auto scratch = makeUniqueNoThrow<GolfCareerScanScratch>();
  if (!scratch) {
    LOG_ERR("GOLF", "OOM: recap scan scratch (%u bytes)", static_cast<unsigned>(sizeof(GolfCareerScanScratch)));
    addRow(tr(STR_GOLF_RECAP_HISTORY_ERROR));
    return;
  }
  if (!golfScanCareer(*scratch, playerSlot, archiveFilename, others, nullptr, nullptr)) {
    addRow(tr(STR_GOLF_RECAP_HISTORY_ERROR));
    return;
  }

  const GolfPersonalBests bests = golfPersonalBests(current, others, golfHasPar(round));
  if (!bests.any()) {
    addRow(tr(STR_GOLF_RECAP_NO_BESTS));
    return;
  }
  if (bests.lowestRound) addCountRow(tr(STR_GOLF_STATS_LOWEST_ROUND), current.lowestRound);
  if (bests.lowestNine) addCountRow(tr(STR_GOLF_STATS_LOWEST_NINE), current.lowestNine);
  if (bests.fewestPutts) addCountRow(tr(STR_GOLF_STATS_FEWEST_PUTTS), current.fewestPutts);
  if (bests.mostPars) addCountRow(tr(STR_GOLF_STATS_MOST_PARS), current.mostPars);
  if (bests.bogeyFreeRun) addCountRow(tr(STR_GOLF_STATS_BOGEY_FREE), current.longestBogeyFreeRun);
}

bool GolfRecapActivity::hasGames() const { return loaded && (golfEnabledPlayerCount(round) >= 2 || golfHasPar(round)); }

void GolfRecapActivity::openGames() {
  app.clearTapFlash();
  if (!hasGames()) return;
  auto games = makeUniqueNoThrow<GolfGamesActivity>(renderer, mappedInput, round);
  if (!games) {
    LOG_ERR("GOLF", "OOM: side games activity (%u bytes)", static_cast<unsigned>(sizeof(GolfGamesActivity)));
    return;
  }
  startActivityForResult(std::move(games), nullptr);
}

void GolfRecapActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfRecapActivity*>(user)->buildScreen(screen);
}

void GolfRecapActivity::loop() {
  const bool switchable = canSwitchPlayer();
  golfui::FooterInput input(
      mappedInput, {tr(STR_BACK), hasGames() ? tr(STR_GOLF_GAMES) : "", switchable ? tr(STR_GOLF_BUTTON_PREVIOUS) : "",
                    switchable ? tr(STR_GOLF_BUTTON_NEXT) : ""});
  if (input.wasReleased(golfui::FooterAction::Back)) {
    finish();
    return;
  }
  if (input.wasReleased(golfui::FooterAction::Confirm)) {
    openGames();
    return;
  }
  if (switchable) {
    const int swipeDelta = golfui::pagingSwipeDelta(mappedInput);
    if (swipeDelta) {
      // Route first so no pressed state sticks; a swipe is never also a pill tap.
      routeTouch(mappedInput);
      tappedSlot = GolfRound::NO_PLAYER;
      changePlayer(swipeDelta);
      return;
    }
    const int frontDelta = input.releasedFrontNavigationDelta();
    if (frontDelta != 0) {
      changePlayer(frontDelta);
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::PageBack)) {
      changePlayer(-1);
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::PageForward)) {
      changePlayer(1);
      return;
    }
  }
  const auto route = routeTouch(mappedInput);
  const uint8_t tapped = tappedSlot;
  tappedSlot = GolfRound::NO_PLAYER;
  if (tapped != GolfRound::NO_PLAYER && tapped != playerSlot) {
    showPlayer(tapped);
    return;
  }
  if (route.routed && app.invalidated()) requestUpdate();
}

void GolfRecapActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);
  const bool pills = mappedInput.hasTouch() && canSwitchPlayer();
  const bool gamesButton = mappedInput.hasTouch() && hasGames();
  const auto layout = golfui::makeRecapLayout(screen.body(), pills, gamesButton, screen.theme().spaceMd);
  if (pills) drawPills(screen, layout.pills);
  if (gamesButton) {
    buttonProps = {};
    buttonProps.label = tr(STR_GOLF_GAMES);
    buttonProps.icon = fui::bitmapFromIcon(icon_land_plot_24);
    buttonProps.text = screen.theme().bodyText;
    buttonProps.text.bold = true;
    buttonProps.action = ACTION_GAMES;
    buttonProps.inputMask = fui::InputTouch;
    screen.button(buttonProps, layout.button);
  }

  const int rowsPerColumn = layout.twoColumns ? golfui::maxValue(bestsStart, rowCount - bestsStart) : rowCount;
  const int16_t rowHeight = static_cast<int16_t>(golfui::recapRowHeight(layout.columns[0], rowsPerColumn));
  for (uint8_t index = 0; index < rowCount; ++index) {
    const bool second = layout.twoColumns && index >= bestsStart;
    const fui::Rect column = layout.columns[second ? 1 : 0];
    const int position = second ? index - bestsStart : index;
    drawRow(screen, fui::Rect{column.x, static_cast<int16_t>(column.y + position * rowHeight), column.width, rowHeight},
            rows[index]);
  }
}

void GolfRecapActivity::drawPills(UiScreen& screen, const fui::Rect rect) {
  const uint8_t count = golfEnabledPlayerCount(round);
  uint8_t cell = 0;
  for (uint8_t slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
    if (!golfPlayerIsEnabled(round.players[slot])) continue;
    buttonProps = {};
    buttonProps.label = round.players[slot].name[0] ? round.players[slot].name : GOLF_DEFAULT_PLAYER_NAMES[slot];
    buttonProps.action = ACTION_PLAYER;
    buttonProps.value = slot;
    buttonProps.inputMask = fui::InputTouch;
    buttonProps.text = count > 2 ? screen.theme().smallText : screen.theme().bodyText;
    buttonProps.text.bold = true;
    buttonProps.text.maxLines = 1;
    buttonProps.state = slot == playerSlot ? fui::StateSelected : fui::StateNormal;
    const auto pill = golfui::tileCell(rect, count, cell++);
    char slotLabel[GOLF_PLAYER_LABEL_CAPACITY];
    const auto& style = buttonProps.text;
    if (screen.target().measureText(style.font, buttonProps.label, style).width >
        pill.width - buttonProps.padding.left - buttonProps.padding.right) {
      golfFormatPlayerLabel(slot, buttonProps.label, tr(STR_GOLF_PLAYER_LABEL_FORMAT), slotLabel, sizeof(slotLabel));
      buttonProps.label = slotLabel;
    }
    screen.button(buttonProps, pill);
  }
}

void GolfRecapActivity::drawRow(UiScreen& screen, const fui::Rect rect, const Row& row) const {
  const auto black = fui::Paint::solid(fui::Color::Black);
  const int16_t pad = static_cast<int16_t>(golfui::minValue(20, rect.width / 8));
  auto inner = golfui::inset(rect, {0, pad, 0, pad});
  auto labelStyle = screen.theme().bodyText;
  if (row.isHeader || rect.height < screen.target().lineHeight(labelStyle.font)) labelStyle = screen.theme().smallText;
  labelStyle.align = fui::TextAlign::Left;
  labelStyle.maxLines = 1;
  labelStyle.bold = row.isHeader;
  if (row.isHeader) {
    screen.target().fill(rect, black);
    labelStyle.color = fui::Color::White;
    screen.target().text(inner, row.label, labelStyle);
    return;
  }

  if (row.value[0] == '\0') {
    screen.target().text(inner, row.label, labelStyle);
  } else {
    if (row.hole != GOLF_NO_HOLE) {
      const auto side = inner.height;
      const fui::Rect scoreCell{static_cast<int16_t>(inner.right() - side), inner.y, side, side};
      golfui::drawHoleScore(renderer, scoreCell, round, round.players[playerSlot].score, row.hole, true,
                            golfui::ScoreView::Compact);
      inner.width -= side + screen.theme().spaceSm;
    }
    auto valueStyle = labelStyle;
    valueStyle.align = fui::TextAlign::Right;
    valueStyle.bold = true;
    const int gap = screen.theme().spaceSm;
    if (screen.target().measureText(labelStyle.font, row.label, labelStyle).width + gap +
            screen.target().measureText(valueStyle.font, row.value, valueStyle).width >
        inner.width) {
      labelStyle.font = valueStyle.font = screen.theme().smallText.font;
    }
    const int16_t valueWidth =
        golfui::minValue(inner.width / 2, screen.target().measureText(valueStyle.font, row.value, valueStyle).width);
    const int16_t labelWidth = inner.width - valueWidth - gap;
    screen.target().text({inner.x, inner.y, labelWidth, inner.height}, row.label, labelStyle);
    screen.target().text({static_cast<int16_t>(inner.right() - valueWidth), inner.y, valueWidth, inner.height},
                         row.value, valueStyle);
  }
  screen.target().line({rect.x, static_cast<int16_t>(rect.bottom() - 1)},
                       {static_cast<int16_t>(rect.right() - 1), static_cast<int16_t>(rect.bottom() - 1)}, 1, black);
}

void GolfRecapActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  // The round is stable once loaded; the label and rows also change on a player switch.
  const bool ready = loaded && !loading;
  golfui::drawHeader(renderer, layout.header, ready ? playerLabel : tr(STR_GOLF_RECAP),
                     loaded ? round.courseName : nullptr);
  if (!ready) {
    const int lineHeight = renderer.getLineHeight(UI_12_FONT_ID);
    renderer.drawCenteredText(UI_12_FONT_ID, layout.body.y + (layout.body.height - lineHeight) / 2,
                              loading ? tr(STR_GOLF_STATS_READING) : tr(STR_GOLF_RECAP_ERROR), true);
  } else {
    renderUi();
  }
  const bool switchable = canSwitchPlayer();
  golfui::drawFooter(renderer, mappedInput,
                     {tr(STR_BACK), hasGames() ? tr(STR_GOLF_GAMES) : "",
                      switchable ? tr(STR_GOLF_BUTTON_PREVIOUS) : "", switchable ? tr(STR_GOLF_BUTTON_NEXT) : ""});
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

#endif
