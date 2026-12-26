# Scorecard for iOS

Native SwiftUI companion & backup app for the X4 Pro Golf Scorecard firmware. Shares the exact same scoring rules, stats formulas, v6 round JSON, v2 course JSON, and Format 1/2 QR payload codec.

## Structure

- `ios/ScorecardCore/` — Pure Swift 6 package (domain models, scoring & penalty rules, stats/trends/career tallies, JSON v6/v2 codecs, QR Format 1/2 codec, Text/CSV report exporter, file-backed store).
- `ios/ScorecardApp/` — Native SwiftUI iOS 17+ Xcode project (`ScorecardApp.xcodeproj`).

## Verify core logic from CLI (no Xcode.app needed)

```bash
cd ios/ScorecardCore
swift run ScorecardCoreCheck
```

Once Xcode is installed, you can also run `swift test` or `Cmd+U` in Xcode for `ScorecardCoreTests`.

## Sideload onto your iPhone with Xcode

1. Install **Xcode** from the Mac App Store, then run:
   ```bash
   sudo xcode-select -s /Applications/Xcode.app/Contents/Developer
   ```
2. Open `ios/ScorecardApp/ScorecardApp.xcodeproj` in Xcode.
3. Select the **Scorecard** target → **Signing & Capabilities**:
   - Check **Automatically manage signing**.
   - Select your personal Apple ID under **Team** (if needed, change **Bundle Identifier** to something unique like `com.<yourname>.scorecard`).
4. Connect your iPhone via USB, enable **Developer Mode** on iPhone (*Settings → Privacy & Security → Developer Mode*), select your iPhone as the run destination, and press **Run (`Cmd+R`)**.
5. On first launch with a free Apple ID, trust your developer profile in *Settings → General → VPN & Device Management*.

> Note: Free Apple ID sideloads remain valid for 7 days and can be refreshed anytime by pressing `Cmd+R` in Xcode (your saved rounds in `Documents/golf/` are preserved across re-installs).

## Syncing with your X4 Pro

- **X4 Pro → iPhone**: Tap **Scan X4 Pro QR** on the Home screen and scan the X4 Pro's export QR code (or import any `/golf/rounds/round-*.json` or `/golf/courses/*.json` via the iOS Files picker).
- **iPhone → X4 Pro**: Open any round → **Share / Export** → **Export X4 Pro JSON (v6)** (or copy files directly from the iPhone's **Files → On My iPhone → Scorecard → golf/** folder onto your X4 Pro SD card).
