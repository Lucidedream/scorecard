#include "GolfRoundSummaryActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FreeInkUIIcon.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>

#include "GolfNavigation.h"
#include "GolfRecapActivity.h"
#include "GolfRoundExportActivity.h"
#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "components/icons/listIcons.h"

namespace fui = freeink::ui;

namespace {

void formatToPar(const int16_t value, char* output, const size_t size) {
  golfFormatReviewToPar(value, tr(STR_GOLF_EVEN), tr(STR_GOLF_TO_PAR_POSITIVE_FORMAT),
                        tr(STR_GOLF_TO_PAR_NEGATIVE_FORMAT), output, size);
}

}  // namespace

void GolfRoundSummaryActivity::onEnter() {
  Activity::onEnter();
  golfFormatPlayerLabel(entry.playerSlot, entry.playerName, tr(STR_GOLF_PLAYER_LABEL_FORMAT), playerLabel,
                        sizeof(playerLabel));
  resetUi();
  app.setScreen(&GolfRoundSummaryActivity::screenTrampoline, this);
  app.on(
      1, [](const fui::ActionEvent&, void* user) { static_cast<GolfRoundSummaryActivity*>(user)->sendRound(); }, this);
  app.on(
      2, [](const fui::ActionEvent&, void* user) { static_cast<GolfRoundSummaryActivity*>(user)->openRecap(); }, this);
  requestUpdate();
}

// The recap reads the archived file, so it is offered only when there is one.
void GolfRoundSummaryActivity::openRecap() {
  app.clearTapFlash();
  if (!archiveFilename[0]) return;
  auto recap = makeUniqueNoThrow<GolfRecapActivity>(renderer, mappedInput, archiveFilename, entry.playerSlot);
  if (!recap) {
    LOG_ERR("GOLF", "OOM: recap activity (%u bytes)", static_cast<unsigned>(sizeof(GolfRecapActivity)));
    return;
  }
  startActivityForResult(std::move(recap), nullptr);
}

void GolfRoundSummaryActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfRoundSummaryActivity*>(user)->buildScreen(screen);
}

void GolfRoundSummaryActivity::loop() {
  golfui::FooterInput input(
      mappedInput, {tr(STR_BACK), archiveFilename[0] ? tr(STR_GOLF_EXPORT_SEND) : tr(STR_GOLF_EXPORT_SHARE_SUMMARY), "",
                    archiveFilename[0] ? tr(STR_GOLF_RECAP) : ""});
  if (input.wasReleased(golfui::FooterAction::Confirm)) {
    sendRound();
    return;
  }
  if (archiveFilename[0] && input.releasedFrontNavigationDelta() > 0) {
    openRecap();
    return;
  }
  if (input.wasReleased(golfui::FooterAction::Back)) {
    if (returnToGolfHome) {
      openGolfHome(activityManager, renderer, mappedInput);
    } else {
      finish();
    }
    return;
  }
  const auto route = routeTouch(mappedInput);
  if (route.routed && app.invalidated()) requestUpdate();
}

void GolfRoundSummaryActivity::sendRound() {
  app.clearTapFlash();
  auto transfer = makeUniqueNoThrow<GolfRoundExportActivity>(renderer, mappedInput, entry, archiveFilename);
  if (!transfer) {
    LOG_ERR("GOLF", "OOM: summary export activity");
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

void GolfRoundSummaryActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(layout.contentMargins);
  if (mappedInput.hasTouch()) {
    const auto gap = screen.theme().spaceMd;
    const bool portrait = screen.body().width < screen.body().height;
    const auto bar = screen.takeBottom(60, gap);
    // The recap reads the archived file, so the bar splits only when there is one.
    const bool hasRecap = archiveFilename[0] != '\0';
    sendProps = {};
    sendProps.label = hasRecap ? tr(STR_GOLF_EXPORT_SEND) : tr(STR_GOLF_EXPORT_SHARE_SUMMARY);
    sendProps.icon = fui::bitmapFromIcon(icon_smartphone_24);
    sendProps.text = hasRecap && portrait ? screen.theme().smallText : screen.theme().bodyText;
    sendProps.text.bold = true;
    sendProps.action = 1;
    sendProps.inputMask = fui::InputTouch;
    screen.button(sendProps, golfui::inset(hasRecap ? golfui::tileCell(bar, 2, 0) : bar, {0, gap, 0, gap}));
    if (hasRecap) {
      sendProps.label = tr(STR_GOLF_RECAP);
      sendProps.icon = fui::bitmapFromIcon(icon_book_open_24);
      sendProps.action = 2;
      screen.button(sendProps, golfui::inset(golfui::tileCell(bar, 2, 1), {0, gap, 0, gap}));
    }
  }
  const bool hasPar = golfHistoryShowsToPar(entry);
  const char* labels[] = {tr(STR_GOLF_SCORE),           tr(STR_GOLF_TO_PAR),       tr(STR_GOLF_PUTTS),
                          tr(STR_GOLF_INSIDE_100_CARD), tr(STR_GOLF_LONG_GAME),    tr(STR_GOLF_TOTAL_PENALTIES),
                          tr(STR_GOLF_HAZARDS),         tr(STR_GOLF_OUT_OF_BOUNDS)};
  const uint16_t penaltyStrokes = static_cast<uint16_t>(entry.hazards + entry.obs * 2);
  const uint16_t values[] = {entry.strokes, 0,        entry.putts, entry.in100, entry.out100, penaltyStrokes,
                             entry.hazards, entry.obs};
  uint8_t rows = 0;
  for (uint8_t dataRow = 0; dataRow < 8; ++dataRow) {
    if ((!hasPar && dataRow == 1) || (!entry.penaltiesRecorded && dataRow >= 5)) continue;
    snprintf(cells[rows][0], sizeof(cells[rows][0]), "%s", labels[dataRow]);
    if (dataRow == 1) {
      formatToPar(static_cast<int16_t>(entry.strokes) - entry.par, cells[rows][1], sizeof(cells[rows][1]));
    } else {
      snprintf(cells[rows][1], sizeof(cells[rows][1]), "%u", static_cast<unsigned>(values[dataRow]));
    }
    ++rows;
  }

  if (exportFailed || !archiveFilename[0]) {
    fui::TextStyle noteStyle = screen.theme().smallText;
    noteStyle.align = fui::TextAlign::Center;
    const int16_t noteHeight = screen.target().lineHeight(noteStyle.font);
    const int16_t bodyLine = screen.target().lineHeight(screen.theme().bodyText.font);
    const int16_t spareHeight = screen.body().height - noteHeight - rows * bodyLine;
    const int16_t noteGap =
        spareHeight > 0 ? golfui::minValue(static_cast<int16_t>(metrics.verticalSpacing), spareHeight) : 0;
    screen.target().text(screen.takeBottom(noteHeight, noteGap),
                         exportFailed ? tr(STR_GOLF_EXPORT_ERROR) : tr(STR_GOLF_CSV_DETAIL_UNAVAILABLE), noteStyle);
  }

#if FREEINK_DEVICE_X4PRO
  golfart::drawImprint(screen, imprint, rows * screen.target().lineHeight(screen.theme().bodyText.font));
#endif
  const fui::Rect body = screen.body();
  const int16_t pad = golfui::minValue(20, static_cast<int16_t>(body.width / 8));
  auto labelStyle = screen.theme().bodyText;
  labelStyle.align = fui::TextAlign::Left;
  auto valueStyle = screen.theme().bodyText;
  valueStyle.align = fui::TextAlign::Right;
  valueStyle.bold = true;
  for (uint8_t row = 0; row < rows; ++row) {
    const fui::Rect rowRect = golfui::evenRow(body, rows, row);
    const fui::Rect inner = golfui::inset(rowRect, {0, pad, 0, pad});
    const int16_t valueW = static_cast<int16_t>(inner.width / 3);
    const int16_t labelW = static_cast<int16_t>(inner.width - valueW);
    labelStyle.bold = row == 0;
    screen.target().text({inner.x, inner.y, labelW, inner.height}, cells[row][0], labelStyle);
    screen.target().text({static_cast<int16_t>(inner.x + labelW), inner.y, valueW, inner.height}, cells[row][1],
                         valueStyle);
    screen.target().line({rowRect.x, static_cast<int16_t>(rowRect.bottom() - 1)},
                         {static_cast<int16_t>(rowRect.right() - 1), static_cast<int16_t>(rowRect.bottom() - 1)}, 1,
                         fui::Paint::solid(fui::Color::Black));
  }
}

void GolfRoundSummaryActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, playerLabel, entry.course);
  renderUi();
  golfui::drawFooter(renderer, mappedInput,
                     {tr(STR_BACK), archiveFilename[0] ? tr(STR_GOLF_EXPORT_SEND) : tr(STR_GOLF_EXPORT_SHARE_SUMMARY),
                      "", archiveFilename[0] ? tr(STR_GOLF_RECAP) : ""});
  renderer.displayBuffer();
}

#endif
