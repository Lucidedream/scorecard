#pragma once

#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfHistory.h"
#include "golf/GolfIndexMigrate.h"
#include "golf/GolfQuotes.h"
#if FREEINK_DEVICE_X4PRO
#include "GolfMajorPrint.h"
#endif

class GolfHomeActivity final : public Activity, protected UiAppHost {
 public:
  GolfHomeActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("GolfHome", renderer, mappedInput), UiAppHost(renderer) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class Destination : uint8_t { NewRound, History, CourseMap, Tips };
  static constexpr freeink::ui::ActionId ACTION_TILE = 1;
  static constexpr freeink::ui::ActionId ACTION_RESUME = 2;

  GolfPlayerNamesReader indexSummary{};
  GolfIndexMigrator recovery{};
  char chunk[128]{};
  char detailLine[96]{};
#if FREEINK_DEVICE_X4PRO
  golfart::HomeSeason season{};
  void drawSeason(UiScreen& screen, freeink::ui::Rect band, int spacing) const;
#endif
  char quoteText[GOLF_QUOTE_TEXT_CAPACITY]{};
  char quoteAuthor[GOLF_QUOTE_AUTHOR_CAPACITY]{};
  bool quotePresent = false;
  bool quoteHasAuthor = false;
  Destination destinations[4]{};
  uint8_t destinationCount = 0;
  uint8_t selected = 0;
  bool resumeFocused = false;
  bool hasOpenRound = false;
  bool showNewRound = true;
  bool stateError = false;
  bool cleanupError = false;
  bool indexLoadError = false;
  uint8_t tipsNoteCount = 0;
  bool tipsError = false;
  uint8_t courseCount = 0;
  bool courseCountError = false;

  static void screenTrampoline(UiScreen& screen, void* user);
  static void actionTrampoline(const freeink::ui::ActionEvent& event, void* user);
  void buildScreen(UiScreen& screen);
  void drawAmbient(UiScreen& screen, freeink::ui::Rect band, int spacing, bool compact) const;
  void scanIndexSummary();
  void scanCourseCount();
  void refreshDetail();
  void moveSelection(int delta);
  void activateSelected();
  void activateDestination(Destination destination);
  const char* destinationLabel(Destination destination) const;
  freeink::ui::BitmapRef destinationIcon(Destination destination) const;
  const char* headerTitle() const;
  void drawFooter() const;
};
