#if CROSSPOINT_GOLF && FREEINK_DEVICE_X4PRO

#include "GolfClubhouse.h"

#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdio>

#include "GolfClubhouseLayout.h"
#include "GolfNavigation.h"
#include "GolfReviewFormat.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"
#include "components/icons/listIcons.h"
#include "components/icons/scorecard.h"
#include "golf/GolfRoundStore.h"

namespace fui = freeink::ui;

namespace {
constexpr fui::ActionId SELECT = 1;
constexpr auto BLACK = fui::Paint::solid(fui::Color::Black);
constexpr auto WHITE = fui::Paint::solid(fui::Color::White);

void describeLiveRound(char* output, const size_t size) {
  if (isGolfRoundDirty() || hasGolfRoundSaveFailed()) return;
  const auto preview = GOLF_ROUND_STORE.previewLiveRound();
  if (!preview) return;
  const auto& round = *preview;
  char status[24];
  golfFormatRoundStatus(round, round.players[round.currentPlayer].score, tr(STR_GOLF_EVEN),
                        tr(STR_GOLF_TO_PAR_POSITIVE_FORMAT), tr(STR_GOLF_TO_PAR_NEGATIVE_FORMAT),
                        tr(STR_GOLF_ROUND_STATUS_FORMAT), status, sizeof(status));
  snprintf(output, size, tr(STR_GOLF_MENU_CONTEXT_FORMAT), round.currentHole + 1u, status);
}

void drawTool(UiAppHost::UiScreen& screen, const fui::Rect cell, const int index, const bool selected,
              const freeink::Icon& icon, const char* label) {
  screen.frame().hit(cell, SELECT, index, fui::InputTouch);
  auto& target = screen.target();
  if (selected)
    target.fill(cell, BLACK);
  else
    target.stroke(cell, BLACK, 2);
  auto style = screen.theme().bodyText;
  style.bold = true;
  style.align = fui::TextAlign::Center;
  style.maxLines = 1;
  if (target.measureText(style.font, label, style).width > cell.width - 12) style.font = screen.theme().smallText.font;
  if (selected) style.color = fui::Color::White;
  const int16_t line = target.lineHeight(style.font);
  const int16_t top = cell.y + (cell.height - 32 - 6 - line) / 2;
  target.bitmap({cell.x, top, cell.width, 32}, fui::bitmapFromIcon(icon), fui::BitmapMode::Center,
                selected ? WHITE : BLACK);
  target.text(
      {static_cast<int16_t>(cell.x + 6), static_cast<int16_t>(top + 38), static_cast<int16_t>(cell.width - 12), line},
      label, style);
}
}  // namespace

GolfClubhouse::GolfClubhouse(GfxRenderer& renderer) : UiAppHost(renderer), renderer(renderer) {}

void GolfClubhouse::begin(const bool plugins, const bool opds) {
  hasPlugins = plugins;
  hasExtra = plugins || opds;
  describeLiveRound(resumeDetail, sizeof(resumeDetail));
  season.begin(true);
  resetUi();
  app.setScreen([](UiScreen& screen, void* user) { static_cast<GolfClubhouse*>(user)->draw(screen); }, this);
}

int GolfClubhouse::tapped(const MappedInputManager& input) {
  const auto touch = routeTouch(input);
  if (!touch.snap.touchReleased || touch.event.action != SELECT) return -1;
  app.clearTapFlash();
  return touch.event.value;
}

void GolfClubhouse::paint(const int selection) {
  selected = selection;
  renderUi();
}

void GolfClubhouse::draw(UiScreen& screen) {
  const auto layout = golfui::clubhouseLayout(
      screen.frame().safeRect(), UITheme::getInstance().getMetrics().homeTopPadding, resumeDetail[0] != '\0');
  auto& target = screen.target();
  screen.frame().hit(layout.hero, SELECT, 0, fui::InputTouch);
  target.stroke(layout.hero, BLACK, 2);
  const auto& edition = season.edition;
  const auto print = golfart::forBand(static_cast<uint8_t>(edition.major), layout.print, 2, edition.tournamentWeek());
  if (print) target.bitmap(layout.print, print, fui::BitmapMode::Center);

  const auto bar = layout.action;
  if (selected == 0)
    target.fill(bar, BLACK);
  else
    target.stroke(bar, BLACK, 2);
  const int16_t cy = bar.y + bar.height / 2;
  if (selected == 0) target.fill({static_cast<int16_t>(bar.x + 12), static_cast<int16_t>(cy - 20), 40, 40}, WHITE);
  renderer.drawIcon(ScorecardIcon, bar.x + 16, cy - 16, 32);
  auto title = screen.theme().titleText;
  title.bold = true;
  title.align = fui::TextAlign::Center;
  title.maxLines = 1;
  if (selected == 0) title.color = fui::Color::White;
  target.text(golfui::inset(bar, {0, 56, 0, 56}), tr(STR_GOLF_APP_TITLE), title);
  target.bitmap({static_cast<int16_t>(bar.right() - 40), bar.y, 24, bar.height},
                fui::bitmapFromIcon(icon_chevron_right_24), fui::BitmapMode::Center, selected == 0 ? WHITE : BLACK);

  if (!layout.resume.empty()) {
    screen.frame().hit(layout.resume, SELECT, 1, fui::InputTouch);
    if (selected == 1)
      target.fill(layout.resume, BLACK);
    else
      target.stroke(layout.resume, BLACK, 2);
    auto text = screen.theme().bodyText;
    text.bold = true;
    text.maxLines = 1;
    text.align = fui::TextAlign::Left;
    if (selected == 1) text.color = fui::Color::White;
    const auto row = golfui::inset(layout.resume, {0, 16, 0, 16});
    target.text(golfui::tileCell(row, 2, 0), tr(STR_GOLF_RESUME_ROUND), text);
    text.align = fui::TextAlign::Right;
    text.font = screen.theme().smallText.font;
    target.text(golfui::tileCell(row, 2, 1), resumeDetail, text);
  }

  uint8_t tool = 0;
  const auto add = [&](const freeink::Icon& icon, const char* label) {
    const int index = firstTool() + tool;
    drawTool(screen, golfui::clubhouseTool(layout.grid, hasExtra, tool++), index, selected == index, icon, label);
  };
  add(icon_folder_32, tr(STR_BROWSE_FILES));
  add(icon_library_32, tr(STR_LIBRARY));
  if (hasExtra) add(hasPlugins ? icon_blocks_32 : icon_wifi_32, hasPlugins ? tr(STR_PLUGINS) : tr(STR_OPDS_BROWSER));
  add(icon_upload_32, tr(STR_FILE_TRANSFER));
  add(icon_settings_32, tr(STR_SETTINGS_TITLE));
}

#endif
