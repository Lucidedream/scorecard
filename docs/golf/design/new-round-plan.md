# New round on one page

[Try the interactive preview](new-round.html) · [See the four-player layout](new-round.png)

Design proposal for the 2.0.0 Golf branch, primarily X4 Pro. The preview uses Sanyang’s actual course fixture and two fictional edge cases. It simulates touch in a browser. The battery reading, fonts and keyboard are illustrative.

## Why change this flow

- The course list, catalog and course details all call the same function. See `src/activities/golf/GolfSetupActivity.cpp:97–104`, `GolfCoursePickerActivity.cpp:445–453`, `GolfCourseInfoActivity.cpp:158–164` and `GolfNavigation.cpp:111–116` in the same directory.
- Today a golfer has to continue past the nine picker, confirm a count and review the roster. See `src/activities/golf/GolfNineSelectActivity.cpp:71–105` and `GolfPlayerSetupActivity.cpp:83–115,343–354`.
- Assigning one tee to the whole group would hide an existing feature. The save path resolves tees and composes yards separately for each player in `src/activities/golf/GolfPlayerSetupActivity.cpp:408–476`. The count helper resets all tees in `src/activities/golf/GolfPlayerSetupPolicy.h:23–33`. A nonempty tee enables a player in `src/golf/GolfRound.h:75–89`.

## Interaction design

**Course → New round → Hole 1.** A solo golfer accepting the defaults taps Start round once after choosing the course. Four golfers using the default tee tap 4 and Start round. No extra review page.

1. Keep the golf header with course name and battery. Show hole count and total par directly below. Use the existing header, safe margins and theme typography from `src/activities/golf/GolfUiLayout.cpp:142–181`.
2. Place Front 9 and Back 9 side by side. Show the selected name and par. Tap either to open a small choice list over setup. Mark the opposite nine “Swap”. Choosing it exchanges both slots. Choosing another changes only the tapped slot. Recalculate total par and each tee distance immediately. A single-nine course gets one fixed tile, nine holes and no Back 9 control. See `src/golf/GolfNinePicker.h:18–33` and `src/golf/CourseOrder.cpp:104–119`.
3. Show four numbered count buttons with the current count filled black. Start at one. The roster updates in place. Each row has two targets, the name and the tee. Tapping a name opens the existing keyboard. Tapping a tee shows up to six course tees with distances for the chosen nines. Use Blue, then White, then the first available tee per `src/golf/CourseOrder.cpp:89–98`. Hide missing distances and omit the chevron for a fixed tee. Use text for tee colors.
4. Keep the full-width black Start round button anchored at the bottom, following the action style at `src/activities/golf/GolfPlayerSetupActivity.cpp:223–250`. Never start on a count or tee tap. Back cancels an open choice and restores focus. Back from setup returns to the originating picker with its selection restored. A load failure offers Back. A failed save keeps the draft available for retry.

## Implementation sequence

1. **Draft and tests.** Replace the count-reset logic with a fixed four-slot tee index cache. Keep inactive draft tees empty, retain names in existing slots and restore remembered tee indices when players rejoin this setup. Clear the cache on a new course. Reuse the existing course and draft in `src/activities/golf/GolfPlayerSetupActivity.h:26–40`. No second course, round, framebuffer, new heap buffer or SD write on edits. Use existing bounded helpers for tee resolution, name validation and UTF-8 truncation.
2. **Routing.** Send all courses through the player setup activity with the default nine selection. Replace Count and Players phases with one setup view and temporary choice states. Retain the existing keyboard callback, validation, composition, save and scoring transition. Retire the old nine activity and routes after checking all references. Keep stored round formats unchanged.
3. **Rendering and input.** Use UITheme, existing golf chrome and bounded safe-area geometry. Draw the choice panel in the same frame, register only its active targets and invalidate old routing when closing. Use a single update per change. Reuse translated labels and add missing keys via translation YAML. Reserve tee width first, then omit optional yardage and ellipsize names if needed. For short landscape screens put nines and count on the left and roster on the right above Start. Respect bezel and footer insets.
4. **Buttons.** Use mapped previous/next and Confirm as in `src/activities/golf/GolfUiListActivity.cpp:22–54`. Move through editable nines, count, name and tee for each enabled golfer, then Start. Skip fixed fields. Confirm on count enters inline selection, arrows adjust, Confirm accepts and Back restores. Distinguish focus with an outline and selected values with fill. Keep Back, Select, Up and Down hints on button devices. Use the usual Back gesture on touch.
5. **Documentation and verification.** Update `docs/golf/CONTRACTS-V2.md:2875–2918` and the device checklist with the new path. Extend golf_layout, golf_nine_picker, golf_course_order and golf_round_players tests. Run the repository formatting wrapper and build the final Golf X4 Pro target once with `pio run -e golf-x4pro`.

## Acceptance checks

- Verify all three entry points, Back restoration, no save before Start, and no scoring on failed save. Retry should open hole 1 with the selected front nine.
- Test one through four nines, swap and replacement, one through four players, one through six tees, missing distances, long names, translated text and all orientations. Verify all four rows and Start fit without scrolling and hit targets do not overlap.
- On Sanyang choose four, give Player 2 White, reduce to one, then return to four. Expect White restored, 5,953 yd against Blue’s 6,466 yd. Start with one and verify the other three are excluded. Swap In and Out and check Blue hole 1 changes from 325 to 400 yd.
- On hardware check touch and mapped buttons, rapid taps, keyboard cancel, SD failure and retry, ghosting and free heap across repeated setup exits. The browser preview cannot validate these.
