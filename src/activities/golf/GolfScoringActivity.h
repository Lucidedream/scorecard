#pragma once

#include "GolfReviewFormat.h"
#include "GolfUiLayout.h"
#include "activities/Activity.h"
#include "components/UiAppHost.h"
#include "golf/GolfConfirm.h"
#include "golf/GolfPenalty.h"
#include "golf/GolfRoundStore.h"
#include "golf/GolfRules.h"

class GolfScoringActivity final : public Activity, protected UiAppHost {
 public:
  GolfScoringActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, GolfRoundStore& session)
      : Activity("GolfScoring", renderer, mappedInput), UiAppHost(renderer), session(session) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;

 private:
  GolfRoundStore& session;
  GolfField focusedField = GolfField::Putts;
  const char* carryNotice = nullptr;
  bool saveFailed = false;
  bool archiveFailed = false;
  bool finishPromptShown = false;
  uint8_t paintCount = 0;
  uint32_t lastChangeAt = 0;
  uint32_t lastRepeatAt = 0;
  // Reused by the render task; keeping these in the heap-owned activity avoids
  // a 165-byte automatic status-bar buffer set on every paint.
  mutable char statusTitle[128]{};
  mutable char statusPlayerLabel[GOLF_PLAYER_LABEL_CAPACITY]{};
  mutable char statusTime[9]{};

  // Session-only prompt history and deferred hole/player destination.
  uint8_t fairwayPrompted[3]{};
  uint8_t fairwayPromptPlayers = 0;
  uint8_t pendingHole = 0;
  uint8_t pendingPlayer = 0;
  bool finishAfterChange = false;
  bool requestHoleChange(uint8_t hole, uint8_t player);
  void completeHoleChange();
  void handleFairwayPromptInput();
  void answerFairwayPrompt(uint8_t player, bool missed);
  void drawFairwayPrompt(freeink::ui::Rect safe) const;
  golfui::FooterLabels fairwayPromptFooter() const;

  // Mark picker (CONTRACTS-V2 §12, §31.2, §33.2). While pickerOpen the scoring
  // screen still renders in full and the sheet draws over it. pickerRow is the
  // highlighted row: 0 = Hazard, 1 = OB, 2 = the field-dependent third row --
  // Fairway hit on the score-zone field of a par 4/5 or a par-free course,
  // Greenside bunker on the Inside 100 field. The two never coexist.
  bool pickerOpen = false;
  uint8_t pickerRow = 0;
  bool pickerHoleFull = false;
  uint8_t nineStripPage = 0;

  static constexpr uint8_t PICKER_ROW_THIRD = 2;

  // The Mark sheet opens on every field except Putts (§31.2).
  bool markSheetOpensOnFocusedField() const;
  // The Fairway hit row shows on the score-zone field for a par 4/5, or on
  // every score-zone hole when the course has no usable par data (§31.2).
  bool fairwayRowAvailable() const;
  // The Greenside bunker row shows on the Inside 100 field for any hole (§33.2).
  bool bunkerRowAvailable() const;
  // Which datum the sheet's third row carries when one is present. Fairway and
  // bunker are mutually exclusive by focused field, so this is only meaningful
  // while pickerRowCount() == 3.
  bool pickerThirdRowIsBunker() const;
  uint8_t pickerRowCount() const;
  GolfPenaltyKind pickerKindForRow() const;
  void toggleFairwayHit();
  void toggleGreensideBunker();

  // Seeds the current player's current hole to its par preview if unentered.
  // Mutation paths call this inside their RenderLock before changing the same
  // explicit GolfPlayerScore.
  bool ensureHoleSeeded();

  void mutateCounter(bool increment);
  void removeOrDecrement();
  void handleConfirm();
  void commitAndAdvance();
  void changeTurn(bool forward);
  void resetTurnState();
  void markDirtyForIdle();
  void openCourseMap();
  void openRoundMenu();
  void offerFinishRound();
  bool flushDirty();
  bool rejectArchivedMutation();

  // True while Power is the field-cycle button; false leaves that role on
  // Confirm and moves the picker to a Confirm long-press (§12.6).
  bool powerCyclesField() const;
  golfui::FooterLabels footerLabels() const;

  void openPenaltyPicker(GolfField field);
  void closePenaltyPicker();
  void handlePickerInput();
  void applyPickerSelection();
  void applyPenaltyPick();

  golfui::ScoringLayout scoringLayout() const;
  void handleScoringTouch(int x, int y, bool held);
  bool handleNavigationSwipe();
  void stepHole(int delta);
  void jumpToHole(uint8_t hole);

  // Writes the space-separated marker sequence for a hole ("H OB"), in event
  // order, trimming trailing markers to a "+N" tail when the run exceeds
  // maxWidth. fieldFilter < 0 takes every field; otherwise only that GolfField's
  // markers. Returns the pixel width of the text written.
  int formatHoleMarkers(const GolfPlayerScore& score, uint8_t hole, int fieldFilter, int maxWidth, char* out,
                        size_t size) const;

  void drawStatusBar(const golfui::ScoringLayout& layout) const;
  void drawHoleBand(const golfui::ScoringLayout& layout) const;
  void drawCounters(const golfui::ScoringLayout& layout) const;
  void drawPenaltyBand(const golfui::ScoringLayout& layout) const;
  void drawTotals(const golfui::ScoringLayout& layout) const;
  void drawNineStrip(const golfui::ScoringLayout& layout) const;
  void drawHoleCells(freeink::ui::Rect rect, uint8_t firstHole) const;
  void drawFooter() const;
  void drawPenaltyPicker(freeink::ui::Rect safe) const;
};
