# Task: edit a past round from History (§48)

Worktree: `/Users/noah/orca/workspaces/scorecard/edit-round`, branch
`Lucidedream/edit-round`, based on `main` (`f05cf2bf`). First:
`git submodule update --init freeink-sdk`.

Spec: **CONTRACTS-V2 §48** (appended in this worktree, uncommitted). Read first:
* §21.3 (index rebuild);
* §27 (append-only backups);
* §36 and `RoundArchive::removePlayer` (the transactional rewrite to mirror);
* §12–13 (scoring and seeding);
* §31, §33 and §46 (marks and fairway);
* §41.5 and §44 (navigation, footers).

**The biggest risk is regressing live play.** Introduce the store indirection carefully,
and make sure every existing scoring, round-store and archive test still passes unchanged.
Ask before changing any live-play behaviour or file format.

Verify:
- the §48.4 host tests (synthetic only; the repo is public), plus full `ctest` with
  `CPLUS_INCLUDE_PATH=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1`;
- builds `golf-x4pro`, `golf` and `default` with the installed `~/.platformio`. Copy the
  golf binaries to `/tmp/golf-edit-artifacts/<env>/` (switching targets wipes
  `.pio/build`);
- a check that the C3 `golf` static RAM does not grow by more than about 1 KB (the edit
  session reuses the live round's slot);
- `./bin/clang-format-fix -g` and `git diff --check`.

Commits (local; no push, no flash):
1. `docs: CONTRACTS-V2 §48 edit a past round`.
2. `feat: RoundArchive::replace with backup rotation (§48.3)`.
3. `feat: edit a past round from History (§48)`.

No assistant attribution trailers.
