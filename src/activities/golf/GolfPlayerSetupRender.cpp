#include "GolfPlayerSetupActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FreeInkUIIcon.h>
#include <I18n.h>

#include <cstdio>
#include <cstring>

#include "GolfReviewFormat.h"
#include "GolfRoundSetupLayout.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"
#include "golf/GolfNinePicker.h"

namespace fui = freeink::ui;
using UiScreen = UiAppHost::UiScreen;

namespace {
constexpr auto BLACK = fui::Paint::solid(fui::Color::Black);
constexpr auto WHITE = fui::Paint::solid(fui::Color::White);

// Bound the text before handing it to the target so its truncation path does
// not need to allocate. A single UTF-8 ellipsis replaces the omitted suffix.
void setupText(UiScreen& screen, const fui::Rect rect, const char* label, const fui::TextStyle style) {
  if (!label || rect.width <= 0 || rect.height < screen.target().lineHeight(style.font)) return;
  const auto width = [&](const char* value) { return screen.target().measureText(style.font, value, style).width; };
  if (width(label) <= rect.width) {
    screen.target().text(rect, label, style);
    return;
  }
  const char* ellipsis = tr(STR_GOLF_ELLIPSIS);
  const size_t suffixSize = strlen(ellipsis) + 1;
  char visible[96];
  if (suffixSize > sizeof(visible)) return;
  const std::string_view text(label);
  size_t length = golfUtf8PrefixLength(text, sizeof(visible) - suffixSize);
  memcpy(visible, text.data(), length);
  while (true) {
    memcpy(visible + length, ellipsis, suffixSize);
    if (width(visible) <= rect.width) {
      screen.target().text(rect, visible, style);
      return;
    }
    if (length == 0) return;
    length = golfUtf8PrefixLength(text, length - 1);
  }
}

fui::Rect setupInset(const fui::Rect rect, const int16_t gap) { return golfui::inset(rect, {0, gap, 0, gap}); }

void setupChevron(UiScreen& screen, fui::Rect& rect, const bool white = false) {
  constexpr int16_t size = 24;
  if (rect.width < 2 * size || rect.height < size) return;
  screen.target().bitmap(
      {static_cast<int16_t>(rect.right() - size), static_cast<int16_t>(rect.y + (rect.height - size) / 2), size, size},
      fui::bitmapFromIcon(icon_chevron_right_24), fui::BitmapMode::Center, white ? WHITE : BLACK);
  rect.width -= size;
}

void setupBorder(UiScreen& screen, const fui::Rect rect, const bool focused, const bool selected = false) {
  if (rect.empty()) return;
  if (selected) screen.target().fill(rect, BLACK);
  if (focused && selected) {
    screen.target().stroke(golfui::inset(rect, {3, 3, 3, 3}), WHITE, 2);
  } else {
    screen.target().stroke(rect, BLACK, focused ? 3 : 1);
  }
}

void setupDistance(const GolfCourseTee* tee, const GolfNineSelection selection, char* output, const size_t capacity) {
  output[0] = '\0';
  const uint32_t yards = tee ? golfSetupTeeYards(*tee, selection) : 0;
  if (yards == 0) return;
  if (yards >= 1000) {
    snprintf(output, capacity, tr(STR_GOLF_SETUP_YARDS_FORMAT), static_cast<unsigned long>(yards / 1000),
             static_cast<unsigned long>(yards % 1000), tr(STR_GOLF_YARDS_UNIT));
  } else {
    snprintf(output, capacity, tr(STR_GOLF_DISTANCE_FORMAT), static_cast<unsigned>(yards), tr(STR_GOLF_YARDS_UNIT));
  }
}

void setupTeeText(UiScreen& screen, fui::Rect area, const GolfCourseTee* tee, const GolfNineSelection selection,
                  const bool editable, const bool selected = false) {
  auto labelStyle = screen.theme().bodyText;
  auto distanceStyle = screen.theme().smallText;
  distanceStyle.align = fui::TextAlign::Left;
  labelStyle.align = fui::TextAlign::Right;
  if (selected) {
    labelStyle.color = fui::Color::White;
    distanceStyle.color = fui::Color::White;
  }
  if (editable) setupChevron(screen, area, selected);
  const char* label = golfTeeDisplayLabel(tee ? tee->name : nullptr);
  char distance[32];
  setupDistance(tee, selection, distance, sizeof(distance));
  if (distance[0] != '\0') {
    const int labelWidth = screen.target().measureText(labelStyle.font, label, labelStyle).width;
    const int distanceWidth = screen.target().measureText(distanceStyle.font, distance, distanceStyle).width;
    const int gap = screen.theme().spaceSm;
    if (labelWidth + gap + distanceWidth <= area.width) {
      const fui::Rect distanceRect{area.x, area.y, static_cast<int16_t>(distanceWidth), area.height};
      setupText(screen, distanceRect, distance, distanceStyle);
      area.x += distanceWidth + gap;
      area.width -= distanceWidth + gap;
    }
  }
  setupText(screen, area, label, labelStyle);
}

void setupPar(char* output, size_t size, unsigned par, bool swap = false) {
  char value[12];
  if (par) snprintf(value, sizeof(value), "%u", par);
  snprintf(output, size, tr(STR_GOLF_PAR_VALUE_FORMAT), par ? value : tr(STR_GOLF_EM_DASH));
  if (swap) {
    const size_t used = strlen(output);
    snprintf(output + used, size - used, "%s%s", tr(STR_GOLF_TEE_JOIN), tr(STR_GOLF_SWAP_SHORT));
  }
}

void setupSummary(UiScreen& screen, const golfui::RoundSetupLayout& layout, unsigned holes, unsigned totalPar) {
  auto titleStyle = screen.theme().bodyText;
  titleStyle.bold = true;
  auto titleRect = layout.summary;
  titleRect.width = layout.summary.width * 2 / 5;
  setupText(screen, titleRect, tr(STR_GOLF_NEW_ROUND), titleStyle);

  char parValue[12];
  if (totalPar) snprintf(parValue, sizeof(parValue), "%u", totalPar);
  char summary[80];
  snprintf(summary, sizeof(summary), tr(STR_GOLF_SETUP_SUMMARY_FORMAT), holes,
           totalPar ? parValue : tr(STR_GOLF_EM_DASH));
  auto summaryStyle = screen.theme().smallText;
  summaryStyle.align = fui::TextAlign::Right;
  auto summaryRect = layout.summary;
  summaryRect.x += titleRect.width + layout.gap;
  summaryRect.width = golfui::maxValue(layout.summary.right() - summaryRect.x, 0);
  setupText(screen, summaryRect, summary, summaryStyle);
}

}  // namespace

void GolfPlayerSetupActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding, {}, keepTouchFooter());
  golfui::drawHeader(renderer, layout.header, headerTitle());
}

void GolfPlayerSetupActivity::buildScreen(UiScreen& screen) {
  if (loadFailed) return;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome =
      golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding, {}, keepTouchFooter());
  screen.setContentMargin(chrome.contentMargins);
  const auto bodyStyle = screen.theme().bodyText;
  const auto smallStyle = screen.theme().smallText;
  const int bodyLine = screen.target().lineHeight(bodyStyle.font);
  const int smallLine = screen.target().lineHeight(smallStyle.font);
  const bool choice = phase == Phase::Front || phase == Phase::Back || phase == Phase::Tee;
  const bool countMode = phase == Phase::Count;
  const bool setupMode = phase == Phase::Setup;
  const int focused = focusIndex.load();
  const char* error =
      saveFailed ? tr(STR_GOLF_SAVE_ERROR) : (teeResolutionFailed ? tr(STR_GOLF_TEE_UNAVAILABLE_ERROR) : nullptr);
  const auto layout =
      golfui::makeRoundSetupLayout(screen.body(), bodyLine, smallLine, screen.theme().spaceMd, error != nullptr);
  const auto registerSetup = [&](const fui::Rect rect, int index) {
    if (setupMode && rowIsEnabled(index) && !rect.empty()) screen.frame().hit(rect, ACTION_ROW, index, fui::InputTouch);
  };

  const bool twoNines = selection.back != GOLF_NO_NINE;
  setupSummary(screen, layout, twoNines ? GOLF_MAX_HOLES : GOLF_HOLES_PER_NINE,
               golfNinePar(course, selection.front) + golfNinePar(course, selection.back));
  auto titleStyle = bodyStyle;
  titleStyle.bold = true;

  for (uint8_t slot = 0; slot < (twoNines ? 2 : 1); ++slot) {
    const uint8_t nine = slot == 0 ? selection.front : selection.back;
    auto cell = golfui::setupNineCell(layout, twoNines ? 2 : 1, slot);
    registerSetup(cell, slot == 0 ? FRONT_INDEX : BACK_INDEX);
    setupBorder(screen, cell,
                setupMode && focused == (slot == 0 ? FRONT_INDEX : BACK_INDEX) &&
                    rowIsEnabled(slot == 0 ? FRONT_INDEX : BACK_INDEX));
    auto content = golfui::inset(cell, {layout.gap, layout.gap, layout.gap, layout.gap});
    if (twoNines) setupChevron(screen, content);
    setupText(screen, golfui::setupTakeTop(content, smallLine),
              (slot == 0 ? tr(STR_GOLF_FRONT_NINE) : tr(STR_GOLF_BACK_NINE)), smallStyle);
    setupText(screen, golfui::setupTakeTop(content, bodyLine), course.nines[nine].name, titleStyle);
    char par[48];
    setupPar(par, sizeof(par), golfNinePar(course, nine));
    setupText(screen, content, par, smallStyle);
  }

  setupText(screen, layout.countLabel, tr(STR_GOLF_PLAYERS), titleStyle);
  for (uint8_t index = 0; index < GOLF_MAX_PLAYERS; ++index) {
    const auto cell = golfui::setupCountCell(layout, index);
    if (countMode && !cell.empty()) screen.frame().hit(cell, ACTION_ROW, index, fui::InputTouch);
    registerSetup(cell, FIRST_COUNT_TOUCH_INDEX + index);
    const bool selected = index + 1 == playerCount;
    const bool countFocused = countMode && focused == index;
    setupBorder(screen, cell, countFocused, selected);
    const char number[] = {static_cast<char>('1' + index), '\0'};
    auto countStyle = titleStyle;
    countStyle.align = fui::TextAlign::Center;
    if (selected) countStyle.color = fui::Color::White;
    setupText(screen, cell, number, countStyle);
  }
  if (setupMode && focused == COUNT_INDEX) screen.target().stroke(layout.counts, BLACK, 3);

  setupText(screen, golfui::setupRosterCell(layout.rosterLabel, false, layout.gap), tr(STR_GOLF_PLAYER_NAME),
            smallStyle);
  setupText(screen, golfui::setupRosterCell(layout.rosterLabel, true, layout.gap), tr(STR_GOLF_TEE_BOX), smallStyle);
  for (uint8_t player = 0; player < playerCount; ++player) {
    const int nameIndex = FIRST_PLAYER_INDEX + 2 * player;
    const int teeIndex = nameIndex + 1;
    const auto nameCell = golfui::setupPlayerCell(layout, player, false);
    const auto teeCell = golfui::setupPlayerCell(layout, player, true);
    registerSetup(nameCell, nameIndex);
    registerSetup(teeCell, teeIndex);
    if (setupMode && focused == nameIndex) screen.target().stroke(nameCell, BLACK, 3);
    if (setupMode && focused == teeIndex && rowIsEnabled(teeIndex)) screen.target().stroke(teeCell, BLACK, 3);
    screen.target().line({nameCell.x, static_cast<int16_t>(nameCell.bottom() - 1)},
                         {static_cast<int16_t>(teeCell.right() - 1), static_cast<int16_t>(teeCell.bottom() - 1)}, 1,
                         BLACK);
    setupText(screen, setupInset(nameCell, layout.gap), draft.players[player].name, bodyStyle);
    const auto tee = teeCache[player];
    setupTeeText(screen, setupInset(teeCell, layout.gap), tee < course.teeCount ? &course.tees[tee] : nullptr,
                 selection, course.teeCount > 1);
  }

  if (error) setupText(screen, layout.error, error, smallStyle);
  registerSetup(layout.start, START_INDEX);
  setupBorder(screen, layout.start, setupMode && focused == START_INDEX, true);
  auto startStyle = titleStyle;
  startStyle.color = fui::Color::White;
  startStyle.align = fui::TextAlign::Center;
  auto startRect = setupInset(layout.start, layout.gap);
  setupChevron(screen, startRect, true);
  setupText(screen, startRect, tr(STR_GOLF_START_ROUND), startStyle);

  if (choice) drawChoicePanel(screen, bodyLine, layout.gap, focused);
}

void GolfPlayerSetupActivity::drawChoicePanel(UiScreen& screen, int bodyLine, int gap, int focused) {
  auto titleStyle = screen.theme().bodyText;
  titleStyle.bold = true;
  const bool teeChoice = phase == Phase::Tee;
  const bool backChoice = phase == Phase::Back;
  const uint8_t count = teeChoice ? course.teeCount : course.nineCount;
  const auto modal = golfui::makeRoundSetupChoiceLayout(screen.body(), count, bodyLine, screen.theme().spaceMd);
  screen.target().fill(modal.panel, WHITE);
  screen.target().stroke(modal.panel, BLACK, 2);
  setupText(screen, modal.title,
            teeChoice ? tr(STR_GOLF_CHOOSE_TEE) : (backChoice ? tr(STR_GOLF_BACK_NINE) : tr(STR_GOLF_FRONT_NINE)),
            titleStyle);
  for (uint8_t index = 0; index < count; ++index) {
    const auto row = golfui::evenRow(modal.choices, count, index);
    const bool selected =
        teeChoice ? index == teeCache[editingPlayer] : index == (backChoice ? selection.back : selection.front);
    setupBorder(screen, row, focused == index, selected);
    if (!row.empty()) screen.frame().hit(row, ACTION_ROW, index, fui::InputTouch);
    auto content = setupInset(row, gap);
    if (teeChoice) {
      setupTeeText(screen, content, &course.tees[index], selection, false, selected);
    } else {
      auto choiceText = screen.theme().bodyText;
      auto detailText = screen.theme().smallText;
      detailText.align = fui::TextAlign::Right;
      if (selected) {
        choiceText.color = fui::Color::White;
        detailText.color = fui::Color::White;
      }
      char par[64];
      const bool swap = index == (backChoice ? selection.front : selection.back);
      setupPar(par, sizeof(par), golfNinePar(course, index), swap);
      const int detailWidth = screen.target().measureText(detailText.font, par, detailText).width;
      const int reserved = golfui::minValue(detailWidth, content.width / 2);
      auto detail = content;
      detail.x = content.right() - reserved;
      detail.width = reserved;
      content.width -= reserved + golfui::minValue(gap, content.width - reserved);
      setupText(screen, content, course.nines[index].name, choiceText);
      setupText(screen, detail, par, detailText);
    }
  }
}

#endif
