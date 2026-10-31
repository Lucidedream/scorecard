# Task: one-scan QR round export (§49)

Worktree: `/Users/noah/orca/workspaces/scorecard/qr-export`, branch `Lucidedream/qr-export`,
based on `Lucidedream/edit-round` (not yet on main). First:
`git submodule update --init freeink-sdk`.

Spec: **CONTRACTS-V2 §49** (appended in this worktree, uncommitted). Read
`GolfRoundExportActivity`, `GolfRoundExport`, `GolfExportServer`, `GolfQrCode`, §37/§44 (touch,
footers, paging swipes) and §46.1.

Order of work: payload encoder and format doc; QR upgrade; report page; device QR page and
flow. The Wi-Fi export must keep working exactly as it does today.

Constraints: CLAUDE.md throughout (C3 RAM; heap via `makeUniqueNoThrow`, freed on leave;
`tr()` strings). Host tests and page fixtures are synthetic only; the repo is public.
Do not enable GitHub Pages, push, or flash.

Verify: the §49.6 tests; full `ctest` with
`CPLUS_INCLUDE_PATH=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1`;
builds `golf-x4pro`, `golf`, `default` with the installed `~/.platformio`; copy the golf
binaries to `/tmp/golf-qr-artifacts/<env>/`; `./bin/clang-format-fix -g`; `git diff --check`.
Report the real encoded size for 1 and 4 players, the QR version and module pixel size at
480 px wide, and the C3 free-heap cost of the QR page.

Commits (local):
1. `docs: CONTRACTS-V2 §49 one-scan round export`.
2. `feat: compact round payload and larger QR codes (§49)`.
3. `feat: report page for scanned rounds (§49.5)`.
4. `feat: Send shows a one-scan QR code (§49.1)`.

No assistant attribution trailers. Ask rather than invent product behaviour.
