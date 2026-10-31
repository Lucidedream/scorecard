# Synthetic QR export tests

`GolfQrFixture` constructs rounds in memory; no owner rounds or course data are used.
`roundtrip.cjs` extracts the **actual inline script** from `site/r/index.html`, decodes
C++ encoder output under Node, and compares raw fields, device Text output and every aggregate exposed
by `GolfStats` for one/four players and nine/eighteen holes. Run it through CTest.

`version20-mask1.txt` is the complete 97 × 97 matrix for 666 lowercase ASCII `a`
bytes, version 20, ECC M, byte mode, mask 1, no ECC boosting. Generated independently
with [Nayuki's C QR Code generator](https://github.com/nayuki/QR-Code-generator/tree/master/c)
using `qrcodegen_makeBytes` and `qrcodegen_encodeSegmentsAdvanced`. The matrix test
checks every module, including version information, alignment patterns, error
correction, and remainder bits. The original version-5 Wi-Fi hash vectors are also
retained in `test/golf_export`.

Optional browser integration check (requires Playwright and a local HTTP server):

```sh
python3 -m http.server 8768 --bind 127.0.0.1 --directory site
# In another terminal, with Playwright resolvable by Node:
node test/golf_qr/browser.cjs build/test/golf_qr/golf_qr_fixture http://127.0.0.1:8768/r/
```

`CHROME_PATH` may select an installed Chromium browser. The check exercises a
390px phone layout in light/dark, CSV Web Share, clipboard fallback (including a
failed file share), service-worker offline reload, and invalid/empty fragments.
Screenshots go to `QR_ARTIFACTS` (default `/tmp/golf-qr-artifacts`). It verifies
that requests stay local and never contain a fragment or query.

§49.7 adds four distinct tees, shared-tee deduplication, 10-bit yardage endpoints,
maximum-name no-yardage fallback, unknown metadata/provenance, and a pinned
synthetic format-1 link. The Text comparison normalizes only the event-line
field/order difference into hazard/OB counts; every other byte must match.
`GolfQr.LabelParity` checks the inline labels against the English device strings.
The browser check also verifies primary agent TXT + CSV sharing, TXT-only sharing
when the platform cannot share two files, and downloading the actual TXT bytes.

The browser check also runs a local upgrade server using the pinned format-1
service worker: the new worker replaces a cached old report while preserving
the scanned fragment, without sending it in requests.
