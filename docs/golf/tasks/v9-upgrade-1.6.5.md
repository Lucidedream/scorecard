# Task: upgrade the golf firmware to CrossPoint 1.6.5

Worktree: `/Users/noah/orca/workspaces/scorecard/upgrade-165`, branch
`Lucidedream/upgrade-165`, based on `Lucidedream/sleep-fix` (`5b626348`). It contains all the
unmerged golf work: Edit round, QR export, the sleep fix.

**Goal:** full upstream CrossPoint 1.6.5 reader features with the whole golf app on top.

## Do

1. `git fetch upstream --tags`, then `git merge 1.6.5` (a **merge**, not a rebase, keeping
   history and both sides). A trial merge shows 122 upstream commits and 11 conflicted paths:
   `freeink-sdk`, `lib/I18n/translations/english.yaml`, `lib/hal/HalStorage.h`,
   `src/MappedInputManager.cpp`, `src/activities/UiListActivity.cpp`,
   `src/activities/home/HomeActivity.cpp`, `src/components/themes/BaseTheme.h`,
   `src/components/themes/lyra/LyraTheme.cpp`, `src/main.cpp`, `src/util/ButtonNavigator.h`,
   `test/CMakeLists.txt`.
2. **SDK:** use 1.6.5's pin, `111fdcc7`, which contains `fad70f28`. Our sleep-fix depends on
   `SDCardManager::shutdown()`.
3. Keep both sides in every conflict. Golf must keep:
   - `Storage.prepareForDeepSleep()` on every sleep path (upstream 1.6.5 has this too:
     do not double-call or drop it);
   - the frontlight sleep hook, `GolfUiListActivity` touch footers, the §44 footerless
     policy, the QR export;
   - no OTA in golf builds (`CROSSPOINT_GOLF`), and `GOLF_SLEEP_LOG` for golf-x4pro.
   Do **not** bring in the upstream click-to-wake change unless it arrives with 1.6.5 anyway;
   if it does, keep upstream's behaviour and report it.
4. `[crosspoint] version` becomes `1.6.5`, so golf builds report `1.6.5-golf` and
   `1.6.5-golf-x4pro`.
5. **Known interactions to check, even without a conflict:**
   - 1.6.5 adds touch **header back buttons** and configurable tap/swipe gestures. Golf's
     header and left-edge Back on touch (§44) must not double-fire or draw a stray control.
     If a back button now appears on golf screens, report it rather than deciding.
   - Sleep screens and panel handling changed: check the golf sleep path, and the
     dark-background refresh removal on C3.
   - Recent Books/list and scrolling changes in `UiListActivity` affect every golf list and
     `GolfCoursePickerActivity`'s windowed rows.
   - `HomeActivity`: the golf app must still be reachable exactly as before.

## Limits

* **Flash:** report `golf` and `golf-x4pro` flash % against the 6,553,600-byte app partition,
  before and after. Stop and ask if `golf` (C3) goes over 95%.
* **RAM (C3):** report static RAM before and after. Stop and ask if it grows by more than
  8 KB.

## Verify

Full `ctest` serially (`ctest -j1`; parallel runs collide on a shared temp dir), with
`CPLUS_INCLUDE_PATH=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1`.
`GOLF_CATALOG_DIR=$HOME/golf-catalog-export ctest -R golf_catalog_check`. Node page tests
under `test/golf_qr`. Builds `golf-x4pro`, `golf`, `default`, with binaries copied to
`/tmp/golf-165-artifacts/<env>/`. `./bin/clang-format-fix -g`, `git diff --check`. Confirm no
OTA in golf builds via symbols.

Commit: the merge commit `merge: CrossPoint 1.6.5 under the golf app`, then any follow-up
fixes as separate commits. No push, no flash, no assistant trailers. List every conflict
and how it was resolved, plus the hardware checks needed. Stop and ask rather than dropping
either side.

## Added: rounds keep their date across restarts

`RoundArchive` dates a round from `time(nullptr)` (`RoundArchive.cpp:1089`), but nothing seeds
the system clock from the BM8563 at boot (no `settimeofday` anywhere), so a cold boot loses
the date even after a clock sync. In `HalClock::begin()` (or just after settings load, if that
is needed), when the RTC is available and `Rtc::now` succeeds **and**
`SETTINGS.clockHasBeenSynced` is set, call `settimeofday` with the RTC's UTC time. An unsynced
RTC must not seed the clock: it may hold a meaningless time. Keep it as a separate commit, in
pure testable pieces where possible: `fix: seed the system clock from the RTC at boot`.
