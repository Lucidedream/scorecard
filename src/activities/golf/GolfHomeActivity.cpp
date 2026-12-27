#include "GolfHomeActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FreeInkUIIcon.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>

#include <cstdio>

#include "GolfCoursePickerActivity.h"
#include "GolfNavigation.h"
#include "GolfPlayerSelectActivity.h"
#include "GolfSetupActivity.h"
#include "GolfTiles.h"
#include "GolfTipListActivity.h"
#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"
#include "golf/CourseStore.h"
#include "golf/GolfQuotesStore.h"
#include "golf/GolfRoundStore.h"
#include "golf/GolfTips.h"
#include "golf/RoundArchive.h"

#if FREEINK_DEVICE_X4PRO
#include "GolfStrings.h"
#endif

namespace fui = freeink::ui;

namespace {

constexpr char INDEX_PATH[] = "/golf/rounds/index.csv";

// Use the same line breaks for painting as for measuring the space above the countdown.
void drawQuoteLines(fui::DrawTarget& target, const fui::Rect rect, const char* text, const fui::TextStyle style) {
  auto lineStyle = style;
  lineStyle.maxLines = 1;
  lineStyle.align = fui::TextAlign::Left;
  fui::layoutText(target, rect, text, style,
                  [&](const char* line, const fui::Rect bounds) { target.text(bounds, line, lineStyle); });
}

#if FREEINK_DEVICE_X4PRO
void formatTiming(const golfseason::Edition& edition, char* output, const size_t capacity) {
  static constexpr StrId MONTHS[] = {StrId::STR_GOLF_APR, StrId::STR_GOLF_MAY, StrId::STR_GOLF_JUN, StrId::STR_GOLF_JUL,
                                     StrId::STR_GOLF_AUG};
  if (edition.month < 4 || edition.month > 8) {
    output[0] = '\0';
    return;
  }
  char status[40];
  if (edition.round() == 4) {
    snprintf(status, sizeof(status), "%s", tr(STR_GOLF_MAJOR_FINAL));
  } else if (edition.round()) {
    snprintf(status, sizeof(status), tr(STR_GOLF_MAJOR_ROUND_FORMAT), static_cast<unsigned>(edition.round()));
  } else if (edition.daysToStart == 1) {
    snprintf(status, sizeof(status), "%s", tr(STR_GOLF_MAJOR_TOMORROW));
  } else {
    snprintf(status, sizeof(status), tr(STR_GOLF_MAJOR_DAYS_FORMAT), static_cast<unsigned>(edition.daysToStart));
  }
  snprintf(output, capacity, tr(STR_GOLF_MAJOR_DATES_FORMAT), I18N.get(MONTHS[edition.month - 4]),
           static_cast<unsigned>(edition.openingDay), edition.openingDay + 3u, static_cast<unsigned>(edition.year),
           status);
}
#endif

}  // namespace

void GolfHomeActivity::onEnter() {
  const GolfHomeEntryDecision decision = golfReadHomeEntry();
  hasOpenRound = decision.showResume;
  showNewRound = decision.showNew;
  stateError = decision.stateError;
  cleanupError = decision.cleanupOnly;

  destinationCount = 0;
  if (showNewRound) destinations[destinationCount++] = Destination::NewRound;
  destinations[destinationCount++] = Destination::History;
  destinations[destinationCount++] = Destination::CourseMap;
  destinations[destinationCount++] = Destination::Tips;
  selected = 0;
  resumeFocused = hasOpenRound;
  scanIndexSummary();
#if FREEINK_DEVICE_X4PRO
  season.begin(false);
#endif
  quotePresent = golfPickRandomQuote(quoteText, sizeof(quoteText), quoteAuthor, sizeof(quoteAuthor), quoteHasAuthor);
  {
    const GolfTipsListResult tips = GolfTipsStore::enumerate(nullptr, GOLF_MAX_TIPS);
    tipsError = tips.directoryError;
    tipsNoteCount = tips.count;
  }
  scanCourseCount();
  refreshDetail();

  Activity::onEnter();
  resetUi();
  app.on(ACTION_TILE, &GolfHomeActivity::actionTrampoline, this);
  app.on(ACTION_RESUME, &GolfHomeActivity::actionTrampoline, this);
  app.setScreen(&GolfHomeActivity::screenTrampoline, this);
  requestUpdate();
}

const char* GolfHomeActivity::headerTitle() const {
  if (cleanupError) return tr(STR_GOLF_ARCHIVE_CLEANUP_ERROR);
  return stateError ? tr(STR_GOLF_STATE_ERROR) : tr(STR_GOLF_APP_TITLE);
}

void GolfHomeActivity::scanIndexSummary() {
  indexSummary.reset();
  indexLoadError = !RoundArchive::recoverIndex(recovery);
  if (indexLoadError || !Storage.exists(INDEX_PATH)) return;

  HalFile file;
  if (!Storage.openFileForRead("GOLF", INDEX_PATH, file)) {
    indexLoadError = true;
    return;
  }
  while (file.available() > 0) {
    const int bytesRead = file.read(chunk, sizeof(chunk));
    if (bytesRead <= 0) {
      indexLoadError = true;
      indexSummary.reset();
      return;
    }
    indexSummary.feed(chunk, static_cast<size_t>(bytesRead));
  }
  indexSummary.finish();
}

const char* GolfHomeActivity::destinationLabel(const Destination destination) const {
  switch (destination) {
    case Destination::NewRound:
      return tr(STR_GOLF_NEW_ROUND);
    case Destination::History:
      return tr(STR_GOLF_HISTORY);
    case Destination::CourseMap:
      return tr(STR_GOLF_COURSE_MAP);
    case Destination::Tips:
    default:
      return tr(STR_GOLF_TIPS);
  }
}

fui::BitmapRef GolfHomeActivity::destinationIcon(const Destination destination) const {
  switch (destination) {
    case Destination::NewRound:
      return fui::bitmapFromIcon(icon_land_plot_32);
    case Destination::History:
      return fui::bitmapFromIcon(icon_scroll_text_32);
    case Destination::CourseMap:
      return fui::bitmapFromIcon(icon_map_32);
    case Destination::Tips:
    default:
      return fui::bitmapFromIcon(icon_lightbulb_32);
  }
}

void GolfHomeActivity::refreshDetail() {
  detailLine[0] = '\0';
  if (selected >= destinationCount) return;
  if (indexLoadError) {
    snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_ROUNDS_UNAVAILABLE_SHORT));
    return;
  }

  switch (destinations[selected]) {
    case Destination::NewRound: {
      if (!indexSummary.hasLatestRound()) {
        snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_NO_ROUNDS_YET));
        return;
      }
      const GolfIndexRow& latest = indexSummary.latestRound();
      if (latest.par == 0) {
        snprintf(detailLine, sizeof(detailLine), tr(STR_GOLF_LAST_ROUND_PAR_FREE_FORMAT), latest.course,
                 latest.strokes);
        return;
      }
      char toPar[8]{};
      const int difference = static_cast<int>(latest.strokes) - latest.par;
      if (difference == 0) {
        snprintf(toPar, sizeof(toPar), "%s", tr(STR_GOLF_EVEN));
      } else {
        snprintf(toPar, sizeof(toPar),
                 difference > 0 ? tr(STR_GOLF_TO_PAR_POSITIVE_FORMAT) : tr(STR_GOLF_TO_PAR_NEGATIVE_FORMAT),
                 difference);
      }
      snprintf(detailLine, sizeof(detailLine), tr(STR_GOLF_LAST_ROUND_FORMAT), latest.course, latest.strokes, toPar);
      return;
    }
    case Destination::History:
      snprintf(detailLine, sizeof(detailLine), tr(STR_GOLF_ROUNDS_RECORDED_FORMAT),
               static_cast<unsigned long>(indexSummary.totalRounds()));
      return;
    case Destination::CourseMap:
      if (courseCountError) {
        snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_COURSES_UNAVAILABLE));
      } else if (courseCount == 1) {
        snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_COURSES_COUNT_ONE));
      } else {
        snprintf(detailLine, sizeof(detailLine), tr(STR_GOLF_COURSES_COUNT_FORMAT), static_cast<unsigned>(courseCount));
      }
      return;
    case Destination::Tips:
      if (tipsError) {
        snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_TIPS_UNAVAILABLE));
      } else if (tipsNoteCount == 0) {
        snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_TIPS_NONE));
      } else if (tipsNoteCount == 1) {
        snprintf(detailLine, sizeof(detailLine), "%s", tr(STR_GOLF_TIPS_COUNT_ONE));
      } else {
        snprintf(detailLine, sizeof(detailLine), tr(STR_GOLF_TIPS_COUNT_FORMAT),
                 static_cast<unsigned long>(tipsNoteCount));
      }
      return;
  }
}

void GolfHomeActivity::scanCourseCount() {
  auto files = makeUniqueNoThrow<GolfCourseFile[]>(GOLF_MAX_COURSES);
  if (!files) {
    LOG_ERR("GOLF", "OOM: home course count scratch (%u entries)", GOLF_MAX_COURSES);
    courseCountError = true;
    courseCount = 0;
    return;
  }
  const GolfCourseListResult result = CourseStore::enumerate(files.get(), GOLF_MAX_COURSES);
  courseCountError = result.count == 0;
  courseCount = result.count;
}

void GolfHomeActivity::activateDestination(const Destination destination) {
  app.clearTapFlash();
  switch (destination) {
    case Destination::NewRound:
      openGolfNewRound(activityManager, renderer, mappedInput);
      return;
    case Destination::Tips: {
      auto list = makeUniqueNoThrow<GolfTipListActivity>(renderer, mappedInput);
      if (!list) {
        LOG_ERR("GOLF", "OOM: tip list activity");
        return;
      }
      startActivityForResult(std::move(list), nullptr);
      return;
    }
    case Destination::CourseMap: {
      auto list = makeUniqueNoThrow<GolfCoursePickerActivity>(renderer, mappedInput);
      if (!list) {
        LOG_ERR("GOLF", "OOM: course map list activity");
        return;
      }
      startActivityForResult(std::move(list), nullptr);
      return;
    }
    case Destination::History:
      break;
  }
  auto selector = makeUniqueNoThrow<GolfPlayerSelectActivity>(renderer, mappedInput);
  if (!selector) {
    LOG_ERR("GOLF", "OOM: player selector activity");
    return;
  }
  startActivityForResult(std::move(selector), nullptr);
}

void GolfHomeActivity::activateSelected() {
  if (resumeFocused) {
    app.clearTapFlash();
    openGolfScoring(activityManager, renderer, mappedInput);
  } else if (selected < destinationCount) {
    activateDestination(destinations[selected]);
  }
}

void GolfHomeActivity::moveSelection(const int delta) {
  {
    RenderLock lock(*this);
    const uint8_t focusCount = static_cast<uint8_t>(destinationCount + (hasOpenRound ? 1 : 0));
    if (focusCount < 2) return;
    const uint8_t current = resumeFocused ? 0 : static_cast<uint8_t>(selected + (hasOpenRound ? 1 : 0));
    const uint8_t next = static_cast<uint8_t>((current + focusCount + delta) % focusCount);
    resumeFocused = hasOpenRound && next == 0;
    if (!resumeFocused) selected = static_cast<uint8_t>(next - (hasOpenRound ? 1 : 0));
    refreshDetail();
  }
  requestUpdate();
}

void GolfHomeActivity::loop() {
#if FREEINK_DEVICE_X4PRO
  if (season.refreshDate()) requestUpdate();
#endif
  const char* confirm = resumeFocused                                     ? tr(STR_GOLF_OPEN)
                        : destinations[selected] == Destination::NewRound ? tr(STR_GOLF_START)
                                                                          : tr(STR_GOLF_OPEN);
  golfui::FooterInput input(mappedInput,
                            {tr(STR_BACK), confirm, destinationCount > 1 ? tr(STR_GOLF_BUTTON_PREVIOUS) : "",
                             destinationCount > 1 ? tr(STR_GOLF_BUTTON_NEXT) : ""});
  if (input.wasReleased(golfui::FooterAction::Back)) {
    onGoHome();
    return;
  }
  if (input.wasReleased(golfui::FooterAction::Confirm)) {
    activateSelected();
    return;
  }
  const int frontDelta = input.releasedFrontNavigationDelta();
  if (frontDelta != 0) {
    moveSelection(frontDelta);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    moveSelection(-1);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    moveSelection(1);
    return;
  }
  const auto route = routeTouch(mappedInput);
  if (route.routed && app.invalidated()) requestUpdate();
}

void GolfHomeActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfHomeActivity*>(user)->buildScreen(screen);
}

void GolfHomeActivity::actionTrampoline(const fui::ActionEvent& event, void* user) {
  auto* self = static_cast<GolfHomeActivity*>(user);
  if (event.action == ACTION_RESUME) {
    self->app.clearTapFlash();
    openGolfScoring(activityManager, self->renderer, self->mappedInput);
    return;
  }
  if (event.action != ACTION_TILE || event.value < 0 || event.value >= self->destinationCount) return;
  {
    RenderLock lock(*self);
    self->resumeFocused = false;
    self->selected = static_cast<uint8_t>(event.value);
    self->refreshDetail();
  }
  self->activateSelected();
}

#if FREEINK_DEVICE_X4PRO
void GolfHomeActivity::drawSeason(UiScreen& screen, const fui::Rect band, const int spacing) const {
  const auto& edition = season.edition;
  auto title = screen.theme().bodyText;
  title.bold = true;
  title.align = fui::TextAlign::Center;
  auto timing = screen.theme().smallText;
  timing.align = fui::TextAlign::Center;
  auto& target = screen.target();
  const auto layout =
      golfart::layout(edition, band, spacing, target.lineHeight(title.font), target.lineHeight(timing.font), true);
  if (layout.print) target.bitmap(layout.illustration, layout.print, fui::BitmapMode::Center);
  if (layout.title.empty()) return;
  char line[96];
  formatTiming(edition, line, sizeof(line));
  target.text(layout.title, I18N.get(golfseason::THEME_LABELS[golfseason::choice(edition.major)]), title);
  timing.bold = edition.round() == 4;
  target.text(layout.timing, line, timing);
}
#endif

void GolfHomeActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(layout.contentMargins);
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  // Four tiles across 480 px leave ~118 px each; the row is a little shorter
  // than the three-tile layout so the 32 px icon and its label stay in
  // proportion at the narrower width (CONTRACTS-V2 §25.3).
  const fui::Rect tiles = golfui::takeTileStrip(screen, static_cast<int16_t>(metrics.verticalSpacing));
  for (uint8_t index = 0; index < destinationCount; ++index) {
    golfui::drawTile(screen, golfui::tileCell(tiles, destinationCount, index), ACTION_TILE, index,
                     !resumeFocused && index == selected, destinationIcon(destinations[index]),
                     destinationLabel(destinations[index]));
  }

  if (hasOpenRound) {
    fui::ButtonProps resume{};
    resume.label = GOLF_ROUND_STORE.isEditing() ? tr(STR_GOLF_RESUME_EDIT) : tr(STR_GOLF_RESUME_ROUND);
    resume.action = ACTION_RESUME;
    resume.inputMask = fui::InputTouch;
    resume.text = screen.theme().bodyText;
    resume.text.bold = true;
    resume.state = resumeFocused ? fui::StateSelected : fui::StateNormal;
    screen.button(resume, screen.takeBottom(64, static_cast<int16_t>(metrics.verticalSpacing)));
  }

#if FREEINK_DEVICE_X4PRO
  if (layout.body.width > layout.body.height) {
    // Keep the short landscape band tall enough for both the quote and countdown.
    const auto detail = screen.body();
    const int16_t split = detail.width * 2 / 5;
    screen.insetContent({0, static_cast<int16_t>(detail.width - split), 0, 0});
    golfui::drawDetail(screen, destinationLabel(destinations[selected]), detailLine, metrics.verticalSpacing);
    const auto side = golfui::inset(detail, {0, 0, 0, static_cast<int16_t>(split + metrics.verticalSpacing)});
    drawAmbient(screen, side, screen.theme().spaceSm, true);
    return;
  }
#endif
  golfui::drawDetail(screen, destinationLabel(destinations[selected]), detailLine, metrics.verticalSpacing);
  drawAmbient(screen, screen.body(), metrics.verticalSpacing, false);
}

void GolfHomeActivity::drawAmbient(UiScreen& screen, fui::Rect band, const int spacing, const bool compact) const {
  if (!quotePresent) {
#if FREEINK_DEVICE_X4PRO
    drawSeason(screen, band, spacing);
#endif
    return;
  }
  fui::TextStyle quoteStyle = compact ? screen.theme().smallText : screen.theme().bodyText;
  quoteStyle.align = fui::TextAlign::Center;
  quoteStyle.maxLines = 4;
  fui::TextStyle authorStyle = screen.theme().smallText;
  authorStyle.align = fui::TextAlign::Center;
  authorStyle.maxLines = compact ? 1 : 2;

  char displayQuote[GOLF_QUOTE_TEXT_CAPACITY + 7];
  snprintf(displayQuote, sizeof(displayQuote), "\xE2\x80\x9C%s\xE2\x80\x9D", quoteText);
  char displayAuthor[GOLF_QUOTE_AUTHOR_CAPACITY + 5];
  displayAuthor[0] = '\0';
  if (quoteHasAuthor) snprintf(displayAuthor, sizeof(displayAuthor), "\xE2\x80\x94 %s", quoteAuthor);

  const int16_t quoteHeight = fui::measureWrappedText(screen.target(), displayQuote, quoteStyle, band.width).height;
  const int16_t authorHeight =
      quoteHasAuthor ? fui::measureWrappedText(screen.target(), displayAuthor, authorStyle, band.width).height : 0;
  const int16_t interline = quoteHasAuthor ? static_cast<int16_t>(spacing) : 0;
  const int16_t contentHeight = static_cast<int16_t>(quoteHeight + interline + authorHeight);
#if FREEINK_DEVICE_X4PRO
  const int caption = season.edition.year ? screen.target().lineHeight(screen.theme().bodyText.font) +
                                                screen.target().lineHeight(screen.theme().smallText.font)
                                          : 0;
  const auto bands = golfart::dashboardBands(band, spacing, caption, contentHeight);
  drawSeason(screen, bands.season, spacing);
  band = bands.quote;
#else
  if (band.height < screen.target().lineHeight(authorStyle.font) * 2 + spacing) return;
#endif
  if (contentHeight > band.height) return;
  const int16_t top = static_cast<int16_t>(band.y + (band.height - contentHeight) / 2);
  drawQuoteLines(screen.target(), {band.x, top, band.width, quoteHeight}, displayQuote, quoteStyle);
  if (quoteHasAuthor) {
    drawQuoteLines(screen.target(),
                   {band.x, static_cast<int16_t>(top + quoteHeight + interline), band.width, authorHeight},
                   displayAuthor, authorStyle);
  }
}

void GolfHomeActivity::drawFooter() const {
  const char* confirm = resumeFocused                                     ? tr(STR_GOLF_OPEN)
                        : destinations[selected] == Destination::NewRound ? tr(STR_GOLF_START)
                                                                          : tr(STR_GOLF_OPEN);
  golfui::drawFooter(renderer, mappedInput,
                     {tr(STR_BACK), confirm, destinationCount > 1 ? tr(STR_GOLF_BUTTON_PREVIOUS) : "",
                      destinationCount > 1 ? tr(STR_GOLF_BUTTON_NEXT) : ""});
}

void GolfHomeActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto layout = golfui::chromeLayout(renderer, mappedInput, metrics.topPadding);
  golfui::drawHeader(renderer, layout.header, headerTitle());
  renderUi();
  drawFooter();
  renderer.displayBuffer();
}

#endif
