# §49.7 scanned report parity

Implemented the owner feedback locally, including the contract and the confirmed
multi-player text policy. The agent TXT and CSV download links now appear above
the report. Share offers `scorecard-round.txt` first, then CSV; a platform that
only accepts one file receives TXT. Clipboard fallback remains available.

## Full export content

`site/r/index.html` uses the device's English export labels and dictionary,
synchronized by `scripts/sync_golf_report_labels.py` from `GolfExportStrings.cpp`
and `english.yaml`. Each player has the complete metadata, summary metrics,
front/back gross, long/short game, penalty/hazard/OB counts, one-/three-putts,
fairway/GIR counts and percentages, and worst holes. The expanded per-hole table
includes par, SI, yards, In/Out 100, putts, gross, FW, GIR and marks. Expandable
hole details also expose every device HTML field without horizontal scrolling.

The TXT follows `GolfRoundExport`'s exact layout: title, metadata, dictionary,
summary, front/back, worst holes and hole-by-hole sections. One-player TXT has no
extra header. Multiple players produce complete reports in original slot order,
with `=== Player N of M: name ===` separators as confirmed by the coordinator.
The only per-report content difference is that penalty event lines list hazard
and OB counts, since original event order and counter provenance are not encoded.

## Payload format 2

`src/golf/GolfQrPayload.cpp:50` builds the distinct tee table using two four-byte
local arrays. Each player's metadata references that table; yardages are packed
once per distinct tee at 10 bits per hole. Header flag bit 5 indicates yards.
The encoder retries in the same fixed scratch without yardages if necessary,
then retains the existing Wi-Fi fallback if the remaining payload cannot fit.
The decoder continues to read format 1; a pinned synthetic v1 link is tested.
Missing distances have no numeric value: the page shows `—`, and TXT uses the
same `Unavailable` representation as the device exporter for zero yardages.

No new firmware heap allocation or framebuffer was introduced. Existing QR
buffer lifetimes and checked allocations are unchanged. The new bit writer and
tee references use bounded local state, and the two-pass fallback reuses caller
storage. Format and the event-line exception are documented in
`docs/golf/qr-export-format.md`.

## Actual synthetic sizes

All fixtures are generated in memory and contain invented course/player data,
UTF-8 names, SI, penalties, three fairway states and escaped counters.

| Players / distinct tees | Holes | Binary bytes | Full URL bytes | QR version | Yards |
| --- | --- | --- | --- | --- | --- |
| 1 / 1 | 9 | 114 | 195 | 10 | retained |
| 1 / 1 | 18 | 170 | 270 | 12 | retained |
| 4 / 4 | 9 | 286 | 425 | 16 | retained |
| 4 / 4 | 18 | 457 | 653 | 20 | retained |
| 4 / 1 | 18 | 375 | 543 | 18 | retained |
| 4 / 4, maximum names | 18 | 467 | 666 | 20 | dropped to fit |

## Verification

- Full CTest: 606 registered, **605 passed, one existing catalog-data skip**,
  no failures, with the specified macOS `CPLUS_INCLUDE_PATH`.
- Node page tests run the actual inline decoder and formatter. They compare all
  raw fields and GolfStats aggregates and verify **byte-for-byte C++ Text parity**
  for every player, normalizing only the documented per-hole event lines. Cases
  include nine/eighteen holes, one/four players, distinct/shared tees, 0/1023-yard
  endpoints, maximum-name yardage fallback, missing metadata/provenance, malformed
  data, and the pinned format-1 link. The label parity test passes.
- Browser integration: 390px light/dark, full report fields, primary TXT + CSV,
  one-file TXT compatibility, downloading actual TXT bytes, clipboard fallback,
  offline reload and empty/invalid fragments; no JS errors or round-bearing
  requests. A separate upgrade test starts with the real format-1 service worker,
  caches an old page, then installs version 2 and verifies automatic report reload
  with the original scanned fragment preserved. Screenshots and logs are under
  `/tmp/golf-qr-artifacts/`.
- Builds succeeded with installed `~/.platformio` and the binaries were copied
  immediately after each build to `/tmp/golf-qr-artifacts/<env>/`:

| Target | Static RAM | Flash |
| --- | --- | --- |
| golf-x4pro | 90,812 bytes | 5,572,774 bytes |
| golf | 57,380 bytes | 5,687,467 bytes |

- `./bin/clang-format-fix -g`, label synchronization check and `git diff --check`
  pass. No push, flash, Pages enablement, or gh-pages modification was performed.

Physical iPhone Share-sheet behavior and device scanning remain hardware checks.
After the owner publishes the page, scan both formats and verify TXT opens in the
chosen agent app, CSV remains available, and a four-tee round retains distances.
Use a maximum-name round to verify missing-yardage display and ordinary Wi-Fi
fallback for a payload that still cannot fit after dropping yards.
