#include "GolfGamesActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <HalDisplay.h>
#include <I18n.h>

#include <cstdio>
#include <cstdlib>

#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "golf/GolfGames.h"
#include "golf/GolfRoundStore.h"
#include "golf/GolfStats.h"

namespace fui = freeink::ui;

namespace {

void formatMatch(const GolfMatch& match, char* output, const size_t size) {
  if (match.played == 0) {
    snprintf(output, size, "·");
    return;
  }
  const unsigned lead = static_cast<unsigned>(abs(match.lead));
  if (lead == 0) {
    snprintf(output, size, "%s", tr(STR_GOLF_MATCH_ALL_SQUARE));
    return;
  }
  if (golfMatchClosed(match) && match.remaining > 0) {
    snprintf(output, size, match.lead > 0 ? tr(STR_GOLF_MATCH_WON_FORMAT) : tr(STR_GOLF_MATCH_LOST_FORMAT), lead,
             static_cast<unsigned>(match.remaining));
    return;
  }
  snprintf(output, size, match.lead > 0 ? tr(STR_GOLF_MATCH_UP_FORMAT) : tr(STR_GOLF_MATCH_DOWN_FORMAT), lead);
}

}  // namespace

void GolfGamesActivity::onEnter() {
  Activity::onEnter();
  if (!archived) round = GOLF_ROUND_STORE.getRound();
  fillCells();
  resetUi();
  app.setScreen(&GolfGamesActivity::screenTrampoline, this);
  requestUpdate();
}

void GolfGamesActivity::fillCells() {
  snprintf(cells[0][0], sizeof(cells[0][0]), "%s", tr(STR_GOLF_GAMES_SKINS));
  snprintf(cells[0][1], sizeof(cells[0][1]), "%s", tr(STR_GOLF_GAMES_POINTS));
  snprintf(cells[0][2], sizeof(cells[0][2]), "%s", tr(STR_GOLF_GAMES_MATCH));

  const bool group = golfEnabledPlayerCount(round) >= 2;
  const bool hasPar = golfHasPar(round);
  const GolfSkins skins = golfSkins(round, archived);
  uint8_t reference = GolfRound::NO_PLAYER;
  rowCount = 1;
  for (uint8_t slot = 0; slot < GolfRound::MAX_PLAYERS; ++slot) {
    if (!golfPlayerIsEnabled(round.players[slot])) continue;
    if (reference == GolfRound::NO_PLAYER) reference = slot;
    golfFormatPlayerLabel(slot, round.players[slot].name, tr(STR_GOLF_PLAYER_LABEL_FORMAT), playerLabels[rowCount - 1],
                          sizeof(playerLabels[0]));
    auto& row = cells[rowCount];
    const char* dash = tr(STR_GOLF_EM_DASH);
    if (group) {
      snprintf(row[0], sizeof(row[0]), "%u", static_cast<unsigned>(skins.won[slot]));
    } else {
      snprintf(row[0], sizeof(row[0]), "%s", dash);
    }
    if (hasPar) {
      snprintf(row[1], sizeof(row[1]), "%u", static_cast<unsigned>(golfStablefordPoints(round, slot)));
    } else {
      snprintf(row[1], sizeof(row[1]), "%s", dash);
    }
    if (group && slot != reference) {
      formatMatch(golfMatchPlay(round, slot, reference), row[2], sizeof(row[2]));
    } else {
      snprintf(row[2], sizeof(row[2]), "%s", dash);
    }
    ++rowCount;
  }

  skinsNote[0] = '\0';
  matchNote[0] = '\0';
  if (!group) {
    snprintf(skinsNote, sizeof(skinsNote), "%s", tr(STR_GOLF_GAMES_NEEDS_PLAYERS));
    return;
  }
  snprintf(skinsNote, sizeof(skinsNote), tr(STR_GOLF_GAMES_HOLES_FORMAT), static_cast<unsigned>(skins.holes),
           static_cast<unsigned>(skins.carried));
  snprintf(matchNote, sizeof(matchNote), tr(STR_GOLF_GAMES_MATCH_VS_FORMAT), playerLabels[0]);
}

void GolfGamesActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfGamesActivity*>(user)->buildScreen(screen);
}

void GolfGamesActivity::loop() {
  golfui::FooterInput input(mappedInput, {tr(STR_BACK), "", "", ""});
  if (input.wasReleased(golfui::FooterAction::Back)) {
    finish();
    return;
  }
}

void GolfGamesActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);

  const int16_t rowHeight = golfui::minValue(static_cast<int16_t>(screen.body().height / 8), static_cast<int16_t>(56));
  const int16_t gap = screen.theme().spaceMd;
  screen.spacer(gap);
  const fui::Rect table =
      golfui::inset(screen.takeTop(static_cast<int16_t>(rowHeight * rowCount), gap), {0, gap, 0, gap});
  // Match results such as "Won 10&8" need more room than either numeric column.
  const int16_t labelWidth = table.width / 3;
  const int16_t valueWidth = table.width * 18 / 100;
  const auto black = fui::Paint::solid(fui::Color::Black);
  auto drawCell = [&](const fui::Rect cell, const char* text, fui::TextStyle style, const fui::TextAlign align) {
    style.align = align;
    style.maxLines = 1;
    screen.target().text(golfui::inset(cell, {0, CELL_PADDING, 0, CELL_PADDING}), text, style);
  };

  for (uint8_t row = 0; row < rowCount; ++row) {
    const fui::Rect rect = golfui::evenRow(table, rowCount, row);
    const bool header = row == 0;
    auto style = header ? screen.theme().smallText : screen.theme().bodyText;
    style.bold = header;
    if (header) {
      drawCell({rect.x, rect.y, labelWidth, rect.height}, tr(STR_GOLF_EXPORT_PLAYER), style, fui::TextAlign::Left);
    } else {
      drawCell({rect.x, rect.y, labelWidth, rect.height}, playerLabels[row - 1], style, fui::TextAlign::Left);
      style.bold = true;
    }
    for (uint8_t column = 0; column < DATA_COLS; ++column) {
      const int16_t x = rect.x + labelWidth + column * valueWidth;
      const int16_t width = column == DATA_COLS - 1 ? rect.right() - x : valueWidth;
      auto valueStyle = style;
      if (screen.target().measureText(style.font, cells[row][column], style).width > width - 2 * CELL_PADDING) {
        valueStyle.font = screen.theme().smallText.font;
      }
      drawCell({x, rect.y, width, rect.height}, cells[row][column], valueStyle, fui::TextAlign::Right);
    }
    const int16_t rule = header ? 2 : 1;
    screen.target().line({rect.x, static_cast<int16_t>(rect.bottom() - rule)},
                         {static_cast<int16_t>(rect.right() - 1), static_cast<int16_t>(rect.bottom() - rule)}, rule,
                         black);
  }

  auto style = screen.theme().smallText;
  style.align = fui::TextAlign::Left;
  style.maxLines = 2;
  const int16_t noteHeight = static_cast<int16_t>(screen.target().lineHeight(style.font) * 2);
  const int16_t noteInset = static_cast<int16_t>(gap + CELL_PADDING);
  const char* notes[] = {skinsNote, matchNote,
                         golfHasPar(round) ? tr(STR_GOLF_GAMES_STABLEFORD_NOTE) : tr(STR_GOLF_GAMES_NEEDS_PAR)};
  for (const char* note : notes) {
    if (note[0] != '\0') {
      screen.target().text(golfui::inset(screen.takeTop(noteHeight, 0), {0, noteInset, 0, noteInset}), note, style);
    }
  }
}

void GolfGamesActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, tr(STR_GOLF_GAMES), round.courseName);
  renderUi();
  golfui::drawFooter(renderer, mappedInput, {tr(STR_BACK), "", "", ""});
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

#endif
