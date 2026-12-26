# Clubhouse for iOS

Native SwiftUI companion & backup app for the X4 Pro Golf Scorecard firmware. Shares the exact same scoring rules, stats formulas, v6 round JSON, v2 course JSON, and Format 1/2 QR payload codec.

## Structure

- `ios/ScorecardCore/` — Pure Swift 6 package (domain models, scoring & penalty rules, stats/trends/career tallies, JSON v6/v2 codecs, QR Format 1/2 codec, Text/CSV report exporter, file-backed store).
- `ios/ScorecardApp/` — Native SwiftUI iOS 17+ Xcode project (`ScorecardApp.xcodeproj`).

## Home photographs

Home draws from 28 bundled photographs and four original travel posters on launch
and when the app returns from the background. Each major shuffles a poster and
three photos independently: Augusta National (Masters), Whistling Straits
(PGA Championship), Pebble Beach (U.S. Open), and the Old Course at St Andrews (The Open).
From seven days before the opening round through Sunday, each major has a separate
shuffle including a fourth, exclusive photo. The posters depict the 2027 hosts.
These are past or present host courses, not necessarily the venue for the countdown year.
The crops and color grades retain the individual Creative Commons licenses listed alongside
the photographers and original image links in [HomePhotoDeck](ScorecardApp/Sources/Views/HomeView.swift)
and **Settings → Major Photo Credits**.

Warm Heritage and Monochrome share the 12 vintage photographs below. New photos join
the front of an existing shuffle. Each photo appears once per cycle.

- [Pebble Beach, seventh hole](https://commons.wikimedia.org/wiki/File:7th_hole,_Pebble_Beach_Golf_Course,_Del_Monte,_Calif._LCCN98509583.jpg) — Library of Congress, [98509583](https://www.loc.gov/item/98509583/).
- [Waterford, ninth tee](https://commons.wikimedia.org/wiki/File:9th_Tee,_Golf_Club_House,_Waterford,_Ireland_1920s_%285742913178%29.jpg) — National Library of Ireland, P_WP_3612, 1929.
- [Seattle Golf Club, The Highlands](https://commons.wikimedia.org/wiki/File:Golfers_on_Seattle_Golf_Club_course,_The_Highlands,_ca_1925_%28MOHAI_3906%29.jpg) — Seattle Post-Intelligencer, MOHAI 3906, circa 1925.
- [Olympic Golf and Country Club](https://commons.wikimedia.org/wiki/File:Golfers_on_course_at_Olympic_Golf_and_Country_Club,_ca_1925_%28MOHAI_1533%29.jpg) — Webster & Stevens, MOHAI 1533, circa 1925.
- [Adelaide Fairbanks, Seattle](https://commons.wikimedia.org/wiki/File:University_of_Washington_golfer_Adelaide_Fairbanks,_Seattle,_ca_1923_%28MOHAI_3982%29.jpg) — Webster & Stevens, MOHAI 3982, circa 1923.
- [Waterton Lakes, first tee](https://commons.wikimedia.org/wiki/File:Waterton_Lakes_Golf_Course_%283499496962%29.jpg) — Galt Museum & Archives, P19891068070, 1920–25.
- [Seattle Golf and Country Club, putting gallery](https://commons.wikimedia.org/wiki/File:Golfers_and_grounds_at_the_Seattle_Golf_and_Country_Club,_ca_1910_%28SEATTLE_2288%29.jpg) — University of Washington Libraries, SEATTLE 2288, circa 1910.
- [Forest Hill Hotel course, Augusta](https://www.loc.gov/item/2013646107/) — Library of Congress, 1920.
- [La Boulie clubhouse, Versailles](https://gallica.bnf.fr/ark:/12148/btv1b530370853) — Agence Rol, Bibliothèque nationale de France, 1920.
- [Brown's Wells, first tee, Hazlehurst](https://www.loc.gov/item/2013646105/) — Library of Congress, 1920.
- [Guilford, Armour, Ouimet and Jones at the U.S. Amateur](https://commons.wikimedia.org/wiki/File:1921-Guilford-Armour-Ouimet-Jones.jpg) — St. Louis Country Club Archives, 1921.
- [Arnaud Massy at the Grand Omnium, Fourqueux](https://gallica.bnf.fr/ark:/12148/btv1b53220612z) — Agence Rol, Bibliothèque nationale de France, 1929.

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

Clubhouse keeps the original `com.lucidedream.scorecard` bundle ID so it updates
Scorecard in place and retains the existing rounds. The Xcode scheme remains `Scorecard`.

For a separate **Clubhouse Preview** install, run `xcodebuild` from `ios/ScorecardApp`
with `-xcconfig Preview.xcconfig`. This selects the gold beta icon, preview name and
separate bundle ID together. Normal builds keep the green icon and original data.

## Navigation

Home, History, Clubhouse, Courses and Settings each have their own tab and
navigation history. Scan QR stays on Home. On iOS 26 and later the system
minimizes the tab bar when scrolling down and expands it when scrolling up.
During a round, tap the down chevron to browse without finishing. Tap the
live score above the tabs to resume from any section. On iOS 26.1 and later
the score moves inline when the bar minimizes. Earlier versions keep it
above the tabs.

**Settings → Automatic** (default) follows the nearest men's major
year-round. It compares local calendar days to the Thursday–Sunday rounds,
including the gap from The Open to next year's Masters. Ties favor the upcoming
major. The schedule is offline: `GolfMajor.swift` uses the usual tournament
weeks with exceptions such as [The Open in August 2028](https://www.theopen.com/latest/dates-announced-the-open-2028).

Choose **Warm Heritage**, **Monochrome**, or one of **The Majors** (Augusta,
PGA Championship, U.S. Open, and The Open) to keep a fixed theme. Existing
manual selections stay in effect until you choose Automatic.
The major themes use a small azalea, two-handled cup, star shield, or claret jug
on Home, Settings, Hole, View Card, and Round Complete. Home shows the selected
major's dates and counts down to its opening Thursday. The course and location
follow that edition, not the photo. Augusta National hosts the Masters every
year. Other hosts come from the published [PGA Championship](https://www.pgachampionship.com/future-venues),
[U.S. Open](https://www.usopen.com/future-site-locations.html), and
[Open](https://www.theopen.com/venues) schedules. The venue line is omitted
for years without a host in the offline schedule. During play, four flags track
rounds and the final Sunday brings gold accents.

For three days after the final, opening Home with that major selected can fetch
the champion and winning score from ESPN's public PGA scoreboard. Only the
scheduled final date is sent, never a scorecard, player name or location.
The result must match the tournament and date and have a confirmed winner.
Confirmed results are cached locally. If unavailable, Home continues with the
next edition's regular countdown. The calendar and scoring work offline.

Warm Heritage and Monochrome keep today's date. The four major themes highlight the current hole and use red for under par,
the theme accent for even, and ink for over par. Each installation remembers
its selection and follows iOS light and dark mode. Switching themes keeps the
current round and restores each album's photo when you switch back.

**Settings → Match App Icon to Theme** follows the current major, including
Automatic, when the app is active. iOS announces each change. Turn it off or
select Warm Heritage or Monochrome to restore the original app icon.

## Clubhouse

**Clubhouse → Travel Posters** displays all four illustrated
posters without advancing the Home shuffle. Vintage Photographs has the
original 12 images. Choose a major under Champions & Courses for its emblem,
photographs, host courses and results. The offline collection covers 2021–26
and also shows later results cached by Home. Historical references:
[Masters](https://www.masters.com/en_US/tournament/past_winners.html),
[PGA Championship](https://www.pgachampionship.com/history),
[U.S. Open](https://victory.usopen.com/history-landing/scoring-and-stats/champions.html)
and [The Open](https://www.theopen.com/previous-opens).

Personal Majors counts complete 9- or 18-hole rounds played Monday through
Sunday of a major, regardless of the selected theme. A dated import counts
just like a round played in the app. Each player earns one stamp per distinct
major across all years; collecting all four earns a Personal Grand Slam.
Major Week Scores lists every qualifying score, newest first. Stamps are
derived from archived scores, so edits and deletions update them too.

## Commemorative cards

Finish or import a round to give it a numbered card in the selected theme.
Open **View Card** from Round Complete or History and use the share icon to
save or send an image of the entire scorecard, including every player.
The separate **Share Report** action still provides QR, JSON, CSV and text.
Edition numbers and themes live in `golf/card-editions.json`, outside the
X4 round files. Keep that file with the rounds when backing up the collection.
Edits retain the edition. Older, unnumbered rounds use the current theme.

## Syncing with your X4 Pro

- **X4 Pro → iPhone**: Tap **Scan X4 Pro QR** on the Home screen and scan the X4 Pro's export QR code (or import any `/golf/rounds/round-*.json` or `/golf/courses/*.json` via the iOS Files picker).
- **iPhone → X4 Pro**: Open any round → **Share / Export** → **Export X4 Pro JSON (v6)** (or copy files directly from the iPhone's **Files → On My iPhone → Clubhouse → golf/** folder onto your X4 Pro SD card).
