#include "GolfCardActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <cstdio>

#include "GolfNavigation.h"
#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "golf/GolfPenalty.h"
#include "golf/GolfRoundStore.h"
#include "golf/GolfStats.h"
#if FREEINK_DEVICE_X4PRO
#include "golf/GolfMajors.h"
#endif

namespace fui = freeink::ui;

#if FREEINK_DEVICE_X4PRO
void GolfCardActivity::setImprint(const char* filename, const uint8_t slot) {
  imprint = golfart::makeImprint(filename, round.dateYmd, slot, golfCompletedRound(round, slot));
}
#endif

void GolfCardActivity::onEnter() {
  Activity::onEnter();
  if (!archived) round = GOLF_ROUND_STORE.getRound();
  collectPlayers();
  resetUi();
  app.on(ACTION_TAB, &GolfCardActivity::tabTrampoline, this);
  app.setScreen(&GolfCardActivity::screenTrampoline, this);
  firstPaint = true;
  requestUpdate();
}

void GolfCardActivity::collectPlayers() {
  playerCount = 0;
  hasYards = true;
  for (uint8_t slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
    if (!golfPlayerIsEnabled(round.players[slot])) continue;
    playerSlots[playerCount] = slot;
    golfFormatPlayerLabel(slot, round.players[slot].name, tr(STR_GOLF_PLAYER_LABEL_FORMAT), playerLabels[playerCount],
                          sizeof(playerLabels[playerCount]));
    // One distance column is only meaningful when all players share it.
    for (uint8_t h = 0; h < round.holeCount; ++h) {
      const auto yards = round.players[slot].yards[h];
      if (!yards || yards != round.players[playerSlots[0]].yards[h]) hasYards = false;
    }
    ++playerCount;
  }
  if (!playerCount) hasYards = false;
}

void GolfCardActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfCardActivity*>(user)->buildScreen(screen);
}

void GolfCardActivity::tabTrampoline(const fui::ActionEvent& event, void* user) {
  if (event.value < 0 || event.value > 1) return;
  auto* self = static_cast<GolfCardActivity*>(user);
  {
    RenderLock lock(*self);
    self->activeTab = static_cast<uint8_t>(event.value);
  }
  self->app.clearTapFlash();
  self->requestUpdate();
}

void GolfCardActivity::changeTab(const int delta) {
  const uint8_t count = round.holeCount == 18 ? 2 : 1;
  if (count == 1) return;
  {
    RenderLock lock(*this);
    activeTab = static_cast<uint8_t>((activeTab + count + delta) % count);
  }
  requestUpdate();
}

void GolfCardActivity::loop() {
  const bool hasTabs = round.holeCount == 18;
  golfui::FooterInput input(
      mappedInput, {tr(STR_BACK), "", hasTabs ? tr(STR_GOLF_PREVIOUS_TAB) : "", hasTabs ? tr(STR_GOLF_NEXT_TAB) : ""});
  if (input.wasReleased(golfui::FooterAction::Back)) {
    finish();
    return;
  }
  const int swipeDelta = golfui::pagingSwipeDelta(mappedInput);
  if (swipeDelta != 0) {
    routeTouch(mappedInput);
    changeTab(swipeDelta);
    return;
  }
  const int frontDelta = input.releasedFrontNavigationDelta();
  if (frontDelta != 0) {
    changeTab(frontDelta);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    changeTab(-1);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down) || input.wasReleased(golfui::FooterAction::Confirm)) {
    changeTab(1);
    return;
  }
  const auto route = routeTouch(mappedInput);
  if (route.routed && app.invalidated()) requestUpdate();
}

void GolfCardActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);
  const bool portrait = screen.body().width < screen.body().height;
#if FREEINK_DEVICE_X4PRO
  if (archived) {
    const auto gap = screen.theme().spaceMd;
    const int line = screen.target().lineHeight(screen.theme().smallText.font);
    const int rows =
        portrait ? golfui::portraitCardRowCount(round.holeCount) : 1 + hasYards + golfHasPar(round) + playerCount;
    const int tabs = round.holeCount == 18 ? (portrait ? 44 + gap : metrics.tabBarHeight + metrics.verticalSpacing) : 0;
    golfart::drawImprint(screen, imprint, rows * line + tabs + 2 * gap);
  }
#endif
  const auto body = screen.body();
  if (portrait) {
    const auto gap = screen.theme().spaceMd;
    screen.spacer(gap);
    if (round.holeCount == 18) {
      const auto seg = golfui::inset(screen.takeTop(44, gap), {0, gap, 0, gap});
      for (uint8_t i = 0; i < 2; ++i) {
        pillProps = {};
        pillProps.label = i == 0 ? tr(STR_GOLF_FRONT_NINE) : tr(STR_GOLF_BACK_NINE);
        pillProps.action = ACTION_TAB;
        pillProps.value = i;
        pillProps.inputMask = fui::InputTouch;
        pillProps.text = screen.theme().bodyText;
        pillProps.text.bold = true;
        pillProps.state = activeTab == i ? fui::StateSelected : fui::StateNormal;
        screen.button(pillProps, golfui::sortSegmentCell(seg, i));
      }
    }
    buildCard(screen, golfui::inset(screen.body(), {0, gap, gap, gap}), true);
    return;
  }

  const int16_t fontMinimum = screen.target().lineHeight(screen.theme().smallText.font);
  const auto layout = golfui::makeCardLayout(body, round.holeCount == 18, metrics.tabBarHeight, metrics.verticalSpacing,
                                             playerCount, golfHasPar(round), fontMinimum, hasYards);
  if (round.holeCount == 18) {
    segmentTabs[0] = {tr(STR_GOLF_FRONT_NINE), {}, {}, 0, activeTab == 0, true};
    segmentTabs[1] = {tr(STR_GOLF_BACK_NINE), {}, {}, 1, activeTab == 1, true};
    tabProps = {};
    tabProps.tabs = segmentTabs;
    tabProps.count = 2;
    tabProps.action = ACTION_TAB;
    tabProps.inputMask = fui::InputTouch;
    tabProps.text = screen.theme().smallText;
    tabProps.divider = true;
    fui::tabBar(screen.frame(), layout.tabs, tabProps);
  }
  buildCard(screen, layout.table, false);
}

void GolfCardActivity::drawScoreCell(fui::Rect cell, const uint8_t slot, const uint8_t hole) const {
  const auto& score = round.players[slot].score;
  const bool current = !archived && slot == round.currentPlayer && hole == round.currentHole;
  if (current) renderer.fillRect(cell.x, cell.y, cell.width, cell.height, true);
  if (score.penaltyCount[hole]) {
    const char* tag = golfObsForHole(score, hole) ? tr(STR_GOLF_OUT_OF_BOUNDS_SHORT_TAG) : tr(STR_GOLF_HAZARD_TAG);
    const int tagWidth = renderer.getTextWidth(SMALL_FONT_ID, tag, EpdFontFamily::BOLD);
    cell = golfui::cardScoreArea(cell, golfScoreVsPar(round, score, hole), tagWidth);
    renderer.drawText(SMALL_FONT_ID, cell.right() + 1, cell.y + 1, tag, !current, EpdFontFamily::BOLD);
  }
  golfui::drawHoleScore(renderer, cell, round, score, hole, !current, golfui::ScoreView::Compact);
}

void GolfCardActivity::buildCard(UiScreen& screen, const fui::Rect table, const bool portrait) {
  const bool hasPar = golfHasPar(round);
  const uint8_t firstPlayer = 1 + hasYards + hasPar;
  const uint8_t fields = firstPlayer + playerCount;
  const uint8_t entries = golfui::portraitCardRowCount(round.holeCount);
  const uint8_t first = activeTab * 9;
  const auto black = fui::Paint::solid(fui::Color::Black);
  const auto white = fui::Paint::solid(fui::Color::White);
  const auto cellAt = [&](const uint8_t field, const uint8_t entry) {
    if (portrait) {
      return golfui::portraitCardColumn(golfui::evenRow(table, entries, entry), field, hasPar, playerCount, hasYards);
    }
    // The landscape label takes two units; each hole and total takes one.
    auto row = golfui::evenRow(table, fields, field);
    const int16_t labelWidth = row.width * 2 / (entries + 1);
    if (!entry) return fui::Rect{row.x, row.y, labelWidth, row.height};
    return golfui::tileCell(golfui::inset(row, {0, 0, 0, labelWidth}), entries - 1, entry - 1);
  };

  for (uint8_t field = 0; field < fields; ++field) {
    const bool isPlayer = field >= firstPlayer;
    const bool isYards = hasYards && field == 1;
    const uint8_t slot = isPlayer ? playerSlots[field - firstPlayer] : playerSlots[0];
    const auto& player = round.players[slot];
    const char* label = field == 0 ? tr(STR_GOLF_HOLE) : isYards ? tr(STR_GOLF_YARDS_UNIT) : tr(STR_GOLF_PAR);
    if (isPlayer) label = portrait ? player.name : playerLabels[field - firstPlayer];
    unsigned subtotal = 0;
    unsigned total = 0;
    for (uint8_t h = 0; field && h < round.holeCount; ++h) {
      const unsigned value = isPlayer  ? golfHoleScore(round, player.score, h)
                             : isYards ? player.yards[h]
                                       : round.par[h];
      total += value;
      if (h >= first && h < first + 9) subtotal += value;
    }
    for (uint8_t entry = 0; entry < entries; ++entry) {
      const bool sum = entry > 9;
      const bool last = entry == entries - 1;
      const bool inverted = last || (!portrait && !field);
      const auto cell = cellAt(field, entry);
      if (inverted) screen.target().fill(cell, black);
      screen.target().stroke(cell, inverted ? white : black, 1);
      const auto inner = golfui::inset(cell, {1, 1, 1, 1});
      const uint8_t hole = entry ? first + entry - 1 : first;
      if (entry && !sum && isPlayer) {
        drawScoreCell(inner, slot, hole);
        continue;
      }
      char buf[24];
      const char* text = label;
      if (sum && !field) {
        text = last ? tr(STR_GOLF_TOTAL_SHORT) : first ? tr(STR_GOLF_IN) : tr(STR_GOLF_OUT);
      } else if (entry) {
        unsigned value = last ? total : subtotal;
        if (!sum) value = field == 0 ? hole + 1 : isYards ? player.yards[hole] : round.par[hole];
        if (isPlayer && !value) {
          text = "·";
        } else {
          snprintf(buf, sizeof(buf), "%u", value);
          if (isPlayer && last && portrait && playerCount <= 2 && hasPar) {
            golfFormatRoundStatus(round, player.score, tr(STR_GOLF_EVEN), tr(STR_GOLF_TO_PAR_POSITIVE_FORMAT),
                                  tr(STR_GOLF_TO_PAR_NEGATIVE_FORMAT), tr(STR_GOLF_ROUND_STATUS_FORMAT), buf,
                                  sizeof(buf));
          }
          text = buf;
        }
      }
      auto style = screen.theme().smallText;
      style.align = fui::TextAlign::Center;
      style.bold = !field || !entry || sum;
      style.maxLines = 1;
      if (inverted) style.color = fui::Color::White;
      // Keep the slot visible when truncation would hide the end of a player's name.
      if (portrait && isPlayer && !entry && screen.target().measureText(style.font, text, style).width > inner.width) {
        text = playerLabels[field - firstPlayer];
      }
      screen.target().text(inner, text, style);
    }
  }
}

void GolfCardActivity::drawFooter() const {
  const bool hasTabs = round.holeCount == 18;
  golfui::drawFooter(
      renderer, mappedInput,
      {tr(STR_BACK), "", hasTabs ? tr(STR_GOLF_PREVIOUS_TAB) : "", hasTabs ? tr(STR_GOLF_NEXT_TAB) : ""});
}

void GolfCardActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, tr(STR_GOLF_APP_TITLE), round.courseName);
  renderUi();
  drawFooter();
  renderer.displayBuffer(firstPaint ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);
  firstPaint = false;
}

#endif
