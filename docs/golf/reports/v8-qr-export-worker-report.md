# §49 one-scan QR export

Implemented locally on `Lucidedream/qr-export`. No push, flash, or Pages enablement.
The base link remains the contract's owner-approved GitHub Pages URL; publishing
from `site/` still requires the owner's merge-time action.

## Behavior and evidence

- `src/golf/GolfQrPayload.h:6` holds the single report URL constant.
  `GolfQrPayload.cpp` encodes the bounded binary format documented byte-for-byte
  in `docs/golf/qr-export-format.md`, without allocation or input mutation.
- `src/golf/GolfQrCode.cpp:636` chooses the smallest byte-mode ECC-M version,
  through version 20 / 666 bytes. Wi-Fi explicitly retains version 5 and its
  existing module-matrix vectors. Version information, alignment positions,
  error-correction tables and remainder-bit handling support the larger codes.
- `src/activities/golf/GolfRoundExportActivity.cpp:84` tries the round QR before
  calling the network startup function. Summary-only rows, oversized payloads,
  or failed QR allocations use Wi-Fi directly.
- `GolfRoundExportActivity.cpp:229` implements the confirmed navigation:
  QR → Join → Report, directional swipes/front arrows clamped at the ends;
  Confirm toggles Join/Report; Back leaves every page. Returning to QR stops
  the server/AP and releases the network QR buffers. Touch edge-Back swipes
  are excluded by the existing paging helper. Touch has no footer; X4 retains
  physical-button hints.
- `GolfRoundExportActivity.cpp:340` sizes modules against the actual oriented
  body with a four-module white quiet zone. `render()` uses full refresh.
- `site/r/index.html` decodes and renders locally, with system fonts,
  light/dark styling, hole tables, three-state fairway, GIR, bunker/penalty marks,
  text sharing and CSV file sharing. CSV preserves `/round.csv`'s column order;
  unencoded yards and penalty-event details are empty. Clipboard fallback also
  handles a rejected file-share attempt. Strings enter the DOM as text.
- The manifest and service worker live beside the page. Offline reload works
  after installation. No external script, analytics, or round-bearing request
  is used. Missing/invalid fragments have short plain messages.

Course-nine names come from `CourseStore::findByName` at encode time; unavailable
names are empty. Flags preserve archived/in-progress, source-recorded/repaired
provenance, original player slots and original nine indices, as confirmed by the
coordinator and recorded in §49.3.

## Measured synthetic payloads

These are actual C++ encoder outputs decoded by the page's own JS, including
UTF-8 labels, counter escapes, SI and the three fairway states.

| Players | Holes | Binary bytes | Complete URL bytes | QR version | Module pixels at 480px width |
| --- | --- | --- | --- | --- | --- |
| 1 | 9 | 101 | 178 | 9 | 7 |
| 1 | 18 | 146 | 238 | 11 | 6 |
| 4 | 9 | 239 | 362 | 14 | 5 |
| 4 | 18 | 365 | 530 | 18 | 4 |

The separate 18-hole/four-player test uses maximum-length course, nine, player
and tee names, plus all SI values: **458 binary bytes**, **654 URL bytes**,
version **20**, **4px/module** at 480px width. Actual device scaling also accounts
for bezel margins and available body height.

## C3 memory

The compiled C3 DWARF confirms `QrBuffers` is **4,527 bytes** (`0x11af`):
1,180-byte code/matrix and 3,347-byte workspace. This is one checked
`makeUniqueNoThrow` allocation held only while displaying QR/Wi-Fi pages and
released on QR/Wi-Fi transitions and activity exit. Temporary `BuildBuffers` is
**1,884 bytes** (`0x75c`), released before rendering or radio startup. These
owned buffers therefore request 6,411 bytes together during encoding, then
4,527 resident bytes; allocator overhead and existing course-loader temporaries
are additional. Stack/static alternatives were rejected because these buffers
exceed the 256-byte local-variable budget and should not occupy DRAM outside
export. No additional framebuffer is allocated.

**Runtime free-heap delta has not been measured on hardware.** The page logs
`QR heap: before=… after=… cost=…` after freeing the temporary buffer, and logs
heap after teardown. Use these to verify the actual C3 allocator cost and absence
of leaks; the numbers above are compiled allocation sizes, not a claimed live
`ESP.getFreeHeap()` measurement.

## Validation

- Full host CTest: **604 passed, 1 skipped, 0 failed (605 registered)**, with
  `CPLUS_INCLUDE_PATH=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1`.
  The existing `golf_catalog_check` requires an external catalog and skips here.
  The initial parallel run exposed existing CatalogStore tests sharing one temp
  directory; the complete serial run passed without changing those tests.
- Encoder: maximum names/size bound, capacity failure, fixed-buffer failure,
  summary-only fallback; cross-language one/four-player, nine/eighteen-hole
  fixtures verify raw fields and all GolfStats aggregates, including escaped
  counters and a non-first original player slot. JS tests cover malformed,
  truncated, trailing and unsupported data and provenance flags.
- QR: byte capacity boundaries, version selection, original Wi-Fi vectors and
  all 9,409 modules against an independent Nayuki version-20 vector.
- Browser: local Chromium/Playwright at 390px, light/dark screenshots, four-player
  tables/marks, CSV share, clipboard fallback, rejected-share fallback, offline
  service-worker reload and empty/invalid links. No JS errors or round-bearing
  network requests. This is not a physical iPhone camera scan.
- Firmware builds with installed `~/.platformio`: all succeeded:

| Target | Static RAM | Flash |
| --- | --- | --- |
| golf-x4pro | 90,812 bytes | 5,572,298 bytes |
| golf | 57,380 bytes | 5,687,027 bytes |
| default | 56,164 bytes | 5,447,575 bytes |

The builds emit an existing WebSockets dependency warning for deprecated
`NetworkClient::flush()`; the changed code emits no warning.
`./bin/clang-format-fix -g` and `git diff --check` pass.

Binaries, logs, screenshots and size outputs are under
`/tmp/golf-qr-artifacts/<env>/` and `/tmp/golf-qr-artifacts/`.
The X4 Pro output directory disappeared during the subsequent environment build;
its three binaries were recovered from SCons cache and verified byte-for-byte
against the successful build's recorded size/content signatures. See
`golf-x4pro/cache-provenance.json`; esptool also recognizes the recovered firmware
as ESP32-S3. The successful target was not rebuilt.

## Local commits

1. `4ed04300` — `docs: CONTRACTS-V2 §49 one-scan round export`
2. `d0e351e8` — `feat: compact round payload and larger QR codes (§49)`
3. `00466dbc` — `feat: report page for scanned rounds (§49.5)`
4. `feat: Send shows a one-scan QR code (§49.1)` — includes this report.

## Owner verification

After owner-approved publishing, scan one- and four-player rounds with the iPhone
camera and verify the report and Share sheet. On both devices, enter Send from
Round menu, Summary and History; verify no AP appears on the QR page, arrow/swipe
navigation starts Wi-Fi only on Join, Confirm retains its Wi-Fi behavior, and
returning to QR or leaving shuts it down. Repeat entry/exit while monitoring
`GOLFEXP` heap logs (keep free heap above 50KB), and check all four orientations
for unclipped labels/quiet zones and reliable scanning. Test an oversized round
and a summary-only History row for direct Wi-Fi fallback.
