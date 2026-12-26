#include "GolfTrendsActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "golf/GolfTrendsScan.h"
#include "golf/RoundArchive.h"

namespace fui = freeink::ui;

namespace {

constexpr char INDEX_PATH[] = "/golf/rounds/index.csv";

void formatTenths(const uint32_t value, char* output, const size_t size) {
  snprintf(output, size, tr(STR_GOLF_DECIMAL_FORMAT), static_cast<unsigned long>(value / 10),
           static_cast<unsigned long>(value % 10));
}

void formatSignedTenths(const int32_t value, char* output, const size_t size) {
  const uint32_t magnitude = static_cast<uint32_t>(value < 0 ? -value : value);
  const char* format = value > 0   ? tr(STR_GOLF_POSITIVE_DECIMAL_FORMAT)
                       : value < 0 ? tr(STR_GOLF_NEGATIVE_DECIMAL_FORMAT)
                                   : tr(STR_GOLF_DECIMAL_FORMAT);
  snprintf(output, size, format, static_cast<unsigned long>(magnitude / 10),
           static_cast<unsigned long>(magnitude % 10));
}

void formatPercent(const uint32_t value, char* output, const size_t size) {
  snprintf(output, size, tr(STR_GOLF_PERCENT_FORMAT), static_cast<unsigned long>(value / 10),
           static_cast<unsigned long>(value % 10));
}

}  // namespace

GolfTrendsActivity::GolfTrendsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                       const uint8_t selectedPlayerSlot, const char* selectedFallbackName)
    : Activity("GolfTrends", renderer, mappedInput), UiAppHost(renderer), playerSlot(selectedPlayerSlot) {
  const char* source = selectedFallbackName;
  if (source == nullptr && playerSlot < GolfRound::MAX_PLAYERS) source = GOLF_DEFAULT_PLAYER_NAMES[playerSlot];
  if (source != nullptr) snprintf(fallbackName, sizeof(fallbackName), "%s", source);
}

void GolfTrendsActivity::onEnter() {
  Activity::onEnter();
  golfFormatPlayerLabel(playerSlot, fallbackName, tr(STR_GOLF_PLAYER_LABEL_FORMAT), playerLabel, sizeof(playerLabel));
  activeState = &residentState;
  stagingOwner = makeUniqueNoThrow<TrendsStagingScratch>();
  stagingState = stagingOwner ? &stagingOwner->staging : nullptr;
  if (!stagingState) {
    LOG_ERR("GOLF", "OOM: trends staging scratch (%u bytes)", static_cast<unsigned>(sizeof(TrendsStagingScratch)));
    showStagingError();
  } else {
    loadHistory();
  }
  resetUi();
  app.setScreen(&GolfTrendsActivity::screenTrampoline, this);
  requestUpdate();
}

void GolfTrendsActivity::logMalformed(const uint32_t lineNumber, void*) {
  LOG_ERR("GOLF", "Malformed index row at line %lu", static_cast<unsigned long>(lineNumber));
}

bool GolfTrendsActivity::streamIndex(TrendsState& state) {
  if (!Storage.exists(INDEX_PATH)) return true;
  if (!stagingOwner) return false;

  HalFile file;
  if (!Storage.openFileForRead("GOLF", INDEX_PATH, file)) return false;
  bool success = true;
  while (file.available() > 0) {
    const int bytesRead = file.read(stagingOwner->chunk, sizeof(stagingOwner->chunk));
    if (bytesRead <= 0) {
      success = false;
      break;
    }
    state.history.feed(stagingOwner->chunk, static_cast<size_t>(bytesRead), &GolfTrendsActivity::logMalformed, this);
  }
  state.history.finish(&GolfTrendsActivity::logMalformed, this);
  return success;
}

void GolfTrendsActivity::refreshTrends(TrendsState& state) {
  state.trends = {};
  if (!state.loadError && state.history.count() > 0) {
    auto scratch = makeUniqueNoThrow<GolfTrendsScanScratch>();
    if (!scratch) {
      LOG_ERR("GOLF", "OOM: trends scan scratch (%u bytes)", static_cast<unsigned>(sizeof(GolfTrendsScanScratch)));
      state.loadError = true;
    } else {
      state.loadError = !golfScanTrends(state.history, *scratch, state.trends);
    }
  }
  state.subtitle[0] = '\0';
  state.message[0] = '\0';
  if (state.history.count() == 0) {
    snprintf(state.message, sizeof(state.message), "%s", tr(STR_GOLF_NO_ROUNDS));
  } else if (state.trends.enoughRounds()) {
    snprintf(state.subtitle, sizeof(state.subtitle), tr(STR_GOLF_AVERAGE_OVER_ROUNDS_FORMAT),
             static_cast<unsigned>(state.trends.rounds));
    if (state.trends.showsPenalties) {
      snprintf(state.message, sizeof(state.message), tr(STR_GOLF_SHOT_MIX_OVER_ROUNDS_FORMAT),
               static_cast<unsigned>(state.trends.penaltyRounds));
    } else {
      snprintf(state.message, sizeof(state.message), tr(STR_GOLF_SHOT_MIX_NEED_ROUNDS_FORMAT),
               static_cast<unsigned>(state.trends.penaltyRounds));
    }
  } else {
    snprintf(state.message, sizeof(state.message), tr(STR_GOLF_TRENDS_NEED_ROUNDS_FORMAT),
             static_cast<unsigned>(state.trends.rounds));
  }
}

void GolfTrendsActivity::publishState() {
  RenderLock lock(*this);
  TrendsState* previous = activeState;
  activeState = stagingState;
  stagingState = previous;
  closeRouting();
}

void GolfTrendsActivity::showStagingError() {
  RenderLock lock(*this);
  activeState->history.reset(playerSlot);
  activeState->trends = {};
  activeState->subtitle[0] = '\0';
  activeState->message[0] = '\0';
  activeState->loadError = true;
  closeRouting();
}

void GolfTrendsActivity::loadHistory() {
  if (!stagingState) {
    showStagingError();
    return;
  }

  TrendsState& candidate = *stagingState;
  candidate.loadError = !candidate.history.reset(playerSlot);
  if (candidate.loadError) LOG_ERR("GOLF", "Trends received invalid player slot %u", playerSlot);
  if (!candidate.loadError && !RoundArchive::recoverIndex(stagingOwner->recovery)) {
    LOG_ERR("GOLF", "Trends refused unrecovered index.csv");
    candidate.loadError = true;
  }
  if (!candidate.loadError && !streamIndex(candidate)) candidate.loadError = true;
  refreshTrends(candidate);
  publishState();
}

void GolfTrendsActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfTrendsActivity*>(user)->buildScreen(screen);
}

void GolfTrendsActivity::loop() {
  golfui::FooterInput input(mappedInput, {tr(STR_BACK), "", "", ""});
  if (input.wasReleased(golfui::FooterAction::Back) || input.wasReleased(golfui::FooterAction::Confirm)) {
    finish();
    return;
  }
  const auto route = routeTouch(mappedInput);
  if (route.routed && app.invalidated()) requestUpdate();
}

void GolfTrendsActivity::buildScreen(UiScreen& screen) {
  const TrendsState& state = *activeState;
  const GolfTrendStats& trends = state.trends;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(layout.contentMargins);
  if (state.loadError || !trends.enoughRounds()) {
    screen.centeredText(state.loadError ? tr(STR_GOLF_TRENDS_ERROR) : state.message, screen.theme().bodyText);
    return;
  }

  fui::TextStyle subtitleStyle = screen.theme().smallText;
  subtitleStyle.align = fui::TextAlign::Center;
  const int16_t subtitleHeight = screen.target().lineHeight(subtitleStyle.font);
  const int16_t gap = static_cast<int16_t>(metrics.verticalSpacing);
  screen.target().text(screen.takeTop(subtitleHeight, gap), state.subtitle, subtitleStyle);

  const char* labels[MAX_ROWS] = {
      tr(STR_GOLF_SCORING_AVERAGE), tr(STR_GOLF_AVERAGE_TO_PAR), tr(STR_GOLF_BEST_WORST), tr(STR_GOLF_PUTTS_PER_ROUND),
      tr(STR_GOLF_LONG_GAME),       tr(STR_GOLF_SHORT_GAME),     tr(STR_GOLF_PUTTING),    tr(STR_GOLF_PENALTIES),
      tr(STR_GOLF_FAIRWAYS_IN_REG), tr(STR_GOLF_GREENS_IN_REG)};
  const uint32_t averages[MAX_ROWS] = {trends.scoringAverageTenths,
                                       0,
                                       0,
                                       trends.puttsAverageTenths,
                                       trends.longAverageTenths,
                                       trends.shortAverageTenths,
                                       trends.puttingAverageTenths,
                                       trends.penaltyStrokesAverageTenths,
                                       0,
                                       0};
  // Indexed by dataRow; only rows 4..9 carry a percentage.
  const uint32_t percentages[MAX_ROWS] = {0,
                                          0,
                                          0,
                                          0,
                                          trends.longPercentTenths,
                                          trends.shortPercentTenths,
                                          trends.puttingPercentTenths,
                                          trends.penaltyPercentTenths,
                                          trends.firPercentTenths,
                                          trends.girPercentTenths};

  // The four penalty rows (4..7) are gated as a block; the to-par row (1) and
  // the FIR/GIR rows (8, 9) each gate independently. Build the visible dataRow
  // list explicitly rather than juggling row-count arithmetic.
  uint8_t visibleRows[MAX_ROWS];
  uint8_t rowCount = 0;
  for (uint8_t dataRow = 0; dataRow < MAX_ROWS; ++dataRow) {
    const bool suppressed = (dataRow == 1 && !trends.showsToPar) ||
                            (dataRow >= 4 && dataRow <= 7 && !trends.showsPenalties) ||
                            (dataRow == 8 && !trends.showsFir) || (dataRow == 9 && !trends.showsGir);
    if (!suppressed) visibleRows[rowCount++] = dataRow;
  }

  for (uint8_t row = 0; row < rowCount; ++row) {
    const uint8_t dataRow = visibleRows[row];
    snprintf(cells[row][0], sizeof(cells[row][0]), "%s", labels[dataRow]);
    cells[row][1][0] = '\0';
    cells[row][2][0] = '\0';
    if (dataRow == 1) {
      formatSignedTenths(trends.toParAverageTenths, cells[row][1], sizeof(cells[row][1]));
    } else if (dataRow == 2) {
      snprintf(cells[row][1], sizeof(cells[row][1]), tr(STR_GOLF_BEST_WORST_FORMAT), static_cast<unsigned>(trends.best),
               static_cast<unsigned>(trends.worst));
    } else if (dataRow < 8) {
      formatTenths(averages[dataRow], cells[row][1], sizeof(cells[row][1]));
    }
    if (dataRow >= 4) {
      formatPercent(percentages[dataRow], cells[row][2], sizeof(cells[row][2]));
    }
  }

  fui::TextStyle noteStyle = screen.theme().smallText;
  noteStyle.align = fui::TextAlign::Center;
  const int16_t noteHeight = screen.target().lineHeight(noteStyle.font);
  const int16_t bodyLine = screen.target().lineHeight(screen.theme().bodyText.font);
  const int requiredRows = rowCount * bodyLine;
  const int16_t noteGap =
      screen.body().height > noteHeight + requiredRows
          ? golfui::minValue(gap, static_cast<int16_t>(screen.body().height - noteHeight - requiredRows))
          : 0;
  screen.target().text(screen.takeBottom(noteHeight, noteGap), state.message, noteStyle);
  const fui::Rect body = screen.body();
  const int16_t pad = golfui::minValue(20, static_cast<int16_t>(body.width / 8));
  auto labelStyle = screen.theme().bodyText;
  labelStyle.align = fui::TextAlign::Left;
  auto valueStyle = screen.theme().bodyText;
  valueStyle.align = fui::TextAlign::Right;
  valueStyle.bold = true;
  auto pctStyle = screen.theme().smallText;
  pctStyle.align = fui::TextAlign::Right;
  pctStyle.bold = true;
  for (uint8_t row = 0; row < rowCount; ++row) {
    const fui::Rect rowRect = golfui::evenRow(body, rowCount, row);
    const fui::Rect inner = golfui::inset(rowRect, {0, pad, 0, pad});
    const int16_t pctW = golfui::clampValue(inner.width / 5, 64, 96);
    const int16_t valW = golfui::clampValue(inner.width / 4, 72, 120);
    const int16_t labelW = static_cast<int16_t>(golfui::maxValue(inner.width - pctW - valW, 0));
    labelStyle.bold = row == 0;
    screen.target().text({inner.x, inner.y, labelW, inner.height}, cells[row][0], labelStyle);
    if (cells[row][1][0] != '\0') {
      const int16_t valRight = cells[row][2][0] != '\0' ? static_cast<int16_t>(inner.right() - pctW) : inner.right();
      screen.target().text({static_cast<int16_t>(valRight - valW), inner.y, valW, inner.height}, cells[row][1],
                           valueStyle);
    }
    if (cells[row][2][0] != '\0') {
      screen.target().text({static_cast<int16_t>(inner.right() - pctW), inner.y, pctW, inner.height}, cells[row][2],
                           pctStyle);
    }
    screen.target().line({rowRect.x, static_cast<int16_t>(rowRect.bottom() - 1)},
                         {static_cast<int16_t>(rowRect.right() - 1), static_cast<int16_t>(rowRect.bottom() - 1)}, 1,
                         fui::Paint::solid(fui::Color::Black));
  }
}

void GolfTrendsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, tr(STR_GOLF_TRENDS), playerLabel);
  renderUi();
  golfui::drawFooter(renderer, mappedInput, {tr(STR_BACK), "", "", ""});
  renderer.displayBuffer();
}

#endif
