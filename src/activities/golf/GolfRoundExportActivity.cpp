#include "GolfRoundExportActivity.h"

#if defined(CROSSPOINT_GOLF)

#include <FontCacheManager.h>
#include <HalDisplay.h>
#include <I18n.h>
#include <Memory.h>
#include <WiFi.h>
#include <esp_random.h>
#include <esp_wifi.h>

#include <cstdio>
#include <cstring>

#include "GolfUiLayout.h"
#include "components/UITheme.h"
#include "golf/CourseStore.h"
#include "golf/GolfPenalty.h"
#include "golf/GolfQrPayload.h"
#include "golf/GolfRoundFile.h"
#include "golf/GolfStats.h"

namespace fui = freeink::ui;

GolfRoundExportActivity::GolfRoundExportActivity(GfxRenderer& renderer, MappedInputManager& input,
                                                 const GolfRound& round, uint8_t slot, bool archived,
                                                 const char* filename)
    : Activity("GolfExport", renderer, input), UiAppHost(renderer) {
  data.round = round;
  data.playerSlot = slot;
  data.archived = archived;
  if (filename) snprintf(archiveFilename, sizeof(archiveFilename), "%s", filename);
  if (slot >= GolfRound::MAX_PLAYERS) return;
  const auto& player = round.players[slot];
  auto& summary = data.summary;
  snprintf(summary.course, sizeof(summary.course), "%s", round.courseName);
  snprintf(summary.playerName, sizeof(summary.playerName), "%s", player.name);
  summary.dateYmd = round.dateYmd;
  summary.playerSlot = slot;
  summary.holes = round.holeCount;
  summary.strokes = golfScore(round, player.score);
  summary.par = golfParTotal(round, player.score);
  summary.putts = golfPuttsTotal(round, player.score);
  summary.in100 = golfIn100Total(round, player.score);
  summary.out100 = golfLongTotal(round, player.score);
  summary.hazards = golfHazardsForRound(player.score, round.holeCount);
  summary.obs = golfObsForRound(player.score, round.holeCount);
  summary.fairways = golfFairwaysHit(round, player.score);
  summary.fairwayHoles = golfFairwaysAnswered(round, player.score);
  summary.gir = golfGreensInRegulation(round, player.score);
  summary.girHoles = golfGreensEligible(round, player.score);
  summary.penaltiesRecorded = false;        // If archive reload fails, old provenance is unknown.
  summary.fairwaysRecorded = false;         // Same: the fairway record's provenance is unknown on reload failure.
  summary.girRecorded = golfHasPar(round);  // GIR is derived, so it is correct for the in-memory round.
}

GolfRoundExportActivity::GolfRoundExportActivity(GfxRenderer& renderer, MappedInputManager& input,
                                                 const GolfHistoryEntry& summary, const char* filename)
    : Activity("GolfExport", renderer, input), UiAppHost(renderer) {
  data.summary = summary;
  data.playerSlot = summary.playerSlot;
  data.detailed = false;
  data.penaltiesRecorded = summary.penaltiesRecorded;
  data.fairwaysRecorded = summary.fairwaysRecorded;
  if (filename) snprintf(archiveFilename, sizeof(archiveFilename), "%s", filename);
}

void GolfRoundExportActivity::onEnter() {
  Activity::onEnter();
  resetUi();
  app.setScreen(&GolfRoundExportActivity::screenTrampoline, this);
  connectionMessage = tr(STR_GOLF_EXPORT_READY);
  LOG_DBG("GOLFEXP", "Heap before export: %u", ESP.getFreeHeap());
  if (archiveFilename[0]) {
    GolfRoundFileInfo info{};
    const bool safe = strchr(archiveFilename, '/') == nullptr && strchr(archiveFilename, '\\') == nullptr;
    snprintf(archivePath, sizeof(archivePath), "/golf/rounds/%s", archiveFilename);
    data.detailed = safe && loadGolfRoundFile(archivePath, data.round, &info);
    data.penaltiesRecorded = data.detailed ? info.penaltiesRecorded : data.summary.penaltiesRecorded;
    data.fairwaysRecorded = data.detailed ? info.fairwaysRecorded : data.summary.fairwaysRecorded;
    data.repaired = data.detailed && info.repaired;
  }
  if (!golfFormatDate(data.round.dateYmd, roundDate, sizeof(roundDate)))
    snprintf(roundDate, sizeof(roundDate), "%s", tr(STR_GOLF_EM_DASH));
  hasRoundQr = prepareRoundQr();
  if (hasRoundQr)
    page = GolfExportPage::Qr;
  else
    startNetwork();
  requestUpdate();
}

bool GolfRoundExportActivity::prepareRoundQr() {
  qrReady = false;
  if (!data.detailed) return false;
  const uint32_t before = ESP.getFreeHeap();
  // Course lookup and payload scratch exceed the C3 stack budget. Both are
  // transient and released before rendering or starting the radio.
  struct BuildBuffers {
    GolfCourse course{};
    GolfCourseFile file{};
    uint8_t binary[GOLF_QR_BINARY_CAPACITY]{};
    char link[GOLF_QR_LINK_CAPACITY]{};
  };
  auto build = makeUniqueNoThrow<BuildBuffers>();
  if (!build) {
    LOG_ERR("GOLFEXP", "OOM: QR payload scratch");
    return false;
  }
  const char* names[2] = {nullptr, nullptr};
  if (CourseStore::findByName(data.round.courseName, build->file, build->course)) {
    for (uint8_t n = 0; n < data.round.holeCount / 9 && n < 2; ++n)
      if (data.round.nines[n] < build->course.nineCount) names[n] = build->course.nines[data.round.nines[n]].name;
  }
  size_t bytes = 0;
  if (!golfEncodeQrLink(data, names, build->binary, sizeof(build->binary), build->link, sizeof(build->link), bytes)) {
    LOG_DBG("GOLFEXP", "Round QR unavailable; using Wi-Fi export");
    return false;
  }
  // One checked allocation owns matrix and workspace until the page is left.
  qr = makeUniqueNoThrow<QrBuffers>();
  if (!qr) {
    LOG_ERR("GOLFEXP", "OOM: QR workspace");
    return false;
  }
  qrReady = golfqr::encode(qr->code, qr->workspace, build->link);
  if (!qrReady) {
    LOG_ERR("GOLFEXP", "Round QR generation failed");
    qr.reset();
    return false;
  }
  LOG_DBG("GOLFEXP", "Round QR: binary=%u URL=%u version=%u", static_cast<unsigned>(bytes),
          static_cast<unsigned>(strlen(build->link)), qr->code.version);
  build.reset();
  LOG_DBG("GOLFEXP", "QR heap: before=%u after=%u cost=%u", before, ESP.getFreeHeap(), before - ESP.getFreeHeap());
  return true;
}

void GolfRoundExportActivity::prepareWifiQr() {
  qrReady = qr && golfqr::encode(qr->code, qr->workspace, page == GolfExportPage::Report ? url : joinPayload, 5);
  if (!qrReady) LOG_ERR("GOLFEXP", "Wi-Fi QR generation failed");
}

void GolfRoundExportActivity::startNetwork() {
  qr.reset();
  qrReady = false;
  page = GolfExportPage::Join;
  stationCount = 0;
  lastStatusCheck = 0;
  connectionMessage = tr(STR_GOLF_EXPORT_READY);
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    errorMessage = tr(STR_GOLF_EXPORT_BUSY);
    requestUpdate();
    return;
  }
  if (auto* fonts = renderer.getFontCacheManager()) fonts->releaseSdFontCaches();
  ownsWifi = true;
  // Enable RF before generating credentials. No HTTP listener is exposed until
  // the password-protected AP configuration has replaced any retained config.
  if (!WiFi.mode(WIFI_AP)) {
    LOG_ERR("GOLFEXP", "Wi-Fi mode failed");
    stopNetwork();
    errorMessage = tr(STR_GOLF_EXPORT_ERROR);
    requestUpdate();
    return;
  }
  if (esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK) {
    LOG_ERR("GOLFEXP", "Volatile Wi-Fi configuration failed");
    stopNetwork();
    errorMessage = tr(STR_GOLF_EXPORT_ERROR);
    requestUpdate();
    return;
  }
  uint8_t randomBytes[16];
  esp_fill_random(randomBytes, sizeof(randomBytes));
  static constexpr char ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  for (uint8_t i = 0; i < 16; ++i) password[i] = ALPHABET[randomBytes[i] % (sizeof(ALPHABET) - 1)];
  password[16] = 0;
  snprintf(ssid, sizeof(ssid), "Scorecard-%04X", static_cast<unsigned>((ESP.getEfuseMac() >> 32) & 0xffff));
  if (!WiFi.softAP(ssid, password, 1, false, 1)) {
    LOG_ERR("GOLFEXP", "AP startup failed");
    stopNetwork();
    errorMessage = tr(STR_GOLF_EXPORT_ERROR);
    requestUpdate();
    return;
  }
  const IPAddress ip = WiFi.softAPIP();
  snprintf(url, sizeof(url), "http://%u.%u.%u.%u/", ip[0], ip[1], ip[2], ip[3]);
  snprintf(joinPayload, sizeof(joinPayload), "WIFI:T:WPA;S:%s;P:%s;;", ssid, password);
  snprintf(passwordLine, sizeof(passwordLine), tr(STR_GOLF_EXPORT_PASSWORD), password);
  qr = makeUniqueNoThrow<QrBuffers>();
  if (!qr) LOG_ERR("GOLFEXP", "OOM: Wi-Fi QR workspace");
  prepareWifiQr();
  if (ESP.getFreeHeap() < 50 * 1024 || !server.begin(data, golfExportTranslate, millis())) {
    LOG_ERR("GOLFEXP", "Export server unavailable, heap: %u", ESP.getFreeHeap());
    stopNetwork();
    errorMessage = tr(STR_GOLF_EXPORT_ERROR);
  }
  LOG_DBG("GOLFEXP", "Heap with AP/server: %u", ESP.getFreeHeap());
  requestUpdate();
}

void GolfRoundExportActivity::stopNetwork() {
  server.stop();
  if (ownsWifi) {
    if (!WiFi.softAPdisconnect(true)) LOG_ERR("GOLFEXP", "AP disconnect failed");
    if (!WiFi.mode(WIFI_OFF)) LOG_ERR("GOLFEXP", "Wi-Fi shutdown failed");
    ownsWifi = false;
  }
}

void GolfRoundExportActivity::onExit() {
  stopNetwork();
  qr.reset();
  LOG_DBG("GOLFEXP", "Heap after network teardown: %u", ESP.getFreeHeap());
  Activity::onExit();
}

golfui::FooterLabels GolfRoundExportActivity::footerLabels() const {
  if (errorMessage) return {tr(STR_GOLF_EXPORT_DONE), "", "", ""};
  if (page == GolfExportPage::Qr) return {tr(STR_GOLF_EXPORT_DONE), "", "", tr(STR_GOLF_EXPORT_PREVIOUS)};
  return {tr(STR_GOLF_EXPORT_DONE),
          page == GolfExportPage::Report ? tr(STR_GOLF_EXPORT_PREVIOUS) : tr(STR_GOLF_EXPORT_NEXT),
          page == GolfExportPage::Join && !hasRoundQr ? "" : tr(STR_GOLF_QR_PREVIOUS),
          page == GolfExportPage::Report ? "" : tr(STR_GOLF_EXPORT_NEXT)};
}

void GolfRoundExportActivity::changePage(GolfExportPage next) {
  if (next == page || errorMessage) return;
  {
    RenderLock lock(*this);
    if (next == GolfExportPage::Qr) {
      stopNetwork();
      qr.reset();
      if (prepareRoundQr())
        page = next;
      else {
        hasRoundQr = false;
        startNetwork();
      }
    } else if (page == GolfExportPage::Qr) {
      startNetwork();
    } else {
      page = next;
      prepareWifiQr();
    }
  }
  requestUpdate();
}

void GolfRoundExportActivity::loop() {
  golfui::FooterInput input(mappedInput, footerLabels());
  if (input.wasReleased(golfui::FooterAction::Back)) {
    finish();
    return;
  }
  int delta = golfui::pagingSwipeDelta(mappedInput);
  if (!delta) delta = input.releasedFrontNavigationDelta();
  if (delta && !errorMessage)
    changePage(golfExportPageAfterSwipe(page, delta, hasRoundQr));
  else if (input.wasReleased(golfui::FooterAction::Confirm)) {
    if (errorMessage) {
      finish();
      return;
    }
    if (page != GolfExportPage::Qr)
      changePage(page == GolfExportPage::Report ? GolfExportPage::Join : GolfExportPage::Report);
  }
  if (!server.running()) return;
  const uint32_t now = millis();
  // Each poll does at most one nonblocking read/write or one bounded block.
  for (uint8_t i = 0; i < 4; ++i) server.poll(now);
  if (now - server.lastActivity() >= IDLE_TIMEOUT_MS) {
    stopNetwork();
    {
      RenderLock lock(*this);
      errorMessage = tr(STR_GOLF_EXPORT_TIMEOUT);
    }
    requestUpdate();
    return;
  }
  if (now - lastStatusCheck < 500) return;
  lastStatusCheck = now;
  const uint8_t stations = WiFi.softAPgetStationNum();
  const char* status = server.downloadsServed() ? tr(STR_GOLF_EXPORT_SERVED)
                       : server.reportsOpened() ? tr(STR_GOLF_EXPORT_OPENED)
                       : stations               ? tr(STR_GOLF_EXPORT_CONNECTED)
                                                : tr(STR_GOLF_EXPORT_READY);
  if (stations != stationCount || status != connectionMessage) {
    {
      RenderLock lock(*this);
      if (stations > stationCount && page != GolfExportPage::Report) {
        page = GolfExportPage::Report;
        prepareWifiQr();
      }
      stationCount = stations;
      connectionMessage = status;
    }
    requestUpdate();
  }
}

void GolfRoundExportActivity::screenTrampoline(UiScreen& screen, void* user) {
  static_cast<GolfRoundExportActivity*>(user)->buildScreen(screen);
}

void GolfRoundExportActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);
  auto style = screen.theme().smallText;
  style.align = fui::TextAlign::Center;
  const int16_t line = screen.target().lineHeight(style.font);
  if (errorMessage) {
    screen.centeredText(errorMessage);
    return;
  }
  if (page == GolfExportPage::Qr) {
    screen.target().text(screen.takeTop(line * 2), data.round.courseName, style);
    screen.target().text(screen.takeTop(line * 2), roundDate, style);
    screen.target().text(screen.takeBottom(line * 2), tr(STR_GOLF_WIFI_EXPORT_HINT), style);
    drawQr(screen);
    return;
  }
  screen.target().text(screen.takeTop(line * 2),
                       page == GolfExportPage::Report ? tr(STR_GOLF_EXPORT_OPEN) : tr(STR_GOLF_EXPORT_JOIN), style);
  const auto statusRect = screen.takeBottom(line * 2);
  screen.target().text(statusRect, connectionMessage, style);
  if (!data.detailed) screen.target().text(screen.takeBottom(line * 2), tr(STR_GOLF_EXPORT_SUMMARY_NOTE), style);
  screen.target().text(screen.takeBottom(line * 2), page == GolfExportPage::Report ? url : passwordLine, style);
  screen.target().text(screen.takeBottom(line * 2),
                       page == GolfExportPage::Report ? tr(STR_GOLF_EXPORT_SCAN_OPEN) : ssid, style);
  drawQr(screen);
}

// Keep QR drawing temporaries out of the text-layout frame on the C3.
__attribute__((noinline)) void GolfRoundExportActivity::drawQr(UiScreen& screen) {
  const auto body = screen.body();
  const uint8_t size = qr ? qr->code.size : 0;
  const int16_t pixels = golfui::minValue(body.width, body.height) / (size + 8);
  if (!qrReady || pixels < 1) {
    screen.centeredText(qrReady ? tr(STR_GOLF_EXPORT_TOO_SMALL) : tr(STR_GOLF_EXPORT_QR_ERROR));
    return;
  }
  const int16_t width = (size + 8) * pixels;
  const int16_t x = body.x + (body.width - width) / 2;
  const int16_t y = body.y + (body.height - width) / 2;
  screen.target().fill(fui::Rect{x, y, width, width}, fui::Paint::solid(fui::Color::White));
  const auto& code = qr->code;
  for (uint8_t row = 0; row < size; ++row)
    for (uint8_t col = 0; col < size; ++col) {
      if (golfqr::module(code, col, row))
        screen.target().fill(fui::Rect{static_cast<int16_t>(x + (col + 4) * pixels),
                                       static_cast<int16_t>(y + (row + 4) * pixels), pixels, pixels},
                             fui::Paint::solid(fui::Color::Black));
    }
}

void GolfRoundExportActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, UITheme::getInstance().getMetrics().topPadding);
  golfui::drawHeader(
      renderer, chrome.header, page == GolfExportPage::Qr ? tr(STR_GOLF_SCAN_TO_SEND) : tr(STR_GOLF_EXPORT_SEND),
      data.detailed && data.playerSlot < GolfRound::MAX_PLAYERS ? data.round.players[data.playerSlot].name
                                                                : data.summary.playerName);
  renderUi();
  golfui::drawFooter(renderer, mappedInput, footerLabels());
  renderer.displayBuffer(HalDisplay::FULL_REFRESH);
}

#endif
