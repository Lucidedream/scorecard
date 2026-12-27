#if defined(CROSSPOINT_GOLF) && FREEINK_DEVICE_X4PRO

#include "GolfMajorsActivity.h"

#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdio>

#include "GolfStamp.h"
#include "GolfStrings.h"
#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "golf/GolfPaths.h"

namespace fui = freeink::ui;

GolfMajorsActivity::GolfMajorsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const uint8_t slot,
                                       const char* label)
    : Activity("GolfMajors", renderer, mappedInput), UiAppHost(renderer), playerSlot(slot) {
  snprintf(playerLabel, sizeof(playerLabel), "%s", label);
}

void GolfMajorsActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  state = State::Reading;
  app.setScreen([](UiScreen& screen, void* user) { static_cast<GolfMajorsActivity*>(user)->buildScreen(screen); }, this);
  const auto today = golfToday();
  if (playerSlot >= GolfRound::MAX_PLAYERS) {
    state = State::Error;
  } else if (!today) {
    state = State::NoClock;
  } else {
    scan = makeUniqueNoThrow<GolfMajorsScan>(playerSlot, today);
    if (!scan) {
      LOG_ERR("GOLF", "OOM: Majors scan (%u bytes)", static_cast<unsigned>(sizeof(GolfMajorsScan)));
      state = State::Error;
    }
  }
  requestUpdate();
}

void GolfMajorsActivity::onExit() {
  scan.reset();
  Activity::onExit();
}

void GolfMajorsActivity::loop() {
  golfui::FooterInput input(mappedInput, {tr(STR_BACK), "", "", ""});
  if (input.wasReleased(golfui::FooterAction::Back) || input.wasReleased(golfui::FooterAction::Confirm)) {
    finish();
    return;
  }
  if (!scan) return;
  // The render task reads the collection only after Ready is published.
  const auto step = scan->advance(majors);
  if (step == GolfMajorsScan::Step::Reading) return;
  scan.reset();
  {
    RenderLock lock(*this);
    state = step == GolfMajorsScan::Step::Ready ? State::Ready : State::Error;
  }
  requestUpdate();
}

void GolfMajorsActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);
  switch (state) {
    case State::Reading:
      return screen.centeredText(tr(STR_GOLF_STATS_READING));
    case State::NoClock:
      return screen.centeredText(tr(STR_GOLF_MAJORS_CLOCK));
    case State::Error:
      return screen.centeredText(tr(STR_GOLF_MAJORS_ERROR));
    case State::Ready:
      break;
  }

  auto title = screen.theme().titleText;
  title.align = fui::TextAlign::Center;
  title.bold = true;
  char progress[64];
  const auto earned = majors.earned();
  snprintf(progress, sizeof(progress), tr(STR_GOLF_MAJORS_PROGRESS_FORMAT), static_cast<unsigned>(earned));
  const auto gap = screen.theme().spaceSm;
  screen.target().text(screen.takeTop(screen.target().lineHeight(title.font), gap),
                       earned == GolfMajors::COUNT ? tr(STR_GOLF_PERSONAL_SLAM) : progress, title);
  auto note = screen.theme().smallText;
  note.align = fui::TextAlign::Center;
  note.maxLines = 2;
  const char* text = majors.skipped ? tr(STR_GOLF_MAJORS_SKIPPED) : tr(STR_GOLF_MAJORS_RULE);
  const auto height = fui::measureWrappedText(screen.target(), text, note, screen.body().width).height;
  screen.target().text(screen.takeBottom(height, gap), text, note);
  for (uint8_t i = 0; i < GolfMajors::COUNT; ++i) {
    drawMajor(screen, golfui::evenRow(screen.body(), GolfMajors::COUNT, i), i);
  }
}

void GolfMajorsActivity::drawMajor(UiScreen& screen, const fui::Rect row, const uint8_t index) const {
  const auto& score = majors.latest[index];
  const auto major = static_cast<golfseason::Major>(index);
  auto& target = screen.target();
  const auto detail = screen.theme().smallText;
  auto title = screen.theme().bodyText;
  const auto layout = golfui::majorRow(row, screen.theme().spaceSm, target.lineHeight(title.font),
                                        target.lineHeight(detail.font), score.dateYmd != 0);
  golfart::drawSeal(target, layout.seal, major, score.dateYmd != 0);
  if (layout.title.empty()) return;
  if (layout.title.height < target.lineHeight(title.font)) title = detail;
  title.bold = true;
  target.text(layout.title, I18N.get(golfseason::THEME_LABELS[golfseason::choice(major)]), title);
  if (!layout.course.empty()) target.text(layout.course, score.course, detail);
  char date[GOLF_DATE_BUFFER_SIZE];
  char info[80];
  const bool earned = golfFormatDate(score.dateYmd, date, sizeof(date));
  if (earned) {
    snprintf(info, sizeof(info), tr(STR_GOLF_MAJORS_SCORE_FORMAT), date, static_cast<unsigned>(score.holes),
             static_cast<unsigned>(score.strokes));
  }
  target.text(layout.detail, earned ? info : tr(STR_GOLF_STAMP_MISSING), detail);
  target.line({row.x, row.y}, {static_cast<int16_t>(row.right() - 1), row.y}, 1, fui::Paint::solid(fui::Color::Black));
}

void GolfMajorsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, UITheme::getInstance().getMetrics().topPadding);
  golfui::drawHeader(renderer, chrome.header, playerLabel, tr(STR_GOLF_MAJORS));
  renderUi();
  renderer.displayBuffer();
}

#endif
