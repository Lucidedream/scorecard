# On-device test plan — fixed-roster multiplayer

The fixed-memory multiplayer domain, turn traversal, rules, penalties, validation, and
statistics have host tests. Nothing that touches the SD card, panel, buttons, setup flow,
or sleep cycle does. **This plan is ordered by how much a failure would cost, not by how
the app is used.**

## Why device testing carries unusual weight here

These layers are verified by reading only. No test suite can reach them:

| Untested layer | Why it cannot be host-tested | What a bug costs |
| --- | --- | --- |
| `RoundArchive` collision loop | Needs `HalStorage` file existence checks | **A completed round silently overwritten** |
| The four persistence triggers | Needs SD + the real sleep cycle | A round lost in your pocket |
| `main.cpp` resume-on-wake | Needs a real deep-sleep wake | Wake lands on the reader, not your hole |
| All `HalStorage` paths | Needs a real card | Nothing persists at all |
| Panel legibility and refresh | Needs eyes and sunlight | Unusable on a cart |

## Clubhouse Home and major prints — X4 Pro

Start on **CrossPoint Reader Home**, not the Golf dashboard. Check portrait,
inverted portrait and both landscapes. The print and Scorecard bar are one
focused target. Tap each, including near its edges. Both open the dashboard,
which shows the crest and countdown without the full scene. Tapping the status
bar still opens the control center. The gutters must not launch an action.

With a live round, check the current hole, gross and to-par against scoring.
Tap **Resume round** and verify the same player and hole. Verify that an edit,
an archive awaiting cleanup and invalid state do not show the live shortcut;
open Scorecard to check the existing edit and recovery paths. Check no round,
no par, no books and a missing first book. Back still opens the newest
available book. No cover or Continue Reading row should appear.

Check both keys, Confirm, vertical swipes and taps through all tools, with
neither extra slot, OPDS alone and Plugins enabled. Verify focus after returning
from each tool and that no release triggers a second action. Repeat entry and exit
and check free heap and largest blocks. Spot-check the unchanged X4 Golf list
and stock Home.

In **Settings → Display → Golf artwork**, select **Rotate**. Visit reader
Home four times without rebooting. Expect four different prints and no
countdown. Try each fixed major, reboot and verify the selection persists.
Select **Automatic** and compare the dates and countdown with Clubhouse in the
same time zone. In tournament week, look for laurels and a photograph; during
the rounds expect a round label instead of a day count. With an unset clock
expect no date. Across local midnight, allow up to 30 seconds for an update.
Check portrait, inverted and both landscapes with and without an open round.
The scene may collapse to the emblem or disappear if space is tight.
Move focus and tap each tile and Resume: artwork must not change on redraw,
overlap a control or add a display refresh. The button-only
X4 still shows its SD quote. Check [sleep poster rotation](assets/README.md)
separately; the two rotations need not match.

Copy [quotes.txt](examples/quotes.txt) to `/golf/quotes.txt`. Open Scorecard
and check the quote and author above the major countdown, including with
Resume visible. Change tile focus: the quote must stay put until re-entry.
Try portrait, inverted and both landscapes, a one-line quote without an author,
and a long quote. No text should overlap controls or dates. With the file
missing or empty, the countdown still appears in Automatic with a valid clock.

## Tier 1 — data integrity. Do these first, indoors.

1. **Course loads.** Copy `docs/golf/examples/pebble-beach.json` to
   `/golf/courses/pebble-beach.json`. It should appear in the picker as *Pebble Beach*.
2. **A bad course file is skipped, not fatal.** Copy `sanyang-suzhou.json` alongside it.
   Expect Pebble Beach still listed, Sanyang absent, and a log line naming the file and
   `par must be 3 through 6`. This is a real test of the §5.1 validation path using a
   genuinely invalid fixture, and it proves one bad file cannot hide the others.
3. **New round.** Copy `docs/golf/examples/sanyang-golf-club.json` to the courses
   folder. Select Sanyang and check Out, In, par 72, one golfer and Blue (6,466 yd).
   Choose four golfers, rename the second and select White (5,953 yd). Change to one
   and back to four. The name and White tee must return. Selecting In for Front 9
   swaps the order and changes the first Blue hole from 325 to 400 yd. Start with
   three players and verify the fourth is absent. Also check the cases below.
   - Try the inline **Recent** list on the Hub (up to 5 most recent courses shown directly
     under `Recent` without tapping a Recent tile — full cards in portrait, compact rows
     in landscape for 3–5 courses), plus the catalog, My courses and course details. Back
     from a choice cancels it. Back from setup restores the prior selection. No file is
     saved before Start. A missing catalog course must show a load error and allow Back.
   - Test a single nine, three or four nines, one and six tees, missing yardages,
     long names and keyboard cancellation. Check the fixed nine and tee skip focus.
   - In portrait, inverted and both landscape orientations, check the fourth player
     and Start fit. Try touch, quick taps, remapped buttons, long presses and
     release after closing the keyboard. Hold OK over Start and lift: the round
     must not start until a separate tap. No gesture should activate two controls.
   - Simulate a save failure on a test card. Verify the draft stays editable and a
     retry opens hole 1. Check repeated setup exits for leaks and ghosting.
4. **Score a turn, sleep, wake.** Enter a few strokes for slot 2, sleep via the power
   button, and wake. You must land **on the scoring screen at the same hole and player**,
   not on home, slot 0, or the reader. This exercises the v4 cursor and trigger 3.
   - On X4 Pro check all four orientations. The nine strip ends at the bezel, with
     no scoring footer. Select a counter: Right adds, Left subtracts or undoes
     the latest marker on that field. Holding either acts once, without changing holes.
     Swipe left for next and right for previous across the hole row, counters and
     totals, including from the left edge. Keep the golfer and scores, stop at both
     ends and never open the menu. Check holes 9–10, the fairway prompt and
     switching players by tapping the name. A swipe on FW must not toggle it, a
     tap still works, and a swipe on the bottom strip only pages the strip.
   - Tap an inactive row to focus it. Test minus, plus and centre on the selected
     row. Centre on To Score Zone accepts the par preview and advances the turn.
     Hold In 100 or To Score Zone: Mark opens for that row without applying a mark
     on lift. Check Putts and FW holds do nothing. Both sheets keep their controls.
   - Tap each end of the hole row, including the yardage, to open the menu.
     Swipe from the left edge in the menu to return. Open each tile and return.
     Cancel Finish and Abandon and verify the same player and hole.
     Open Side games before entering a hole; its par preview must not change the results.
     Editing offers Tips but no Send or Side games, with Save and Discard confirmations.
     On a button-only board verify the original list and rocker scoring.
5. **Auto-sleep survives too.** Repeat, but let the idle timeout sleep it rather than
   pressing power. Both paths route through `enterDeepSleep()`; confirm both.
6. **Hard power loss.** Enter a turn, then hold power off / pull power without a clean
   sleep. On reboot you should lose at most the current player/hole counters — that is
   the accepted idle-flush window, not a reason for another slot to change.
7. **Finish a round.** Confirm `/golf/rounds/round-NNNN-pebble-beach.json` and exactly
   one `index.csv` row per enabled slot. With three players expect three rows,
   carrying slot/name snapshots and the same group filename. Open the JSON and verify
   exactly four ordered player objects, shared par/SI, and no handicap/net field.
8. **History flow, archived menu, and player/round deletion.** With one player present, opening
   History must jump straight to **Trends / Stats / Rounds** (also **Majors** on X4 Pro), and Back must return to Golf
   Home without bouncing into a 1-row picker. With two or more players present, the player
   selector lists only present players: **Remove player** removes only that player's index row
   (preserving the other players' rows and JSON) and updates the selector once that player has
   no rounds left; **Delete round** on the last remaining player deletes the final index row
   and JSON file. Check the redesigned UI screens across portrait and landscape:
   - **Majors (X4 Pro):** On a test SD card with dated rounds, open the fourth
     tile for a player with a complete 9 and an incomplete 18 during different
     major weeks. Only the 9 earns a filled seal. Complete the 18 in Edit and
     reopen Majors. Check the new date and score, switch players and check that
     the other slot's progress is unchanged. Four majors in different years
     should show Personal Grand Slam, even after 50 later ordinary rounds.
     Remove the only qualifying round for one major and expect three seals.
     Check Back and re-entry, including missing details and an unsynced clock.
     With a large archive and one-minute sleep timeout, cancel while the scan
     is running and reopen it. The device should remain awake until it finishes.
   - **Card editions (X4 Pro):** Compare the summary and archived card date
     and number with the JSON and filename. Check all orientations with four
     players: no cut-off rows, unchanged tab and Send/Recap actions. An earned
     seal names the selected slot. The live card should have no imprint.
   - **Archived round menu (X4 Pro):** six tiles (**View card**, **Hole by hole**,
     **Statistics**, **Recap**, **Side games**, **Send to phone**; 2 columns in portrait, 3 in
     landscape, all labels visible) + bottom icon buttons (**Edit round**, **Delete round** or
     **Remove player** in multiplayer). Vertical swipe must not leave a tile stuck inverted.
     On the X4 the list has the same eight actions, all on one screen.
   - **Edit round menu & Summary:** **Save changes**, **Discard changes**, and **Send to phone**
     all show icons; Trends and Summary align labels left and values right; long error messages wrap.
     After finishing a round, **Send to phone** and **Recap** share the bottom bar with both
     labels readable in portrait; on the X4 the front button labeled Recap opens it.
     Verify both navigation directions with rotation-following enabled.
   - **Recap:** left labels, bold right values, inverted section headers; portrait is one
     column and landscape two, with all rows visible. Recap offers **Side games** for
     groups and for solo rounds with all pars known, not on a solo Template round.
     With two or more players, tap each pill and swipe both ways: "Reading rounds…" shows,
     then that player's rows; tapping the active pill does nothing and nothing stays
     inverted. The X4 has no pills and uses the Previous/Next footer. With one player,
     there are no pills or Previous/Next.
     Compare best and worst hole numbers, to-par values and marked gross scores against
     View card for each player. Check penalties, tied scores and a round with no pars.
     Switch players repeatedly and check free heap and the largest block after each scan.
   - **Side games:** flat table with left names and right bold values, no boxed grid, in both
     orientations. In a group round, leave one player without a score on a finished hole and
     check that the hole still counts for skins and the others can win it. Verify a
     result such as `Won 10&8` fits in portrait, and standings carry no hole marks.
   - **Scorecard & Tee info:** Portrait Scorecard renders vertical holes 1–9 with solid-fill
     **Front 9 / Back 9** pills and inverted `TOT` bar; landscape renders the horizontal table.
     Horizontal swipe switches tabs without sticking active state or conflicting with left-edge Back.
   - **Score marks:** On a par 4, enter 2, 3, 4, 5, 6 and 7 strokes. Check double circle,
     circle, plain number, square, double square and triple square on the bottom strip,
     live and archived cards, History hole review and phone report. Compare the size
     and spacing on the strip and both cards, including a four-player round with a
     penalty tag. Check four outlines
     at 8 and above, including a two-digit score. A penalty counts once and its tag
     stays outside the mark. Check the current inverted cell, unplayed dots, unknown
     par, mixed tees, 1–4 players and both nines in all four orientations. With four
     players sharing a tee, verify long names retain distinct slot prefixes. Controls,
     counters and totals above the strip must be unchanged.
   - **Course picker, Map browser & Statistics:** Active sort option uses solid black fill;
     History shows big-figure round cards; Map browser hole band shows `›` and opens Tee info;
     tapping Statistics body does not accidentally close it.
   - Finish two more rounds and confirm sequence files remain distinct with safety suffix.

## Tier 2 — the interaction model

9. **Focus and player legibility.** At arm's length in bright light, confirm both the
   focused field and current player are unambiguous. A counter press must never require
   guessing whose score will change.
10. **Sparse-slot turn order.** Resume a legacy round with slots 0 and 2 enabled. Advance from slot 0 to slot 2
    on the same hole, then from slot 2 to slot 0 on the next hole. Slot 1 must never
    appear. At hole 18 the latter transition wraps to hole 1.
11. **One-player compatibility.** Choose one player. Leaving `Out100` must advance one
    hole exactly as before multiplayer; it must not spend an extra turn on the same hole.
12. **Score isolation.** Give two players visibly different values, then add and remove
    counters and penalties for each. Revisit both turns and verify neither operation
    changed the other player's score or markers.
13. **Unentered holes stay blank.** Advance from a zero-valued player/hole without
    touching a counter. That player/hole stays blank on the card while the next enabled
    turn is selected. A pre-seeded par commits only when values actually exist.
14. **Different tees.** Use Blue for one player and White for another on a course with
    both yardage sets. The shared par/SI must match while the displayed yardages differ.
15. **Names, selected identity, and translations.** Rename one slot, archive a round,
    and verify both selectors show the stable `Pn name` row. History and Trends must show
    only that slot's data with the same identity at the header right; neither screen may
    show tabs or switch players on Left/Right. Trends keeps *Average over N rounds* in
    the content. Switch locale and verify the name is preserved while Player/Not
    play/Blue/White/No rounds labels translate normally.
    First archive at least two complete 18-hole rounds per selected player so Trends
    displays metrics. Then archive an 18-hole round where only one player completes
    every hole: Rounds shows both players, while Trends excludes it only for the partial
    player. Edit that player's missing score and reopen Trends; it now contributes to
    every eligible metric. Missing or corrupt round detail must not contribute.
    On X4/C3, with a backed-up synthetic index containing at least 50 selected-player
    rows and some missing or corrupt round details, time repeated entries to Trends and
    record internal free heap and largest free block before, at peak scan (using
    temporary diagnostic instrumentation), and after leaving. Check for OOM, leaks,
    fragmentation, and unacceptable delays; repeat with normal detail and verify more
    than 50 KB internal free heap remains. Restore the backup after testing.
16. **Ghosting.** After ~20 presses and several player transitions, the panel should
    remain clean; the ghost-clear still promotes every 8th paint.

## Tier 3 — the ugly paths

17. Remove the SD card and open the scorecard → readable message, no hang, no crash.
18. Empty `/golf/courses/` → readable message, no hang, no fabricated course data.
19. Corrupt `state.json` by hand (break the JSON) → rejected with a log line, app usable.
20. Delete `/golf` entirely → recreated on demand.
21. **Both destructive confirmations.** Abandon and Finish must each prompt. Try
    cancelling each; nothing should change.
22. **First-group staging power cut.** With no `index.csv` or `index.csv.bak`, interrupt
    a two-player first archive after one complete row has reached `index.csv.new`. On
    restart, recovery must delete the lone stage rather than publish its syntactically
    valid partial group; retrying Finish must recreate both rows from the still-open
    round. Make the stage read-only once as a fault injection: recovery must fail and
    leave it unpublished until cleanup is possible.
23. **Delete publication cleanup cut.** Interrupt or fault-inject backup removal after a
    whole-group delete has renamed `index.csv.new` to `index.csv`. The JSON must still be
    unlinked, History must show none of the deleted rows, and the next recovery must
    remove `index.csv.bak`. Also cut power immediately after the index rename but before
    JSON unlink; retrying the delete with no matching rows must remove the remaining JSON
    rather than report a permanent failure.

## A sensible first session

Sit at home with the device and play nine imaginary holes with two players on
different tees: alternate turns, intentionally leave one player/hole blank, sleep and
wake at least twice, then finish. Repeat once to exercise sequence/collision handling.
That covers roster stability, score isolation, v4 persistence, and resume without putting
a real card at risk.

## What to report back

The refresh feel, the focus legibility, the press count, and **anything that hung**.
A hang matters more than a wrong number: numbers I can fix from a log, but a hang on a
cart means the device is dead weight for the rest of the round.
