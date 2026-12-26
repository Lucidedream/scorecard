#include "GolfCoursePickerActivity.h"

#include "GolfListNav.h"
#if defined(CROSSPOINT_GOLF)
#include <Arduino.h>
#include <FreeInkUIIcon.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstdio>

#include "GolfCourseInfoActivity.h"
#include "GolfCourseMapListActivity.h"
#include "GolfTiles.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "components/icons/golfTileIcons.h"

namespace fui = freeink::ui;
void GolfCoursePickerActivity::onEnter() {
  // Course and streaming buffers exceed the task stack budget; allocate once per visit.
  scratch = makeUniqueNoThrow<Scratch>();
  if (!scratch) LOG_ERR("GOLF", "OOM: catalog picker scratch");
  hasCatalog = scratch && loadCatalog();
  if (scratch) loadRecent();
  // File entries exceed the C3 stack budget; release after the single count scan.
  {
    auto ownerFiles = makeUniqueNoThrow<GolfCourseFile[]>(GOLF_MAX_COURSES);
    if (ownerFiles)
      ownerCount = CourseStore::enumerate(ownerFiles.get(), GOLF_MAX_COURSES).count;
    else
      LOG_ERR("GOLF", "OOM: picker owner count");
  }
  UiListActivity::onEnter();
  app.on(
      ACTION_USER,
      [](const fui::ActionEvent& event, void* user) {
        auto* self = static_cast<GolfCoursePickerActivity*>(user);
        RenderLock lock(*self);
        self->byRating = event.value == 0;
        self->sortRegion();
        self->enterLevel(self->level);
      },
      this);
  {
    RenderLock lock(*this);
    region = initial.region;
    byRating = initial.byRating;
    if (initial.level == Level::Search && hasCatalog) {
      loadSearch();
    } else if (initial.level == Level::Search) {
      initial.level = Level::Hub;
    } else if (initial.level == Level::Courses) {
      if (hasCatalog && region < scratch->catalog.count)
        loadRegion();
      else
        initial.level = Level::Hub;
    } else if (initial.level == Level::Regions && !hasCatalog) {
      initial.level = Level::Hub;
    } else if (initial.level == Level::Recent) {
      initial.level = Level::Hub;
      initial.selected = static_cast<uint16_t>(hubTileCount() + initial.selected);
    }
    enterLevel(initial.level == Level::MyCourses ? Level::Hub : initial.level);
    if (standalone || initial.level == Level::MyCourses) {
      nav.reset(initial.level == Level::MyCourses ? initial.parentSelected : initial.selected);
    }
  }
  if (initial.level == Level::MyCourses && mode == Mode::Browse)
    openMyCourses(initial.skipHub);
  else if (reopenInfo)
    openInfo(infoFile);
  else if (!hasCatalog && !recentCount)
    openMyCourses(true);
}
void GolfCoursePickerActivity::onExit() {
  indexFile.close();
  searchKeys.reset();
  scratch.reset();
  GolfUiListActivity::onExit();
}
bool GolfCoursePickerActivity::loadCatalog() {
  HalFile file;
  if (!Storage.exists("/golf/catalog/regions.txt") ||
      !Storage.openFileForRead("GOLF", "/golf/catalog/regions.txt", file))
    return false;
  while (file.available()) {
    int size = file.read(scratch->chunk, sizeof(scratch->chunk));
    if (size <= 0) return false;
    scratch->catalog.feed(scratch->chunk, size);
  }
  if (!scratch->catalog.finish() || !Storage.openFileForRead("GOLF", "/golf/catalog/index.dat", indexFile))
    return false;
  if (indexFile.size() != static_cast<size_t>(scratch->catalog.courseCount) * GOLF_CATALOG_RECORD_SIZE) {
    LOG_ERR("GOLF", "Catalog index has wrong record length/count");
    indexFile.close();
    return false;
  }
  mapCount = 0;
  for (uint16_t i = 0; i < scratch->catalog.courseCount; ++i)
    if (readRecord(i, scratch->a) && scratch->a.hasMaps) ++mapCount;
  golfSortCatalogRegions(scratch->catalog.regions, scratch->catalog.count);
  return true;
}
bool GolfCoursePickerActivity::resolveRecent(const char* name, void* user) {
  auto* self = static_cast<GolfCoursePickerActivity*>(user);
  if (self->recentCount >= 5 || !CourseStore::findByName(name, self->recent[self->recentCount], self->scratch->course))
    return false;
  auto& card = self->scratch->recentCards[self->recentCount];
  card = {};
  const auto& course = self->scratch->course;
  snprintf(card.name, sizeof(card.name), "%s", course.courseName);
  uint16_t par = 0;
  for (uint8_t n = 0; n < course.nineCount && n < 2; ++n)
    for (auto p : course.nines[n].par) par += p;
  snprintf(card.detail, sizeof(card.detail), tr(STR_GOLF_CARD_DETAIL_FORMAT), course.nineCount * 9, par,
           CourseStore::hasMaps(course) ? tr(STR_GOLF_MAPS_LABEL) : tr(STR_GOLF_NO_MAPS_LABEL));
  const auto& file = self->recent[self->recentCount];
  if (file.source != GolfCourseSource::Catalog) {
    snprintf(card.figure, sizeof(card.figure), "%u", par);
    snprintf(card.unit, sizeof(card.unit), "%s", tr(STR_GOLF_PAR));
  } else if (CourseStore::loadCatalogInfo(file, self->scratch->info) && self->scratch->info.hasRating) {
    snprintf(card.figure, sizeof(card.figure), "%u.%u", self->scratch->info.rating / 10,
             self->scratch->info.rating % 10);
    snprintf(card.unit, sizeof(card.unit), tr(STR_GOLF_REVIEWS_FORMAT),
             static_cast<unsigned long>(self->scratch->info.reviews));
  } else {
    snprintf(card.figure, sizeof(card.figure), "%s", tr(STR_GOLF_EM_DASH));
  }
  ++self->recentCount;
  return true;
}
void GolfCoursePickerActivity::loadRecent() {
  // The CSV reader owns a bounded line and five names, and is released after resolution.
  auto reader = makeUniqueNoThrow<GolfRecentReader>();
  if (!reader) {
    LOG_ERR("GOLF", "OOM: Recent reader");
    return;
  }
  HalFile file;
  if (!Storage.exists("/golf/rounds/index.csv") || !Storage.openFileForRead("GOLF", "/golf/rounds/index.csv", file))
    return;
  const uint32_t started = millis();
  size_t position = file.size();
  while (position && reader->count < 5) {
    const size_t size = position < sizeof(scratch->chunk) ? position : sizeof(scratch->chunk);
    position -= size;
    if (!file.seek(position) || file.read(scratch->chunk, size) != static_cast<int>(size)) {
      LOG_ERR("GOLF", "Recent index read failed");
      recentCount = 0;
      return;
    }
    reader->feedReverse(scratch->chunk, size, resolveRecent, this);
  }
  reader->finishReverse(resolveRecent, this);
  LOG_DBG("GOLF", "Recent loaded %u courses in %lu ms", recentCount, static_cast<unsigned long>(millis() - started));
}
void GolfCoursePickerActivity::enterLevel(Level next) {
  if (level == Level::Search && next != Level::Search) searchKeys.reset();
  level = next;
  nav.reset(level == Level::Hub && recentCount ? hubTileCount() : 0);
  closeRouting();
  LOG_DBG("GOLF", "Catalog picker level %u: free heap %u", static_cast<unsigned>(level), ESP.getFreeHeap());
  requestUpdate();
}
int GolfCoursePickerActivity::listCount() const {
  if (!scratch) return 0;
  if (level == Level::Regions) return scratch->catalog.count + 1;
  if (isCourseLevel()) return recordCount + (hasSort() ? 1 : 0);
  if (level == Level::Recent) return recentCount;
  return hubTileCount() + recentCount;
}
const char* GolfCoursePickerActivity::headerTitle() const {
  if (level == Level::Regions) return tr(STR_GOLF_BY_REGION);
  if (level == Level::Recent) return tr(STR_GOLF_RECENT);
  if (level == Level::Courses) return scratch->catalog.regions[region].name;
  return mode == Mode::Play ? tr(STR_GOLF_NEW_ROUND) : tr(STR_GOLF_COURSE_MAP);
}
bool GolfCoursePickerActivity::readRecord(uint16_t ordinal, GolfCatalogRecord& record) {
  if (!indexFile || !indexFile.seek(static_cast<size_t>(ordinal) * GOLF_CATALOG_RECORD_SIZE) ||
      indexFile.read(scratch->bytes, sizeof(scratch->bytes)) != sizeof(scratch->bytes)) {
    LOG_ERR("GOLF", "Catalog index read failed at %u", ordinal);
    return false;
  }
  if (!golfParseCatalogRecord(scratch->bytes, sizeof(scratch->bytes), record)) {
    LOG_ERR("GOLF", "Skipped malformed catalog record %u", ordinal);
    return false;
  }
  if ((++recordReads & 63) == 0) delay(1);
  return true;
}
void GolfCoursePickerActivity::openSearch() {
  // Reuse the established keyboard activity; its layout and text state cannot live on the task stack.
  auto keyboard = makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_GOLF_SEARCH_COURSES),
                                                           initial.query, size_t{24}, InputType::Text);
  if (!keyboard) {
    LOG_ERR("GOLF", "OOM: catalog search keyboard");
    return;
  }
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    if (result.isCancelled || !std::holds_alternative<KeyboardResult>(result.data)) return;
    const auto& text = std::get<KeyboardResult>(result.data).text;
    RenderLock lock(*this);
    if (!golfCatalogQueryHasWords(text)) {
      enterLevel(Level::Regions);
      return;
    }
    snprintf(initial.query, sizeof(initial.query), "%s", text.c_str());
    byRating = true;
    loadSearch();
    enterLevel(Level::Search);
  });
}
void GolfCoursePickerActivity::loadSearch() {
  recordCount = 0;
  searchCapped = false;
  // Bounded RAM sort keys avoid SD reads on sort; release on leaving Results.
  searchKeys = makeUniqueNoThrow<GolfCatalogSearchKey[]>(GOLF_CATALOG_MAX_REGION_COURSES);
  if (!searchKeys) LOG_ERR("GOLF", "OOM: catalog search sort keys; retaining index order");
  if (!indexFile.seek(0)) {
    LOG_ERR("GOLF", "Search index seek failed");
    return;
  }
  for (uint16_t ordinal = 0; ordinal < scratch->catalog.courseCount; ++ordinal) {
    if (indexFile.read(scratch->bytes, sizeof(scratch->bytes)) != sizeof(scratch->bytes)) {
      LOG_ERR("GOLF", "Search index read failed at %u", ordinal);
      break;
    }
    if (!golfParseCatalogRecord(scratch->bytes, sizeof(scratch->bytes), scratch->a)) {
      LOG_ERR("GOLF", "Skipped malformed search record %u", ordinal);
    } else if (golfCatalogNameMatches(scratch->a.name, initial.query)) {
      golfCatalogCollectMatch(records, searchKeys.get(), recordCount, searchCapped, ordinal, scratch->a);
    }
    if ((ordinal & 63) == 63) delay(1);
  }
  sortSearch();
}
void GolfCoursePickerActivity::sortSearch() {
  if (!searchKeys) return;
  std::sort(searchKeys.get(), searchKeys.get() + recordCount,
            [this](const auto& a, const auto& b) { return golfCatalogSearchLess(a, b, byRating); });
  for (uint16_t i = 0; i < recordCount; ++i) records[i] = searchKeys[i].ordinal();
}
void GolfCoursePickerActivity::loadRegion() {
  recordCount = 0;
  memset(ratingKeys, 255, sizeof(ratingKeys));
  const auto& r = scratch->catalog.regions[region];
  for (uint16_t i = 0; i < r.count; ++i) {
    if (!readRecord(r.firstRecord + i, scratch->a)) continue;
    if (scratch->a.region != r.index) {
      LOG_ERR("GOLF", "Catalog region mismatch at %u", r.firstRecord + i);
      continue;
    }
    records[recordCount++] = r.firstRecord + i;
    ratingKeys[i] = scratch->a.hasRating ? scratch->a.rating : 0;
  }
  sortRegion();
}
void GolfCoursePickerActivity::sortRegion() {
  if (level == Level::Search) {
    sortSearch();
    return;
  }
  const auto& r = scratch->catalog.regions[region];
  if (byRating) {
    golfSortCatalogOrdinals(records, recordCount, ratingKeys, r.firstRecord);
  } else {
    recordCount = 0;
    for (uint16_t i = 0; i < r.count; ++i)
      if (ratingKeys[i] != 255) records[recordCount++] = r.firstRecord + i;
  }
}
const char* GolfCoursePickerActivity::hubLabel(int index) const {
  return index == 0 ? tr(STR_GOLF_MY_COURSES) : tr(STR_GOLF_BY_REGION);
}
golfui::FooterLabels GolfCoursePickerActivity::golfFooterLabels() const {
  const bool card =
      isHubRecent(nav.selected) || level == Level::Recent || (isCourseLevel() && recordCount && nav.selected >= (hasSort() ? 1 : 0));
  if (level == Level::Search && !recordCount) return {tr(STR_BACK), "", "", ""};
  return {tr(STR_BACK), card && mode == Mode::Play ? tr(STR_GOLF_START) : tr(STR_GOLF_OPEN),
          tr(STR_GOLF_BUTTON_PREVIOUS), tr(STR_GOLF_BUTTON_NEXT)};
}
void GolfCoursePickerActivity::navigateButtons() {
  if (listCount() <= 0) return;
  const int delta =
      mappedInput.wasReleased(MappedInputManager::Button::Left)    ? (mappedInput.isNavDirectionSwapped() ? 1 : -1)
      : mappedInput.wasReleased(MappedInputManager::Button::Right) ? (mappedInput.isNavDirectionSwapped() ? -1 : 1)
                                                                   : 0;
  if (delta) {
    moveSelectionTo((nav.selected + listCount() + delta) % listCount());
    return;
  }
  UiListActivity::navigateButtons();
}
bool GolfCoursePickerActivity::handleCustomInput() {
  if (level != Level::Regions) return false;
  const auto swipe = mappedInput.wasSwipe();
  if (mappedInput.wasBackGesture()) return false;
  const int delta = swipe == MappedInputManager::SwipeDir::Left    ? 1
                    : swipe == MappedInputManager::SwipeDir::Right ? -1
                                                                   : 0;
  if (!delta) return false;
  const int pages = golfui::pageCount(listCount() - 1, regionPageSize);
  if (!pages) return false;
  moveSelectionTo(
      ((golfui::maxValue(nav.selected.load() - 1, 0) / regionPageSize + pages + delta) % pages) * regionPageSize + 1);
  return true;
}
void GolfCoursePickerActivity::fillRow(uint8_t slot, uint16_t absolute) {
  auto& row = rows[slot];
  row = {};
  row.actionValue = absolute;
  row.label = names[slot];
  names[slot][0] = details[slot][0] = figures[slot][0] = units[slot][0] = 0;
  if (level == Level::Recent) {
    if (!CourseStore::load(recent[absolute], scratch->course)) {
      row.enabled = false;
      return;
    }
    const auto& course = scratch->course;
    snprintf(names[slot], sizeof(names[slot]), "%s", course.courseName);
    uint16_t par = 0;
    for (uint8_t n = 0; n < course.nineCount && n < 2; ++n)
      for (auto p : course.nines[n].par) par += p;
    snprintf(details[slot], sizeof(details[slot]), tr(STR_GOLF_CARD_DETAIL_FORMAT), course.nineCount * 9, par,
             CourseStore::hasMaps(course) ? tr(STR_GOLF_MAPS_LABEL) : tr(STR_GOLF_NO_MAPS_LABEL));
    if (recent[absolute].source != GolfCourseSource::Catalog) {
      snprintf(figures[slot], sizeof(figures[slot]), "%u", par);
      snprintf(units[slot], sizeof(units[slot]), "%s", tr(STR_GOLF_PAR));
      return;
    }
    if (CourseStore::loadCatalogInfo(recent[absolute], scratch->info) && scratch->info.hasRating) {
      snprintf(figures[slot], sizeof(figures[slot]), "%u.%u", scratch->info.rating / 10, scratch->info.rating % 10);
      snprintf(units[slot], sizeof(units[slot]), tr(STR_GOLF_REVIEWS_FORMAT),
               static_cast<unsigned long>(scratch->info.reviews));
    } else
      snprintf(figures[slot], sizeof(figures[slot]), "%s", tr(STR_GOLF_EM_DASH));
    return;
  } else if (!readRecord(records[absolute - (hasSort() ? 1 : 0)], scratch->a)) {
    row.enabled = false;
    return;
  }
  const auto& r = scratch->a;
  snprintf(names[slot], sizeof(names[slot]), "%s", r.name);
  snprintf(details[slot], sizeof(details[slot]), tr(STR_GOLF_CARD_DETAIL_FORMAT), r.nineCount * 9, r.par,
           r.hasMaps ? tr(STR_GOLF_MAPS_LABEL) : tr(STR_GOLF_NO_MAPS_LABEL));
  if (r.hasRating) {
    snprintf(figures[slot], sizeof(figures[slot]), "%u.%u", r.rating / 10, r.rating % 10);
    snprintf(units[slot], sizeof(units[slot]), tr(STR_GOLF_REVIEWS_FORMAT), static_cast<unsigned long>(r.reviews));
  } else
    snprintf(figures[slot], sizeof(figures[slot]), "%s", tr(STR_GOLF_EM_DASH));
}
void GolfCoursePickerActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, screen.frame().safeRect(), metrics.topPadding);
  screen.setContentMargin(chrome.contentMargins);
  if (!scratch) return;
  if (nav.selected < 0 || nav.selected >= listCount()) nav.reset();
  if (level == Level::Hub) {
    const auto strip = golfui::takeTileStrip(screen, static_cast<int16_t>(metrics.verticalSpacing));
    const int tiles = hubTileCount();
    golfui::syncWindowedNav(nav, listCount(), listCount());
    for (int i = 0; i < tiles; ++i) {
      golfui::drawTile(screen, golfui::tileCell(strip, tiles, i), ACTION_ROW, i, nav.selected == i,
                       fui::bitmapFromIcon(i == 0 ? icon_flag_32 : icon_map_pin_32), hubLabel(i));
    }
    if (recentCount > 0) {
      auto heading = screen.theme().bodyText;
      heading.bold = true;
      heading.maxLines = 1;
      const int16_t headingHeight = screen.target().lineHeight(heading.font);
      const int16_t headingGap = screen.theme().spaceSm;
      const auto layout = golfui::hubRecentLayout(screen.body(), recentCount, headingHeight, headingGap);
      screen.target().text(layout.heading, tr(STR_GOLF_RECENT), heading);
      for (uint8_t i = 0; i < recentCount; ++i) {
        const int itemIndex = tiles + i;
        const auto rect = golfui::courseCard(layout.list, i, layout.rowHeight);
        const auto& card = scratch->recentCards[i];
        if (layout.compact) {
          golfui::drawCompactCourseRow(screen, rect, ACTION_ROW, itemIndex, nav.selected == itemIndex, card.name,
                                       card.detail, card.figure);
        } else {
          golfui::drawCourseCard(screen, rect, ACTION_ROW, itemIndex, nav.selected == itemIndex, card.name, card.detail,
                                 card.figure, card.unit);
        }
      }
      return;
    }
    hubDetail[0] = 0;
    if (nav.selected == 0) {
      snprintf(hubDetail, sizeof(hubDetail), tr(STR_GOLF_ON_CARD_FORMAT), ownerCount);
    } else
      snprintf(hubDetail, sizeof(hubDetail), tr(STR_GOLF_CATALOG_SUMMARY_FORMAT), scratch->catalog.courseCount,
               scratch->catalog.count, mapCount);
    golfui::drawDetail(screen, hubLabel(nav.selected), hubDetail, metrics.verticalSpacing, 5);
    return;
  }
  if (level == Level::Regions) {
    fui::ButtonProps search{};
    search.label = tr(STR_GOLF_SEARCH_COURSES);
    search.icon = fui::bitmapFromIcon(icon_search_24);
    search.text = screen.theme().bodyText;
    search.action = ACTION_ROW;
    search.value = 0;
    search.inputMask = fui::InputTouch;
    search.state = nav.selected == 0 ? fui::StateSelected : fui::StateNormal;
    screen.button(search, screen.takeTop(48));
    const auto pager = screen.takeBottom(40);
    const auto grid = screen.body();
    const uint8_t gridRows = golfui::regionRowsPerPage(grid.height);
    regionPageSize = gridRows * 2;
    const int page = golfui::maxValue(nav.selected.load() - 1, 0) / regionPageSize;
    golfui::syncWindowedNav(nav, listCount(), regionPageSize + 1);
    for (int i = 0; i < regionPageSize && page * regionPageSize + i + 1 < listCount(); ++i) {
      const int row = page * regionPageSize + i + 1;
      const auto& region = scratch->catalog.regions[row - 1];
      snprintf(figures[i], sizeof(figures[i]), "%u", region.count);
      golfui::drawRegion(screen, golfui::regionCell(grid, i, gridRows), ACTION_ROW, row, row == nav.selected,
                         region.name, region.count);
    }
    snprintf(details[0], sizeof(details[0]), "%d / %d", page + 1, golfui::pageCount(listCount() - 1, regionPageSize));
    auto style = screen.theme().smallText;
    style.align = fui::TextAlign::Center;
    const int pages = golfui::pageCount(listCount() - 1, regionPageSize);
    screen.target().text({pager.x, pager.y, pager.width, 22}, details[0], style);
    const int start = pager.x + (pager.width - pages * 16) / 2;
    for (int i = 0; i < pages; ++i) {
      const fui::Rect pip{static_cast<int16_t>(start + i * 16), static_cast<int16_t>(pager.y + 26), 8, 8};
      if (i == page)
        screen.target().fill(pip, fui::Paint::solid(fui::Color::Black), 4);
      else
        screen.target().stroke(pip, fui::Paint::solid(fui::Color::Black), 1, 4);
    }
    return;
  }
  if (level == Level::Search && !recordCount) {
    screen.target().text(screen.body(), tr(STR_GOLF_NO_COURSES_MATCH), screen.theme().bodyText);
    return;
  }
  const bool sortVisible = hasSort() && golfui::courseSortVisible(screen.body(), nav.selected, nav.top);
  if (sortVisible) {
    const auto segment = screen.takeTop(48, static_cast<int16_t>(metrics.verticalSpacing));
    for (uint8_t i = 0; i < 2; ++i) {
      const bool active = byRating == (i == 0);
      fui::ButtonProps button{};
      button.label = i ? tr(STR_GOLF_SORT_NAME_LABEL) : tr(STR_GOLF_SORT_RATING_LABEL);
      button.action = ACTION_USER;
      button.value = i;
      button.inputMask = fui::InputTouch;
      button.state = active ? fui::StateSelected : fui::StateNormal;
      const auto cell = golfui::sortSegmentCell(segment, i);
      button.text = screen.theme().bodyText;
      button.text.bold = active;
      screen.button(button, cell);
    }
    if (!mappedInput.hasTouch() && nav.selected == 0) {
      screen.target().stroke(segment, fui::Paint::solid(fui::Color::Black), 3);
    }
  }
  const auto body = screen.body();
  golfui::syncWindowedNav(nav, listCount(), golfui::courseCardsPerPage(body));
  const int first = hasSort() ? golfui::maxValue(nav.top, 1) : nav.top;
  for (int offset = 0; offset < nav.visibleRows && first + offset < listCount(); ++offset) {
    fillRow(offset, first + offset);
    golfui::drawCourseCard(screen, golfui::courseCard(body, offset), ACTION_ROW, first + offset,
                           first + offset == nav.selected, names[offset], details[offset], figures[offset],
                           units[offset], rows[offset].enabled);
  }
}
void GolfCoursePickerActivity::drawChrome() {
  const auto chrome = golfui::chromeLayout(renderer, mappedInput, UITheme::getInstance().getMetrics().topPadding);
  if (level == Level::Search) {
    snprintf(hubDetail, sizeof(hubDetail), tr(STR_GOLF_SEARCH_RESULTS_FORMAT), initial.query, recordCount,
             searchCapped ? "+" : "");
  }
  golfui::drawHeader(renderer, chrome.header, level == Level::Search ? hubDetail : headerTitle());
}
GolfPickerContext GolfCoursePickerActivity::context(uint16_t selected) const {
  auto saved = initial;
  saved.mode = mode;
  saved.level = level;
  saved.region = region;
  saved.byRating = byRating;
  saved.selected = selected;
  return saved;
}
void GolfCoursePickerActivity::openInfo(const GolfCourseFile& file) {
  golfSetSetupReturnContext(context(nav.selected));
  if (mode == Mode::Play) {
    startGolfCourse(activityManager, renderer, mappedInput, file);
    return;
  }
  auto info = makeUniqueNoThrow<GolfCourseInfoActivity>(renderer, mappedInput, file, reopenInfo ? infoRow : 0);
  if (!info) {
    LOG_ERR("GOLF", "OOM: course info activity");
    return;
  }
  reopenInfo = false;
  startActivityForResult(std::move(info), nullptr);
}
void GolfCoursePickerActivity::openMyCourses(bool finishOnReturn) {
  if (mode == Mode::Play) {
    auto saved = context(0);
    saved.level = Level::MyCourses;
    saved.parentSelected = nav.selected;
    saved.skipHub = finishOnReturn;
    golfSetSetupReturnContext(saved);
    openGolfSetup(activityManager, renderer, mappedInput);
    return;
  }
  auto list = makeUniqueNoThrow<GolfCourseMapListActivity>(renderer, mappedInput);
  if (!list) {
    LOG_ERR("GOLF", "OOM: My courses activity");
    return;
  }
  auto saved = context(initial.level == Level::MyCourses ? initial.selected : 0);
  saved.level = Level::MyCourses;
  saved.parentSelected = initial.level == Level::MyCourses ? initial.parentSelected : nav.selected.load();
  saved.skipHub = finishOnReturn;
  list->setReturnContext(saved);
  if (reopenInfo) list->restoreInfo(infoFile, infoRow);
  reopenInfo = false;
  startActivityForResult(std::move(list), [this, finishOnReturn](const ActivityResult&) {
    if (finishOnReturn) onBackButton();
  });
}
void GolfCoursePickerActivity::activateIndex(int index) {
  app.clearTapFlash();
  if (!scratch || index < 0 || index >= listCount()) return;
  if (level == Level::Regions) {
    if (!index) {
      openSearch();
      return;
    }
    {
      RenderLock lock(*this);
      region = index - 1;
      byRating = true;
      loadRegion();
      enterLevel(Level::Courses);
    }
  } else if (isCourseLevel()) {
    if (hasSort() && !index) {
      RenderLock lock(*this);
      byRating = !byRating;
      sortRegion();
      enterLevel(level);
      return;
    }
    GolfCourseFile file{};
    {
      RenderLock lock(*this);
      if (!readRecord(records[index - (hasSort() ? 1 : 0)], scratch->a)) return;
      file.source = GolfCourseSource::Catalog;
      snprintf(file.filename, sizeof(file.filename), "bg-%lu.json", static_cast<unsigned long>(scratch->a.id));
    }
    openInfo(file);
  } else if (level == Level::Recent) {
    openInfo(recent[index]);
  } else {
    if (index == 0)
      openMyCourses();
    else if (hasCatalog && index == 1) {
      RenderLock lock(*this);
      enterLevel(Level::Regions);
    } else if (index >= hubTileCount() && index - hubTileCount() < recentCount) {
      openInfo(recent[index - hubTileCount()]);
    }
  }
}
void GolfCoursePickerActivity::onBackButton() {
  if (level == Level::Hub) {
    if (mode == Mode::Play || standalone) {
      openGolfHome(activityManager, renderer, mappedInput);
      return;
    }
    finish();
    return;
  }
  RenderLock lock(*this);
  enterLevel(isCourseLevel() ? Level::Regions : Level::Hub);
}
#endif
