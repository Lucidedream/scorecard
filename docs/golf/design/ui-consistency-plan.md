# Scorecard UI consistency redesign

[Try the interactive preview](ui-consistency.html)

Design proposal for the 2.0.0 Golf branch (primarily X4 Pro, preserving button-only X4). **Scoring** (`GolfScoringActivity`) and **New round** (`GolfPlayerSetupActivity`) are kept as-is.

## Design rules across every screen

1. **One menu grammar.** Action hubs use the same 2×2 icon tiles (`golfui::drawTile`) and bottom icon buttons (`screen.button`) established by `GolfHomeActivity` and `GolfRoundMenuActivity`. No plain `>` text lists for action menus.
2. **Consistent button icons & active states.** Every primary/destructive action button carries a 24 px icon from existing `golfTileIcons.h` / `listIcons.h` (zero new assets). Active toggle segments (like course sort) use **solid black fill**—matching New Round’s player count—instead of highlighting both sides with a 2 px underline.
3. **One stat-table alignment.** Every metrics screen (`GolfStatisticsActivity`, `GolfCareerStatsActivity`, `GolfTrendsActivity`, `GolfRoundSummaryActivity`) uses **left-aligned labels** and **right-aligned bold values** (and optional right-most percentages).
4. **One gesture contract on X4 Pro.**
   - Every tabbed or paged view supports **horizontal swipe** (left = next, right = previous, ignoring left-edge Back).
   - **Left-edge swipe** is Back everywhere except Scoring. No screen closes on an accidental body tap (`GolfStatisticsActivity` removes body-tap-to-close).
   - Every non-obvious tap target shows a subtle `›` chevron.
5. **No wasted intermediate screens.** Solo golfers skip the 1-row `GolfPlayerSelectActivity` list; multiplayer keeps player selection without extra taps.

## Screen-by-screen changes

### 1. Archived Round Menu (`src/activities/golf/GolfHistoryRoundMenuActivity.{h,cpp}`)
- **Current (`:41–47, 152–188`):** 6-row text list with literal `">"` values; row 0 says `"Scorecard"` (`STR_GOLF_APP_TITLE`) instead of `"View card"`; bottom two-line info band.
- **Proposed:** Reuse `golfui::roundMenuCell` (exact layout of `GolfRoundMenuActivity.cpp:219–249`):
  - Header: course name + score/to-par status (existing).
  - Top context line: `P1 Noah · 18 holes · Blue tees` (or error notice when delete/export fails).
  - 2×2 tiles: **View card** (`icon_table_32`, `STR_GOLF_VIEW_CARD`), **Hole by hole** (`icon_list_32`), **Statistics** (`icon_chart_column_32`), **Send to phone** (`icon_smartphone_32`).
  - Bottom action buttons: **Edit round** (`icon_scroll_text_24`) and **Delete round / Remove player** (`icon_trash_2_24`), using `smallText` in portrait when icon + label needs breathing room.
  - Button-only X4 keeps its existing 6-row list.

### 2. Edit-mode Round Menu & Round Summary buttons
- **`src/activities/golf/GolfRoundMenuActivity.cpp:240–241`:** Add `icon_circle_check_24` to `SAVE_CHANGES` and `icon_circle_x_24` to `DISCARD_CHANGES` so Edit mode matches Live mode (`FINISH`/`ABANDON`).
- **`src/activities/golf/GolfRoundSummaryActivity.cpp:80–86`:** Style the bottom **Send to phone** button with `icon_smartphone_24`, bold text, and horizontal inset matching `GolfRoundMenuActivity`.

### 3. History entry & Round cards
- **`src/activities/golf/GolfPlayerSelectActivity.cpp:85–116`:** When `rowCount == 1` (solo golfer), immediately open `GolfHistoryChoiceActivity` for that single player and close the picker on return (`finish()`), saving a tap on every History visit. When `rowCount > 1`, keep the player picker as-is.
- **`src/activities/golf/GolfHistoryActivity.cpp:164–200`:** On touch boards (or all boards via `drawCourseCard`), render each archived round as a card matching Course Picker: course name + date on the left, large 7-segment score + to-par (`-1`, `E`, `+4`) on the right, using existing `golfui::drawCourseCard` and `golfui::syncWindowedNav`.

### 4. Stat-table alignment & wrapped messages
- **`src/activities/golf/GolfTrendsActivity.cpp:250–261` & `GolfRoundSummaryActivity.cpp:121–132`:** Left-align column 0 (labels) and right-align numeric/percentage columns (instead of centering every column in `fui::table`), matching `GolfStatisticsActivity` and `GolfCareerStatsActivity`.
- **`src/activities/golf/GolfMessageActivity.cpp:37`:** Switch single-line `UITheme::drawCenteredText` to `UITheme::drawCenteredWrappedText(..., maxLines = 4)` so long strings (`STR_GOLF_EDIT_BLOCKED`, `STR_GOLF_EDIT_PENDING`) never clip.

### 5. Scorecard layout, gestures, sort toggle & tap cues
- **`src/activities/golf/GolfCardActivity.cpp:96–240`:**
  - **Portrait (`width < height`):** Switch from the cramped 12-column horizontal box grid to a **vertical 9-hole table** (`Hole | Par | Player(s)`) with clean horizontal rules, `OUT`/`IN` subtotal row, and inverted `TOT` summary bar, plus a solid-fill `Front 9 | Back 9` toggle matching New Round / Course List.
  - **Landscape (`width >= height`):** Keep the classic horizontal 9-hole table where 800 px gives ample width.
  - **Swipe paging:** Add `golfui::pagingSwipeDelta(mappedInput)` to `GolfCardActivity` and `GolfCourseTeeInfoActivity` so swiping left/right switches nines while preserving left-edge Back.
- **`src/activities/golf/GolfStatisticsActivity.cpp:36–41`:** Remove `input.tapIn(chrome.body)` dismissal so touching the screen while reading stats does not accidentally exit.
- **`src/activities/golf/GolfCourseMapBrowserActivity.cpp:134–166`:** Draw `icon_chevron_right_24` at the right edge of the hole band on touch devices to signal that tapping it opens **Tee info**.
- **`src/activities/golf/GolfCoursePickerActivity.cpp:399–416`:** Fill only the active sort segment (`By rating` or `By name`) in solid black instead of filling both halves black when row 0 is selected.

## Resource & memory impact

- **Zero new heap allocations** or persistent settings; reuses existing `golfui::drawTile`, `golfui::drawCourseCard`, `golfui::roundMenuCell`, `golfui::pagingSwipeDelta`, and icons already compiled into `golfTileIcons.h` / `listIcons.h`.
- **No cache or round-file format changes.**
- **Zero changes** to `GolfScoringActivity` or `GolfPlayerSetupActivity`.

## Implementation sequence

1. **Menus & icons:** Redesign `GolfHistoryRoundMenuActivity` touch view with `roundMenuCell`, add edit-mode icons in `GolfRoundMenuActivity`, and style `GolfRoundSummaryActivity` Send button.
2. **History flow & cards:** Add solo auto-advance in `GolfPlayerSelectActivity` and card rendering in `GolfHistoryActivity`.
3. **Stat tables & messages:** Left-align labels / right-align values in `GolfTrendsActivity` and `GolfRoundSummaryActivity`; wrap text in `GolfMessageActivity`.
4. **Gestures & picker polish:** Add swipe tab paging to `GolfCardActivity` and `GolfCourseTeeInfoActivity`, remove body-tap dismiss in `GolfStatisticsActivity`, add `›` cue in `GolfCourseMapBrowserActivity`, and fix sort pill fill in `GolfCoursePickerActivity`.
5. **Verification & handoff:** Extend host layout/policy tests, update `docs/golf/CONTRACTS-V2.md` and `docs/golf/DEVICE-TEST-PLAN.md`, run `./bin/clang-format-fix -g`, complete the four `firmware-handoff` reviews, and build `golf-x4pro` and `golf`.

## Acceptance checks

- Verify Archived Round Menu opens all 6 actions and confirms Delete / Remove player in portrait and landscape; Edit-mode Round Menu shows Save/Discard icons.
- Verify solo History opens straight into Trends / Stats / Rounds, and Back returns to Golf Home (no bounce back into the 1-row picker); with 2+ players, the picker still appears.
- Verify horizontal swipe switches tabs on Scorecard and Tee Info without firing on a left-edge Back swipe.
- Verify tapping the body of Statistics does not close it; tapping the Map Browser hole band opens Tee Info.
- Verify Sort toggle fills only the active choice, Trends/Summary labels are left-aligned, and long error messages wrap cleanly in `GolfMessageActivity`.
