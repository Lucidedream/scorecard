# Scorecard v2 — contract changes

Supersedes the named sections of `CONTRACTS.md`. Everything not restated here still
applies. Written 2026-08-29 after the first successful on-device round.

## 1. The scoring model is inverted

**Old:** `strokes` entered; `putts` and `in100` were disjoint subsets of it;
`long = strokes - putts - in100`.

**New:** three entered fields in a fixed order, and the total is derived.

| Order | Field | Meaning |
| --- | --- | --- |
| 1 | `putts` | Strokes on the green |
| 2 | `in100` | **All** strokes played from inside 100 yards, **putts included** |
| 3 | `out100` | Strokes played from outside 100 yards — the shots that got you into the scoring zone |
| — | `strokes` | **Derived, never stored:** `in100 + out100` |

### Invariants

```
putts   <= in100
strokes == in100 + out100          (derived)
```

`in100` **carries over from putts**: raising `putts` to *n* raises `in100` to at least
*n* automatically. Lowering `in100` below `putts` lowers `putts` to match. The two move
together at the floor; they are not independent.

### Why this is better

You never compute your own total. On the green you know your putts; walking off you know
your wedge count; you know how many shots it took to get there. Each number is one you
actually observed, and the score falls out. The old model asked for the total *and* its
parts, which is one more thing to get wrong.

### The stat buckets are unchanged

```
long game  = out100
short game = in100 - putts
putting    = putts
total      = out100 + in100
```

Same three disjoint buckets as `CONTRACTS.md` §2, derived differently. Nothing in the
stats story changes.

### Not-entered sentinel

A hole is entered iff `in100 + out100 > 0` — that is, derived `strokes > 0`. This still
works because a hole cannot legitimately take zero strokes. Note `out100 == 0` alone is
**valid**: an ace on a sub-100-yard par 3 has `out100 = 0, in100 = 1, putts = 0`.

### Pre-seeding

`strokes` is derived, so it can no longer be seeded to par directly. Seed the parts
instead, on an unentered hole only: `putts = 2`, `in100 = 2`, `out100 = par - 2`, which
reconstructs par exactly. Setting *Start hole at par*, default on. The hole stays
unentered until a counter is actually touched.

## 2. File format v2

`"v": 2`. Store `putts`, `in100`, `out100`. **Do not store `strokes`** — it is derived
(same rule as long game in `CONTRACTS.md` §1).

`in100` changes meaning between v1 and v2 (it now includes putts), so a v1 file cannot
be read as v2. **Reject `"v": 1` files with a clear log line** rather than migrating:
the only v1 data in existence is a handful of test rounds, and a wrong migration would
silently misreport them.

`index.csv` gains an `out100` column; its `strokes` column keeps the derived total.

## 3. Round dates are removed from the entry flow

Entering a date on seven buttons is not worth it, and the X4 has no RTC.

* Do not prompt for a date at setup.
* `dateYmd = 0` means unknown. Write `"date": null` in round files and leave the
  `index.csv` date cell empty.
* **Round filenames become sequence-based:** `round-NNNN-<slug>.json`, zero-padded to
  four digits, where `NNNN` is one greater than the highest sequence already present in
  `/golf/rounds/`. This replaces the date-based scheme in `CONTRACTS.md` §5.5.
* Keep the existence check and the `-2` suffix as a safety net even though sequence
  numbers should be unique by construction. Never overwrite a completed round.
* Keep `dateYmd` in the struct and the schema. A later milestone may set it from NTP
  when Wi-Fi is available; nothing should have to change shape when it does.

## 4. Product changes

* The app is called **Scorecard**, not Golf. `GolfStrings::APP_TITLE` becomes
  `"Scorecard"`. Internal type and file names stay `Golf*` — renaming them would churn
  the whole tree for no user-visible gain.
* Its row moves to the **top** of the home menu, above File Browser.
* It needs its own icon rather than borrowing `Bookmark`. A 1-bpp icon in the existing
  icon format, legible at menu size on e-ink: a flag on a green, or a ball on a tee.
* **Two or three courses ship inside the firmware** as `static constexpr` data in flash,
  so the app is usable with an empty SD card. SD-loaded courses from `/golf/courses/`
  are listed alongside them; an SD file with the same name takes precedence, so a
  built-in can be corrected without a rebuild. Budget a few hundred bytes each — the
  app currently has 1.06 MB of flash headroom.


## 5. Reading screens (M2)

### 5.1 The scorecard table

**View card** uses the same grid during play and in History. Holes run down the page
in portrait and across it in landscape. The grid shows hole number, yardage (only
when all players have the same known distances), par if known and each player's gross
score including penalties. An 18-hole round splits Front / Back with OUT / IN and TOT;
a 9-hole round has only TOT and no tabs. Totals never carry scoring marks.

The bottom strip, card, History hole review, recap highlights and HTML reports use one circle per stroke
under par (birdie, eagle, etc.) and one square per stroke over par (bogey, double
bogey, etc.). Four outlines mean four or more; the number is always the actual score.
Par and scores without a known par have no outline. An unplayed hole shows a dot
on the device, even if the counters preview par. Live and archived cards use the same
compact proportions as the bottom strip, shrinking only to fit the available space.
Penalty tags sit outside the outlines.

**On a par-free course, drop the Par row and every to-par figure** rather than printing
zeros. `golfHasPar()` already reports this. A card that shows "+72" because par is
unknown is worse than one that shows no par at all.

### 5.2 History

Golf Home first opens the shared fixed-capacity player selector in History mode. It
recovers `/golf/rounds/index.csv`, streams one `GolfPlayerNamesReader` pass, and renders
exactly four stable P1–P4 rows. A slot absent from the index stays visible but disabled
with the short translated value `No rounds`. Logical Next/Previous skips disabled rows;
all-absent remains Back-able. Touch and Confirm both recheck presence before activation.

The selected History list reads the same recovered index and **nothing else**. Parsing
round JSON files to render either list is forbidden — it was too slow in v1 and is still
too slow. The list receives one immutable stable slot and copied fallback name, shows
that identity on the header right, and has no player tabs or left/right player switching.

* **Newest first.** Rows are appended chronologically, so the file order must be
  reversed for display.
* **Bounded at 50 rows in RAM.** Stream the file once through a fixed ring buffer of the
  most recent 50 entries; never accumulate the whole file. On the ESP32-C3 target,
  `GolfHistoryEntry` is 84 bytes and the complete `GolfHistoryReader` is 4,472 bytes:
  4,200 bytes of entries, the 255-byte CSV line buffer, and 17 bytes of counters, flags,
  and alignment. If more rounds exist, say so on screen rather than silently truncating.
* Dates are unknown in v2 (§3), so a row shows **course, score, and to-par** — not a
  date. Suppress to-par when the archived `par` total is 0.
* A malformed row is skipped with a log line; it must never abort the listing.

### 5.3 Round summary

Selecting a History row shows a summary built **entirely from that CSV row**: score,
to-par, putts, inside-100, and long game (`strokes - in100`). No JSON parsing.

This is deliberate. Every figure worth showing at the summary level is already in the
index, so the hole-by-hole view — which does need the round file — can wait for M3
without making History useless in the meantime.


## 6. Commit-and-advance on Confirm (v2.2)

*Added 2026-08-29 at the owner's request, after playing with the build.*

### The problem

Pre-seeding to par (§1) means a hole played to par needs **zero** counter presses — the
displayed values are already right. But a hole stays *unlogged* until a counter is
actually mutated, so pressing Confirm three times to review the fields and walking on
leaves the hole blank. The cheapest hole to score is the one most likely to be lost.

### The rule

On a hole that is **not yet logged**, the **fourth consecutive Confirm** — equivalently,
the first Confirm after focus has completed one full lap back to its starting field —
**commits the displayed values and advances to the next hole.**

```
unlogged hole, focus starts at Putts
  Confirm 1 -> In100
  Confirm 2 -> Out100
  Confirm 3 -> Putts        (one full lap; all three fields reviewed)
  Confirm 4 -> COMMIT + advance to next hole
```

On a hole that **is already logged**, Confirm only cycles focus. It never advances. This
is what makes going back to correct a hole safe: you can traverse its fields freely
without being pushed forward.

### Required conditions and resets

* **Nothing to commit means no commit and no advance.** If all three counters are zero —
  a par-free course, or *Start hole at par* switched off — the fourth Confirm just keeps
  cycling. Committing zeros would store a hole that `isEntered` still reads as unlogged
  while having skipped past it, which would silently lose holes on a par-free round.
* **Mutating any counter logs the hole immediately** (existing behaviour) and from that
  point Confirm only cycles. The lap counter is irrelevant once logged.
* **The lap counter resets on every hole change**, by either direction, and on commit.
* **Advance uses the same wrap as the Right button** — hole 18 wraps to hole 1. Keeping
  one advance rule is worth more than special-casing the last hole; the user has already
  learned that wrap from Right.

### Why this shape

It costs nothing to learn: reviewing all three fields is what a golfer does anyway when
the hole was a par, and the commit falls out of one extra press at the moment they would
otherwise walk away. It also cannot fire by accident on a hole already scored, which is
the case where an unexpected advance would be genuinely annoying.

## 7. Course list ordering (supersedes CONTRACTS.md §10)

Built-in courses appear **first, in table order**, followed by SD-card courses sorted
alphabetically, case-insensitive.

CONTRACTS.md §10 previously specified alphabetical ordering across everything. That was
my rule and it is now overridden: the owner wants his home course first, and a fixed
table order for built-ins expresses intent that an alphabetical sort cannot. Built-in
table order is therefore meaningful and must be preserved rather than re-sorted.

### 7.1 An SD override keeps the built-in's position

*Ruling 2026-08-29, after v2.2 correctly flagged the conflict rather than guessing.*

§4 lets an SD file override a same-named built-in so a course can be corrected without
a rebuild. §7 puts built-ins first in table order. These collided: an override was
emitted with `builtInIndex = -1`, so a corrected `Sanyang Golf Club.json` would sort
alphabetically among SD courses and land *after* Pebble Beach.

**An SD file that overrides a built-in inherits that built-in's list position.**
Correcting a course must not demote it. The whole point of the override is to fix data
in place, and a side effect that moves the owner's home course down the list defeats
it. `CourseStore::enumerate()` must carry `builtInIndex` through overrides so the sort
can honour it.

Only SD courses that override *nothing* sort alphabetically after the built-ins.

Order: **Sanyang Golf Club**, MoganShan Gowin, Pebble Beach, Template course. `Practice 9` is removed —
it was a generic filler card that the owner does not use.


## 8. Viewing an archived round's full card (v2.4)

*Added 2026-08-29. Supersedes §5.3's "no JSON parsing" rule for the detail view only.*

### What changes and what does not

§5.2's rule is unchanged and remains absolute: **the player selector and selected-slot
History build their lists from `index.csv` and nothing else.** Parsing round files to
render a list is still forbidden.

What changes is the *destination*. Selecting one row may open **one** round file. Opening
a single chosen file costs nothing like scanning every file, and the hole-by-hole data is
already on the card — every finished round writes complete per-hole `par`, `putts`,
`in100`, and `out100`.

### The flow

```
Player selector (one recovered index.csv pass)
  └─ select a present stable slot
       └─ History (that slot, index.csv only)
            └─ select a row
                 ├─ round file loads  ->  GolfHistoryRoundMenuActivity
                 └─ load fails        ->  GolfRoundSummaryActivity (CSV fallback)
```

The summary screen is **retained as the degradation path**, not deleted. An `index.csv`
row can outlive its round file — the file may be deleted from the SD card, truncated, or
be a rejected v1 record — and in every such case the CSV row still holds valid totals.
Showing those totals plus a plain note that the hole-by-hole detail is unavailable is far
better than an error screen, and it means a missing file can never make a round
unreadable.

### The card must take a round, not read the store

`GolfCardActivity` currently reads `GOLF_ROUND_STORE.getRound()` at four sites. It must
instead **hold its own `GolfRound` member** and populate it once in `onEnter()` — copied
from the store for a live round, or from the loaded file for an archived one. Under the
§16 model that member is 906 bytes; the activity is already heap-allocated, so it must
remain a member and must not become an automatic local on an embedded task stack.

Copying rather than referencing also removes a live hazard: a reference into the store
could observe a round mutating underneath the render pass.

An archived card is **read-only**. No counter mutation, no commit-and-advance, no hole
navigation that writes. Tab switching and Back only.

### The reader

A round-file reader is new. It must:

* Reject `"v": 1` with a clear log line, exactly as `GolfRoundStore` does — `in100`
  changed meaning in v2 and a silent reinterpretation would misreport an old round.
* Enforce array length equals `holes`, rejecting rather than padding or truncating.
* Run the loaded round through `validateGolfRound()` and log any repair.
* Return failure — never a partial round — on a missing file, unparseable JSON, or any
  validation rejection, so the caller can fall back to the summary.

Share the parsing shape with `GolfRoundStore::fromJson` where practical; the completed
round schema (§5.2 of CONTRACTS.md) is the state schema minus `currentHole` and `yards`.


## 9. One-handed scoring (v2.5)

*Added 2026-08-29 after the owner scored a real round on the device.*

### 9.1 Power cycles the field

Confirm sits on the front face while Up/Down are the side rocker, so cycling the field
and changing a count need two hands. **The Power button also cycles the field** on the
scoring screen, putting every scoring action under one thumb.

* Power is an **addition, not a replacement** — Confirm keeps working. Removing it would
  break muscle memory for no gain and leave the screen with one input path.
* Applies **only to the scoring screen**. Everywhere else Power keeps its stock meaning.
* **A short press cycles; a hold still sleeps.** The hold path in `main.cpp` compares
  against `SETTINGS.getPowerButtonDuration()` (400 ms with the default `IGNORE`
  short-press setting), so consuming the short release cannot swallow a deliberate sleep.
  Sleep must remain reachable from the scoring screen — a golfer pocketing the device
  mid-round depends on it.
* **The screenshot combo (Power + Down) must keep working.** Do not consume Power while
  Down is held.
* If `SETTINGS.shortPwrBtn` is set to `SLEEP`, that user choice wins: the scoring screen
  must not hijack Power. Honour the setting rather than overriding it.

### 9.2 Commit on the third press, not the fourth

§6 committed on the press *after* a full lap. That is one press too many.

Focus starts on Putts, so all three fields have been seen after two presses. **The press
that would wrap focus back to the starting field commits and advances instead.**

```
unlogged hole, focus starts at Putts
  Press 1 -> In100
  Press 2 -> Out100        (all three fields now seen)
  Press 3 -> COMMIT + advance   (instead of wrapping to Putts)
```

On an unlogged hole with values to commit, focus therefore never wraps — the wrap press
becomes the commit. Every §6 condition is otherwise unchanged: a logged hole only
cycles and never advances, a hole with nothing to commit only cycles, and the counter
resets on hole change, on commit, and on any counter mutation.

Both Confirm and Power feed the same counter. Three presses in any mix — Power, Power,
Confirm — commit and advance.


## 10. Advance from the last field (v2.6) — supersedes §6 and §9.2

*Added 2026-08-29 at the owner's request, before taking the build to a round.*

### The rule

**Pressing Field while focus is on Enter Scoring Zone (`Out100`, the last field) always
advances to the next hole** — whether or not the hole was already logged, and whether or
not anything was changed.

```
focus Putts   + Field -> In100
focus In100   + Field -> Out100
focus Out100  + Field -> next hole
                         (committing on the way out if the hole was unlogged
                          and has values to commit)
```

Focus resets to `Putts` on every hole change, so a hole always takes three presses to
walk through and leave, logged or not.

### Why this is better than what it replaces

§6 and §9.2 counted presses since arriving at the hole and fired on the third. That
worked but carried real state: a counter, three reset conditions (hole change, commit,
counter mutation), and a stale-count hazard that needed the mutation reset to prevent.

This rule is **positional and stateless**. The answer depends only on which field is
focused, so `pressesSinceReset` and every reset condition can go. Delete them rather than
leaving them unused — a counter nothing reads is a trap for the next reader.

### The three outcomes

| Focus | Hole state | Result |
| --- | --- | --- |
| Putts or In100 | any | cycle focus, nothing else |
| Out100 | unlogged, has values to commit | **commit, then advance** |
| Out100 | already logged | **advance** (no commit — the score already stands) |
| Out100 | unlogged, nothing to commit | **advance** (hole stays correctly unlogged) |

That last row is deliberate. Advancing without committing is ordinary navigation — it is
exactly what the Right button already does — and the hole stays blank on the card, which
is the truthful outcome. Do not commit zeros to avoid an empty hole.

Advance uses the same wrap as Right: hole 18 wraps to hole 1.


## 11. Trends (M3)

*Added 2026-08-30. Scope corrected: the planned "CSV export" half of M3 is dropped —
`/golf` is already browsable and downloadable through the existing webserver (`/files`,
`/download`), only `System Volume Information` and `XTCache` are hidden, and
`index.csv` is already a CSV. There was nothing to build.*

### Source and bound

Trends streams `index.csv` through `GolfHistoryReader` into the newest 50 valid rows
for the selected player. One further forward index pass resolves the filenames for
18-hole candidates in that window and reads the saved rounds to verify completion. Missing,
unreadable, or invalid detail cannot establish completion and is excluded. No older
row replaces an excluded candidate. The existing index values remain the source of
the figures; no archive or index format changes.

The checked scan scratch is bounded, but each existing round-file load still uses a
transient full-file string and JSON document. The v2–v6 reader accepts additional
JSON fields and whitespace, so the compact writer's maximum output size is not a
compatible limit on existing files. Measure scan time and peak internal heap on C3
with normal and damaged detail as described in `DEVICE-TEST-PLAN.md`.

### The figures

Compute every figure over complete 18-hole scores for the selected player, using the
same `golfThru(round, score) == 18` criterion as Career Stats. Exclude nine-hole and
partial scores from all metrics; if fewer than two eligible rounds exist, say so.

| Figure | Definition |
| --- | --- |
| Rounds | count of eligible rounds in the window |
| Scoring average | mean `strokes` |
| Average to par | mean `strokes - par`, suppressed when any eligible round has `par == 0` |
| Best / worst | min and max `strokes` |
| Putts per round | mean `putts` |
| Bucket mix | mean `out100`, mean `in100 - putts`, mean `putts`, as counts and as percentages of `strokes` |

Integer arithmetic only, no floating point on the reader path. Averages are shown to
one decimal place and **rounded symmetrically about zero**:

```cpp
// Rounds half away from zero. C++ integer division truncates toward zero, so the
// bias term must follow the sign of the numerator or negative averages round the
// wrong way.
int32_t golfTenths(int32_t sum, int32_t n) {
  return (sum * 10 + (sum >= 0 ? n / 2 : -(n / 2))) / n;
}
```

*Corrected 2026-08-30. §11 originally specified `(sum * 10 + n/2) / n`, which is only
right for non-negative sums. M3 caught it: average-to-par is signed, and for a sum of
-25 over 10 rounds that formula yields -2.4 for a true -2.5 — a round-toward-zero bias
that flatters every under-par average. Verified before ruling.*

**Use one shared helper for every average**, signed or not, rather than a signed variant
beside an unsigned one. Two formulas invite the wrong one being picked later, and the
figures most likely to be added next — a to-par trend line, a differential — are exactly
the signed ones.

### Presentation

Golf Home opens **History**, then the player selector; choose a player and open
**Trends** from that player's History chooser. The screen has no player tabs or
left/right switching, shows the copied Pn/name identity at the header right, and keeps
`Average over N rounds` inside the content rather than using that header identity band.

* **Fewer than two complete 18-hole rounds:** a plain message saying trends need at least
  two, and how many qualify. Not an error, and not an empty table of zeros.
* **Eligible par-free rounds:** score figures still compute; every to-par figure is
  suppressed, exactly as §5.2 does for a par-free History row.
* Show the window size actually used, so "average over 4 rounds" is never mistaken for a
  lifetime average.

### What this is not

No handicap estimate. It needs a differential against course rating and slope, which no
course file carries and which the owner has not asked for. Reporting a number that looks
like a handicap but is not one is the same class of error as the fabricated course data
in v2.1 — plausible, authoritative-looking, and wrong.


## 12. Penalty tracking (v3)

*Added 2026-08-30. Replaces the on-device course editor as the next milestone. Design and
UI mocks approved by the owner.*

### 12.1 What a press does

Power cycles the field, which frees Confirm. Confirm opens a two-option sheet —
**Hazard** or **OB** — and picking one does three things atomically:

1. Adds **one shot to the focused field** (the swing that was actually played).
2. Adds the **penalty strokes**: Hazard `+1`, OB `+2`.
3. Appends a **marker** (`H` or `OB`) to that field, in order.

OB costs two because this follows **USGA Local Rule E-5** — two penalty strokes and a
drop, taken instead of stroke-and-distance. It is the standard casual-play local rule, so
the device agrees with what a group actually scores.

**The picker never guesses a bucket.** It cannot know whether the swing came from the tee
or from 80 yards, so the golfer puts the shot in the right field and the picker only adds
the penalty. This is the same principle that keeps the three-bucket split truthful.

### 12.2 Stroke arithmetic

```
strokes        = in100 + out100 + penaltyStrokes
penaltyStrokes = (hazards x 1) + (OBs x 2)
```

The buckets stay disjoint and gain a fourth:

```
long game  = out100
short game = in100 - putts
putting    = putts
penalties  = penaltyStrokes
```

This is a correctness improvement, not just a feature: penalties currently hide inside
whichever field they were counted in and silently inflate it.

`isEntered` remains `in100 + out100 != 0`. A hole whose only event is a penalty cannot
occur — every penalty also adds a shot to a field.

### 12.3 Storage

```cpp
static constexpr uint8_t MAX_PENALTIES_PER_HOLE = 8;

// One nibble per event, two events per byte, in the order they happened.
//   bits 0-1  field  (0 = putts, 1 = in100, 2 = out100)
//   bit  2    kind   (0 = hazard, 1 = OB)
//   bit  3    reserved, must be written 0
uint8_t penaltyCount[MAX_HOLES];                               // 18 bytes
uint8_t penaltyEvents[MAX_HOLES][MAX_PENALTIES_PER_HOLE / 2];  // 72 bytes
```

At v3, `GolfRound` grew from 164 to 254 bytes. The §16 multiplayer layout supersedes
that historical size with a compile-time-bounded 906-byte aggregate. Penalty nibbles
remain packed because they are repeated for every player and serialized on every flush.

### 12.4 Add and remove

* **Add** appends at `penaltyCount[hole]`, increments the field, and increments the count.
* **At the cap (8)** the picker still opens but reports the hole is full. It must **never**
  silently drop an event.
* **Remove** is the exact inverse: `Down` on a field that has markers removes that field's
  **most recent** marker, along with its shot and its penalty strokes. `Down` on a field
  with no markers behaves exactly as it does today.
* Removal must not disturb the order of the remaining events on other fields.

### 12.5 File format v3

`"v": 3`. Round files and `state.json` gain a `penalties` array per hole of
`[field, kind]` pairs, in order. `index.csv` gains `hazards` and `obs` columns for the
Trends fold; completion is checked against saved round detail as described in §11.

**v2 files are READ, not rejected.** Unlike the v1 -> v2 break, no existing field changes
meaning — a v2 round simply has no penalties. Load it with zero penalties and upgrade on
next write. Rejecting rounds the owner has already played would be gratuitous.

v1 files stay rejected, as before.

### 12.6 Button safety

**Confirm takes the penalty role only while Power can cycle the field.** Power does not
cycle when `SETTINGS.shortPwrBtn == SLEEP` (nor on X4 Pro under `PWR_CONFIRM`). If Confirm
were bound unconditionally, that setting would leave **no field control at all** and the
scoring screen would be stuck.

When Power cannot cycle: Confirm keeps cycling the field, and the picker moves to a
Confirm long-press. **The scoring screen must never reach a state with no field control.**

**Confirm never advances the hole *while it is the penalty button*.** Advance belongs to
whichever button is currently cycling the field (§10). A penalty is not a reason to leave
a hole — it is usually added mid-hole with shots still to come.

*Clarified 2026-08-30. P2 correctly read the original absolute wording as a contradiction
and asked. In SLEEP mode Confirm **is** the field-cycle button, so it must carry the full
§10 positional logic including advance-and-commit from Out100. Without that, a hole
played to par could never be committed by cycling in that mode — the golfer would have to
touch a counter to log it, which is exactly the lost-hole problem §6 and §10 were written
to fix. The clause was only ever meant to stop the **penalty** button from advancing.*

**Advance follows the field button, not a named button.** State it that way in code and in
future contract text; naming Power invites this same contradiction the next time the
binding moves.


### 12.7 Migrating an existing index.csv

*Ruling 2026-08-30, after P1 correctly identified that §12.5 and CONTRACTS.md §5.3
conflict and refused to guess.*

§5.3 says `index.csv` is appended to and never rewritten wholesale. §12.5 gives it two
new columns. An existing v2 index has a 9-column header, so appending 11-column v3 rows
produces a file whose header does not describe its rows.

**Do the one-time migration.** A CSV whose header disagrees with its rows is a silent
data-corruption trap: the owner downloads it, opens it in a spreadsheet, and every column
after `putts` is misread with nothing on screen to indicate it. That is worse than the
risk §5.3 was written to prevent.

§5.3's actual concern was **losing rounds to a failed rewrite**, not rewriting as such. So
migrate, but never with the live file as the only copy:

1. Detect a v2 header on open.
2. Write the full migrated content to `index.csv.new`, with the v3 header and every
   existing row widened with empty `hazards` and `obs` fields.
3. **Verify** the new file parses and yields the same row count as the original.
4. Rename `index.csv` to `index.csv.bak`, then `index.csv.new` to `index.csv`.
5. Delete `index.csv.bak` only after step 4 succeeds.

If a step fails before `index.csv.new` is renamed to the live path, restore or retain the
original and log it; such a pre-commit failure must be a no-op, never a partial file. The
second rename is the commit point. Failure to delete `index.csv.bak` afterward is
committed cleanup-pending state, not grounds to roll back the new live index; the next
recovery pass removes the stale backup.

Empty `hazards`/`obs` on a migrated row means *not recorded*, which is truthful — those
rounds were played before penalties were tracked. It does not mean zero, and trends must
not treat it as zero. **Keep the reader's mixed v2/v3 row tolerance**; it is what makes a
failed or skipped migration harmless.

Now is the cheapest possible moment to do this: the owner has very few archived rounds.


### 12.8 Penalties are not a fourth row in the trends mix

*Ruling 2026-08-30, after P3 identified a denominator mismatch the design mock did not
account for. The mock shows penalties as a fourth bucket; that is wrong and the mock is
superseded here.*

The 'Where the shots go' mix presents its rows as shares of one whole. Long, short and
putting fold over **all eligible complete** 18-hole rounds. Penalty figures fold over only the rounds with
`penaltiesRecorded` (§12.5). Putting them in one table implies a shared denominator that
does not exist: with 6 rounds of which 2 recorded penalties, dividing a 2-round penalty
average by a 6-round scoring average produces a number whose numerator and denominator
describe different populations.

**Therefore:**

* The mix stays **three rows** — long, short, putting — over all eligible complete 18-hole rounds.
* Penalties appear as their **own figure outside the mix**: penalties per round with the
  hazard and OB split, **no percentage**.
* That figure is **labelled with its round count**, so it reads visibly as a different
  population from the figures above it.

Note what this exposed: since §12.2 made `strokes = in100 + out100 + penaltyStrokes`, the
three existing rows now sum to `strokes - penalties` rather than to 100%. The gap is the
penalty share — but the table is only coherent when every row spans the same rounds.

**When this becomes easy:** once every round in the window carries penalty data,
`penaltyRounds == rounds`, the denominators converge, and a four-row mix summing to 100%
is both correct and trivial. Build it then. Do not build a conditional that changes the
screen's shape based on data the owner cannot see.


## 13. Fixes from the second on-device round (v3.1)

### 13.1 Every mutation path must seed (BUG — data loss)

`mutateCounter()` calls `seedGolfHoleAtPar()` before mutating; `applyPenaltyPick()` and
`removeOrDecrement()` do not. On an unlogged hole the screen *displays* the pre-seeded par
preview, but those values are not stored until something seeds them. Adding a penalty
therefore makes the hole entered, the display switches from preview to real stored values,
and the golfer's putts and inside-100 appear to be wiped.

**Rule: seeding is a precondition of every path that mutates a hole, not a feature of one
of them.** Any code that changes a counter, appends a penalty, or removes a penalty on a
possibly-unlogged hole must seed first, exactly as `mutateCounter()` does.

Put the seed inside a single shared helper that all three paths call. A rule enforced by
remembering to call something in three places is a rule that will break again the next
time a fourth path is added.

### 13.2 The footer describes the four front buttons only

The scoring footer showed five cells for four front buttons. The X4 has four front
buttons (Back, Confirm, Left, Right), two side buttons (Up/Down), and Power. **Only the
four front buttons get footer cells** — the side rocker and Power are found by feel, not
by reading.

Scoring screen footer, in this order, matching the physical layout:

| Cell | Button | Label |
| --- | --- | --- |
| 1 | Back | Menu |
| 2 | Confirm | Penalty |
| 3 | Left | Prev |
| 4 | Right | Next |

Count (Up/Down) and Field (Power) are removed from the footer. They are not front buttons.

### 13.3 The picker footer shows two cells

Same rule. The penalty sheet showed three cells (Cancel / Choose / Add); Up/Down is the
side rocker and does not belong there. Two cells:

| Cell | Button | Label |
| --- | --- | --- |
| 1 | Back | Back |
| 2 | Confirm | Confirm |

*All three of these come from the owner's second round on the device. §13.2 and §13.3 are
one principle stated twice: a footer cell is a promise about a front button.*


## 14. Scorecard at the top of home (v3.2, revised 2026-08-31)

*Owner requests: "the current top menu is recent opened book, I need to toggle down to
select scorecard"; then "the second is the preview of the book. Can we hide that?"*

### The layout

The golf build uses one contiguous home menu. The recent-book cover tile and individual
recent-book selector slots are omitted. Scorecard is the first row and is selected on
entry:

```
  [ Scorecard     ]    <- selector index 0, selected on entry
  [ Browse files  ]
  [ Recent books  ]
  [ File transfer ]
  [ Settings      ]
```

The optional OPDS row keeps its upstream position after Recent books when servers are
configured. The stock build keeps its cover preview unchanged.

### The index mapping

Golf home indices map directly to the rendered rows:

| Selector index | Meaning |
| --- | --- |
| `0` | Scorecard |
| `1` and beyond | existing home menu item at `selectorIndex - 1` |

`recentBooks.size()` does not contribute selector slots or `getMenuItemCount()` in the
golf build. Recent books are still loaded for the Back-button resume shortcut and remain
available through the Recent books row, but home does not generate cover thumbnails or
allocate a cover snapshot buffer.

**Both `loop()` and `render()` must use this same direct mapping.** Touch rows begin at
`homeTopPadding` and match the single rendered menu; there is no separate cover-touch
region.

### Selection on entry

`selectorIndex` starts at `0`. Preserve the existing `initialMenuItem` behaviour: when
home is re-entered targeting a specific menu item, that still wins — only the default
changes.

### The cost, accepted

This restructures upstream's home layout inside `HomeActivity.cpp`, which is a touchpoint.
The diff there grows and will conflict on future rebases. Accepted deliberately: on this
device the scorecard is the primary application, and reaching it should not cost a
keypress every round. Keep the golf branch contained; do not alter the stock home layout.


## 15. Dates, and percentages in trends (v4)

### 15.1 Percentages return to the trends mix — supersedes §12.8

§12.8 removed the penalty percentage because the scoring fold covered **all eligible complete** 18-hole
rounds while the penalty fold covered only rounds with `penaltiesRecorded`. Dividing one
by the other compared different populations.

**The fix is to make them the same population, not to drop the number.** Fold *every*
bucket in the mix over the rounds that have penalty data:

```
mix rounds = complete 18-hole rounds with penaltiesRecorded
long / short / putting / penalties  -> all folded over that same set
```

Now the four rows share one denominator and sum to 100%, and the percentage is
meaningful. §12.8's reasoning was right; its conclusion was too pessimistic.

**Label the mix with its own round count** — e.g. *"over 4 rounds"* — because it may
cover fewer rounds than the headline scoring average above it. That gap closes on its
own: rounds predating penalty tracking age out of the 50-round window, after which the
two counts converge permanently.

Suppress the whole mix when fewer than two rounds qualify, as §11 already does.

### 15.2 Round dates without manual entry

The owner will not type a date every round, and he should not have to.

**Ordering already works and does not depend on dates.** History is newest-first through
the ring-buffer reversal, and round files carry a monotonic `round-NNNN` sequence. Dates
are for *display*, not sort order. Do not make sorting depend on them.

**`HalClock` is a dead end on this device.** It requires a hardware RTC
(`_sdkRtc.begin()`), which the X4 does not have, so `isAvailable()` is false and
`syncFromNTP()` no-ops. Do not route through it.

**Use the ESP32's own system clock instead.** The chip has an internal RTC that ESP-IDF
keeps running across deep sleep, so a single successful sync survives sleeps and reboots
without any hardware RTC:

* On a successful Wi-Fi connection, run an SNTP sync that sets **system time**
  (`configTzTime` + `time(nullptr)`), independent of `HalClock`.
* Re-sync opportunistically whenever Wi-Fi connects — the owner already connects to
  upload courses and firmware. No sync is ever forced, and none is required to play.
* Stamp the date into the round **when it is archived**, not when it starts.

**Unknown stays unknown.** If the clock has never been set, `time(nullptr)` returns a
value near the 1970 epoch. Treat any year before 2020 as *no date* and display nothing —
the same discipline as par-free rounds and unrecorded penalties. A fabricated date is
worse than a blank.

**Accuracy is adequate and must not be overstated.** Deep-sleep timekeeping runs off an
internal RC oscillator with meaningful drift. That is fine for a date and useless for a
timestamp: display the date only, never a time of day, and re-sync whenever Wi-Fi is
available.

### 15.3 Footers stay on the theme path

Every new screen uses `mappedInput.mapLabels()` + `GUI.drawButtonHints()`, exactly as
`UiListActivity::drawFooter()` and the v3.4 scoring screen do. **No screen hand-draws
footer geometry.** Beyond matching the app's sizing, `mapLabels()` is what honours the
owner's front-button remapping — a hand-drawn footer silently ignores it.


## 16. Fixed-roster multiplayer (v4 wire format)

This section supersedes every singular-player `GolfRound`, `tees`, `yards`, score-array,
and cursor example in both contract files. Score arithmetic, penalty semantics, blank
holes, and gross-score statistics remain unchanged; they now apply independently to each
enabled player.

### 16.1 Stable slots and tee selection

A round always owns exactly four slots, numbered 0 through 3. Slots never move when a
player is disabled, so a stored score, UI selection, and archive entry always identify
the same person. Each slot has a round-specific, null-terminated UTF-8 `char[24]` name.
`initializeGolfPlayerDefaults()` installs these defaults:

| Slot | Default name |
| ---: | --- |
| 0 | Noah |
| 1 | Player B |
| 2 | Player C |
| 3 | Player D |

The domain tee type is fixed and language-independent:

```cpp
enum class TeeSelection : uint8_t { NotPlay = 0, Blue = 1, White = 2 };
```

A player is active **if and only if** the tee is not `NotPlay`. There is no stored
`enabled` flag. `initializeGolfPlayerDefaults()` remains neutral: it installs names and
leaves all four zero-valued tees at `NotPlay`, as do legacy decode defaults. After the
user selects a course, setup applies this device-feedback policy:

1. P1 Noah starts on Blue when `CourseStore::resolveTee()` resolves Blue.
2. If Blue is unavailable but exact White resolves, P1 starts on White.
3. When both `course.tees` is empty and `hasYards` is false, Blue and White are valid
   selection-only choices with zero yards and P1 defaults to Blue.
4. Noncanonical tee text and unlabeled nonzero yardage resolve neither choice; P1 stays
   `NotPlay` rather than guessing.

P2–P4 always start `NotPlay`. Complete is enabled on the first setup render whenever P1
received one of those truthful choices; otherwise the four-disabled state remains a
valid draft only. Before saving or entering scoring, `currentPlayer` is normalized to
the first enabled stable slot.

Names are copied and safely truncated at UI and persistence boundaries without splitting
a UTF-8 sequence. They are never represented by `std::string` in the round. `Blue`,
`White`, and `NotPlay` are wire/domain tokens; user-facing labels use the normal `tr()`
translation path rather than serializing translated text.

There is no player handicap and no net score. Stroke index is retained as one shared
course fact for display and round reconstruction, not as input to handicap arithmetic.

### 16.2 Fixed-memory ownership

`GolfPlayerScore` owns only one player's mutable score and packed penalty arrays.
`GolfPlayer` adds that slot's fixed name, tee, and tee-specific yards. `GolfRound` owns
shared course data plus all four players:

```cpp
struct GolfPlayerScore {
  uint8_t putts[18];
  uint8_t in100[18];
  uint8_t out100[18];
  uint8_t penaltyCount[18];
  uint8_t penaltyEvents[18][4];
};

struct GolfPlayer {
  char name[24];
  TeeSelection tee;
  uint16_t yards[18];
  GolfPlayerScore score;
};

struct GolfRound {
  char courseName[40];
  uint16_t dateYmd;
  uint8_t holeCount;
  uint8_t currentHole;
  uint8_t currentPlayer;
  uint8_t par[18];
  uint8_t si[18];
  bool hasSi;
  GolfPlayer players[4];
};
```

The actual declarations also retain the named bounds and `NO_PLAYER`. Compile-time
assertions fix `sizeof(GolfPlayerScore) == 144`, `sizeof(GolfPlayer) == 206`, and
`sizeof(GolfRound) == 906`, and require standard-layout, trivially-copyable aggregates.
The RAM mechanism is deliberately simple: all four worst-case records are reserved once
inside the round, so enabling another player performs **no allocation** and cannot
fragment the C3 heap. The cost over the old 254-byte round is a fixed 652 bytes.

A 906-byte `GolfRound` must not be an automatic local on an embedded task stack. Keep it
in the persistent singleton or as a member of an already heap-allocated activity, and
pass references. Do not create temporary whole-round copies in rendering or mutation
paths.

`par`, `si`, and `hasSi` are shared. `CourseStore::applyGolfCourse()` snapshots all
three and keeps neutral player defaults; the setup-only selection helper then applies
§16.1. When `hasSi` is false, the shared `si` array stays zero. Each player's `yards`
array is selected from that player's tee and is independent of every other player. A
selection-only tee keeps that player's fixed yard array zero.

### 16.3 Explicit per-player APIs

Mutation cannot select a player implicitly. Rules and penalty calls take an explicit
`GolfPlayerScore&`; per-player statistics take both the shared `const GolfRound&` and an
explicit `const GolfPlayerScore&`. In particular, none of these APIs reads
`currentPlayer` to decide whose data to modify.

Representative calls are:

```cpp
incrementGolfCounter(player.score, hole, field);
seedGolfHoleAtPar(player.score, hole, round.par[hole]);
golfAppendPenalty(player.score, hole, field, kind);
golfHoleScore(round, player.score, hole);
golfScore(round, player.score);
```

Validation follows the same ownership boundary. `validateGolfPlayerScore()` repairs one
explicit score and returns that player's hole masks. `validateGolfRound()` validates all
four scores and retains four separate result records, so a repair can be logged with both
slot and hole. A persisted or playable round is rejected if no player is enabled or if a
tee token is invalid. An out-of-range or disabled `currentPlayer` is repaired to the
first enabled slot.

### 16.4 Flattened turn order and blank advance

The scoring order is the Cartesian sequence `(hole, enabled player)` in ascending stable
slot order. These allocation-free helpers are authoritative:

```cpp
uint8_t golfFirstEnabledPlayer(const GolfRound& round);
uint8_t golfNextEnabledPlayer(const GolfRound& round, uint8_t player);
uint8_t golfPreviousEnabledPlayer(const GolfRound& round, uint8_t player);
bool advanceGolfTurn(GolfRound& round);
```

The index helpers wrap and return `GolfRound::NO_PLAYER` when no slot is enabled.
`advanceGolfTurn()` moves to the next enabled slot on the same hole. From the last
enabled slot it moves to the first enabled slot on the next hole; the final hole wraps
to hole 0. With one enabled slot, every advance changes the hole exactly as the v3
single-player implementation did.

The positional `Out100` confirm rule still applies per turn. An unentered player/hole
with preview values commits that player's values before advancing. An unentered
player/hole with all-zero values advances without creating a score. No other player's
arrays are read or changed by either path.

### 16.5 State and completed-round JSON v4

Both codecs share one multiplayer payload. State files include `currentHole` and
`currentPlayer`; completed archives omit both cursor fields. `players` always has exactly
four ordered slot objects so disabled-player names survive:

```json
{
  "v": 4,
  "date": null,
  "course": "Sanyang Golf Club",
  "holes": 18,
  "currentHole": 6,
  "currentPlayer": 2,
  "par": [4,5,3,4,5,3,4,4,4,4,4,5,3,4,4,4,3,5],
  "hasSi": true,
  "si": [15,7,13,11,9,17,3,1,5,6,12,18,16,10,14,2,4,8],
  "players": [
    {"name":"Noah",     "tee":"Blue",    "yards":[0], "putts":[0], "in100":[0], "out100":[0], "penalties":[[]]},
    {"name":"Player B", "tee":"White",   "yards":[0], "putts":[0], "in100":[0], "out100":[0], "penalties":[[]]},
    {"name":"Player C", "tee":"NotPlay", "yards":[0], "putts":[0], "in100":[0], "out100":[0], "penalties":[[]]},
    {"name":"Player D", "tee":"NotPlay", "yards":[0], "putts":[0], "in100":[0], "out100":[0], "penalties":[[]]}
  ]
}
```

The one-element arrays above abbreviate the shape only; on disk every per-hole array is
exactly `holes` elements and `penalties` has exactly `holes` subarrays. `par` and `si`
are also exactly `holes` elements. Disabled players use `NotPlay` and canonical zero
yards/scores/penalties. A writer may omit a disabled zero-only array only if its decoder
specifies and applies that same all-zero default; writing the full shape is preferred.

Legacy v2/v3 input migrates into slot 0. It receives the decoded canonical Blue or White
tee; an absent or malformed legacy label uses the defined Blue fallback. Its yards,
scores, and penalties move unchanged, slots 1–3 use their default names and remain
`NotPlay`, and absent SI becomes `hasSi = false` with a zero SI array. v1 remains
rejected because its `in100` meaning is incompatible. The `archivedAs` commit marker is
still inspected before version, metadata, or score parsing and before allocating a
staging round.

Transactional decode uses one checked `makeUniqueNoThrow<GolfRound>()` staging object.
This allocation is required because a 906-byte automatic local exceeds the embedded task
stack policy, while decoding directly into the live store would expose partial state on
failure. File loading follows the same one-allocation rule; archive uses one larger
checked scratch allocation containing the round and its reusable CSV row buffers. No
allocation occurs inside a player or hole loop. The streaming index migrator contains
two 255-byte line buffers, so firmware also creates each migrator with one checked
`makeUniqueNoThrow` allocation per pass instead of placing it on the task stack; rows
still stream one at a time.

### 16.6 Normalized history index v4

The exact header is:

```text
date,course,holes,playerSlot,playerName,strokes,par,putts,in100,out100,hazards,obs,file
```

A completed group round owns one JSON file but contributes one index row for each enabled
stable slot. `playerSlot` is decimal `0..3`; `playerName` is the round-time name snapshot
and uses the same RFC-4180 quoting as `course`. Every row for the group carries the same
`file`. Disabled slots produce no row. The score aggregates are computed from the
explicit player's `GolfPlayerScore`; there is no group total and no implicit use of
`currentPlayer`.

A v2 or v3 index is migrated through `index.csv.new` and `index.csv.bak` before a v4
append. Every legacy row becomes slot `0`, name `Noah`; existing aggregate and penalty
recording semantics are preserved. The staged file must parse as v4 and retain the
expected row count before it replaces the live index. An unknown header is never mixed
with v4 rows.

Archiving stages the old index plus all 1–4 enabled-player rows, verifies their total
count, shared filename, and distinct slot mask, and only then swaps the staged file into
place. Thus a partial player group is never visible in live History. Recovery never
promotes a lone `index.csv.new` when both the live index and backup are absent: a first
multi-player append can lose power at a complete-row boundary and still be syntactically
valid v4 while containing only part of the group. The lone stage is discarded; failure
to remove it fails recovery, and the still-open round can retry by constructing the whole
group again. When a backup exists it remains the pre-transaction authority and is
restored before staging is touched; when a live index exists it remains authoritative.

Whole-round delete performs the inverse staged rewrite: it requires 1–4 distinct rows
for the filename, removes all of them, verifies none remain, and commits at the
`index.csv.new` to `index.csv` rename. Removing `index.csv.bak` is post-commit cleanup;
its failure does not suppress the JSON unlink or turn the already-published deletion
into a pre-commit failure. A retry that finds no matching rows treats the index side as
already committed and removes any remaining group JSON instead of stranding it. A JSON
unlink failure may still leave an invisible orphan but cannot leave a visible partial
group; later index recovery removes stale staging or backup artifacts.

History and Trends are always selected by stable slot. `GolfHistoryReader::reset(slot)`
rejects an invalid slot and filters matching rows **before** its 50-entry ring and
overflow count. `GolfIndexFileLocator::reset(slot, newestIndex, totalFilteredRows)`
applies the identical filter when resolving a row's shared filename.

`GolfPlayerNamesReader` scans chronologically with one fixed row buffer, starts with the
four default names, and keeps only the latest valid snapshot and presence bit for each
slot. The one shared selector owns this reader, a retained recovery migrator, and one
fixed I/O chunk. Each selector scan on entry and post-child rescan of an existing index
performs one necessary, checked `HalFile::Impl` handle allocation; allocation failure is
logged and publishes the rows as unavailable. There is no per-row allocation. A release/acquire
atomic refresh flag hides the previously published rows until the rescan publishes under
`RenderLock`, so whole-group deletion can disable the last affected selector row without
a stale activation window.

History and Trends constructors copy only the selected slot and its fallback name. Their
active/staging states stream and atomically pointer-publish only that slot; neither owns a
four-name snapshot or scans for a first-present slot. On the ESP32-C3 target the selector
object is 3,076 bytes. While it is retained beneath a child, History preserves its
selected-slot second-pass locator and post-deletion reload. Trends retains its checked
staging state and uses a separate checked, scan-lifetime scratch containing one reusable
round, parsed row, path, and fixed line and I/O buffers. The completion mask is local to
the scan; the index handle remains open while candidate files are read, and JSON decoding
and file handles also consume transient memory. Trends publishes the finished state under
`RenderLock` and keeps the eligible rounds-count subtitle in content while the header
identifies the selected player.


## 16. Multiplayer UX pass (M1-M3)

Design with 1:1 mocks: `docs/golf/design/multiplayer-ux.html`.

### 16.1 The golf header is a fixed height (M1)

Golf screens currently size their header from `metrics.headerHeight`, which is the
**e-reader's book title bar** metric. It is not a constant: 45 px on Classic and
RoundedRaff, **84 px on Lyra**. The scorecard's chrome therefore changes size when the
owner changes reading themes.

A book header carries a title, progress and page counts and wants that height. A
scorecard header carries a player, a course and the time. Golf screens take their own
fixed **46 px** — the compact strip sized to the battery indicator plus its padding —
and stop reading `metrics.headerHeight` entirely.

The 38 px recovered on Lyra goes back to the scoring bands, which are the screens the
owner actually reads.

### 16.2 The totals band shows two cells, not three (M2)

The band splits into three equal cells — Thru, Score, To par — each a third of the panel
width. At the bold 12 pt face a two-digit score and a signed to-par collide.

Drop **Score**: to-par already contains it, since `score = par-so-far + to-par` whenever
par is known. Thru and to-par are also what a golfer says out loud.

**The second cell is positional, not fixed:**

| Course | Cells |
| --- | --- |
| Has par | **Thru · To par** |
| Par-free | **Thru · Score** |

The par-free case is not an afterthought. The Template course has no par, so dropping
Score outright would leave it showing Thru and a blank — losing the only running total it
has. Never both, never blank.

### 16.3 Player count on New round

The count control and roster share the setup page (§40.10–11). The initial count
is one, with `Noah` on the default tee. The other names default to `Player 2`,
`Player 3` and `Player 4`. A solo player can edit the name and tee or simply
choose **Start round**. Changing the count never starts the round.


## 17. Scoring screen polish (v4.1)

Owner feedback after flashing the M1-M3 build. All three are presentation-only; no scoring
behaviour changes.

### 17.1 The header is not bold and not highlighted

The scoring header currently renders emphasised. It is chrome, not content: the player and
course name orient you, they are not the thing being read. Draw the header text at regular
weight, with no inverted or filled band behind it.

### 17.2 "Score zone", and no running total in that field

`STR_GOLF_ENTER_SCORING_ZONE` becomes **"SCORE ZONE"**. "Enter scoring zone" read as an
instruction — a button you press — when it is a label for a count.

The third counter row also draws a right-hand badge reading `TOTAL 4 E` (via
`STR_GOLF_TOTAL_TO_PAR_FORMAT`). **Remove it.** The totals band directly beneath already
carries Thru and To par, so the badge repeated a number the eye finds two rows lower, and
it competed with the counter value that row exists to show.

### 17.3 Counter digits follow the main-branch treatment

`main` draws each counter value at a fixed size with a downward nudge:

```
const int digitHeight = focused ? 100 : 66;
golfDrawLargeNumber(renderer, screenWidth / 2, top + (height - digitHeight) / 2 + 12, ...)
```

The multiplayer branch kept the same preferred 100/66 but clamped it to `rect.height - 10`
and dropped the `+ 12`, so on a short band the digit silently shrinks and sits higher. The
owner reads that as the number being too small.

Restore the main-branch look: the full 100/66 and the downward nudge whenever the band has
room. Keep a clamp only as an overflow guard for genuinely short bands — the clamp was not
wrong, it was just doing its work far more often than intended. §16.1 gave the counters
38 px back on Lyra, so there is now room the branch's clamp was written before.


## 18. The totals band carries THRU, HOLE and TOTAL (v4.2)

Supersedes §16.2. The two-cell band was right to drop the collision, but it dropped the
wrong things: the owner lost per-hole feedback when the `TOTAL 4 E` badge was removed from
the scoring-zone row in §17.2, and the band never showed a gross score.

Three cells:

| Cell | Shows | Scope |
| --- | --- | --- |
| **THRU** | holes completed | round |
| **HOLE** | to-par on the current hole, e.g. `+1`, `+2`, `E` | **this hole** |
| **TOTAL** | strokes shot so far | round |

`HOLE` is the one that moves while you are scoring: editing any counter on the current
hole changes it immediately, and it is the feedback the removed badge used to give —
now in the band where totals belong, instead of competing with the counter value in
its own row.

`TOTAL` is a stroke count, not a to-par. Sitting beside a signed `HOLE` value, an
unsigned total reads unambiguously as the gross score.

The round's cumulative to-par no longer appears on the scoring screen. It remains on
the scorecard, the round summary and trends, which are the screens for reviewing a
round rather than playing one.

### 18.1 Par-free courses

`HOLE` is a to-par and cannot exist without par. On a par-free course that cell shows
the **hole's stroke count** instead, with its label unchanged. Same positional
discipline as §16.2's second cell: never blank, never a fabricated `E`.

### 18.2 On the three-cell width

§16.2 removed a cell because the owner reported score and to-par colliding. That
crowding was at least partly the `TOTAL 4 E` badge drawn on the counter row directly
above, which §17.2 has since removed. Three cells are therefore expected to fit —
but measure the rendered widths at the bold 12 pt face before committing, and report
them. If they genuinely do not fit, stop and ask rather than silently dropping a cell.


## 19. HOLE reads the seeded score; the hole number gets breathing room (v4.3)

### 19.1 Bug: HOLE shows minus-par on an untouched hole

On an unentered hole the counters **display** seeded values — `2` putts, `2` inside 100,
`par - 2` in the scoring zone — which sum to par. But `drawTotals` reads
`golfHoleScore(round, score, hole)`, which returns the **stored** score, still `0`. So the
HOLE cell renders `0 - par`: `-3` on a par 3, `-4` on a par 4, `-5` on a par 5.

The screen contradicts itself — the counters show a par score while HOLE claims you are par
under it. The correct reading on an untouched hole is **`E`**.

**Root cause: two places compute the hole's score independently.** `drawCounters` derives
seeded values inline; `drawTotals` reads storage. §18 specified HOLE as "to-par on the
current hole" without saying which of those two it meant, and that gap is mine.

**Fix the class, not the instance.** Extract the seeded-or-stored decision into one shared
helper — the same discipline that `golfui::totalsSecondCell` and `golfCountConfirmLabel`
already follow — and have both the counters and the totals band read it. Any future band
that needs the current hole's score reads the same helper. Two independent derivations of
one value is the shape that produced this bug and the home-screen off-by-ones before it.

Seeded score is `in100 + out100` = `2 + (par - 2)` = `par`, so to-par is `0`. That falls out
of the helper rather than being special-cased.

The seeding precondition stays as it is (`par >= 3`): on a par-free course there is nothing
to seed, and §18.1 already governs that cell.

### 19.2 The hole number needs clearance

The hole number is bottom-aligned in its band at `rect.y + rect.height - digitHeight - 4`,
leaving four pixels above the rule beneath it, and sized up to 58 px. It crowds the line.

Reduce the digit size and lift it: the number should read as sitting *in* its band rather
than resting on the rule. Presentation only — the band's own height does not change, and
nothing below it moves.

### 19.3 Label rename: "SCORE ZONE" becomes "TO SCORE ZONE"

`STR_GOLF_SCORING_ZONE` becomes **"TO SCORE ZONE"**. Measured against the built-in
`ubuntu_10_bold` face, the new label is 162 px against 129 px for the old one. On the
scoring-zone counter row, focused, in portrait (the narrowest orientation), the space
between the label's left edge and the big digit's left edge is 193 px in normal play
(a single-digit `out100`) but only 160 px in the rare case `out100` reaches double
digits — 2 px short of the new label.

The fix recovers clearance from the row's own left padding rather than from the label
or the digit: all three counter rows share one `padding = minValue(20, rect.width / 8)`
at `GolfScoringActivity.cpp`, reduced to `minValue(16, rect.width / 8)`. That buys 4 px
of clearance against the 2 px deficit, worst case, without making the label reflow as
the counter crosses from one digit to two — a second place deriving a presentation
decision from the counter value would repeat the shape of the §19.1 bug.


## 20. Tees are applied where the count is set (v4.4)

### 20.1 The bug: a solo round cannot be archived

`validateGolfRound` fails a round with no enabled player (`tee != NotPlay`), so
`RoundArchive::archive` returns `FailedBeforeCommit` and the finish shows
*"Archive failed. The open round was preserved."*

Tees are only ever applied by `golfApplyPlayerCount`, called from two places:

* `stepPlayerCount()` — guarded by `if (next == playerCount) return;`, so it runs only
  when the count actually **changes**;
* `showPlayers()` — the roster phase, which §16.3 **skips at one player**.

`playerCount` starts at `1`, and the confirm handler routes a count of 1 to
`completeRound()`, which never applies tees. So accepting the default and pressing
Confirm leaves every tee at `NotPlay`. The round scores normally — nothing during play
reads a tee — and fails only at the finish.

This lands on the **default path**: the solo round §16.3 optimised to two presses.
Stepping to 2 and back to 1 masks it completely, because that fires `stepPlayerCount`,
which is why it survived review.

**The cause is a spec error in §16.3.** Telling the worker to skip the roster was right;
leaving the tee application inside the screen being skipped was not. Same shape as §19.1:
one value, two owners, and a path where neither runs.

### 20.2 Prevention: the count owns the tees

Apply the player count wherever `playerCount` is **established** — including its initial
value — not where the roster happens to render. After that, no route through setup can
reach `completeRound()` with unapplied tees, whether the roster is shown or skipped.

Do not fix this by adding a second `golfApplyPlayerCount` call inside `completeRound()`.
That leaves three call sites for one value and preserves the shape that caused the bug.

### 20.3 Recovery: an unarchivable round repairs to player 1

Rounds already on the owner's device carry zero enabled players and cannot be finished.
Refusing them permanently is the wrong outcome for data the owner actually played.

`validateGolfRound` **repairs** zero-enabled to player 1 enabled on the default tee, and
reports it like the existing `currentPlayerReset` repair, rather than failing the round.
The owner has authorised this explicitly: the stuck round is his, and it should archive
under `Noah`.

Repair, not silent acceptance: the round stays valid only because it was fixed, and the
repair is logged through `golfLogRoundRepairs` like every other.


## 21. An unreadable index is quarantined and rebuilt, never fatal (v4.5)

### 21.1 What went wrong on the owner's device

Finishing a round failed with *"Archive failed"*. Serial gave the exact cause:

```
[ERR] [GOLF] index recovery verify failed: /golf/rounds/index.csv (stream=0 version=0)
[ERR] [GOLF] index recovery failed: live=... staged=... backup=...
```

`stream=0` is `Complete` — the file read fine. `version=0` is `Unknown` — no header
matched. The owner's real file is kept at
`docs/golf/examples/index-legacy-mixed-schema.csv`:

| Line | Columns | Shape |
| --- | --- | --- |
| 1 (header) | 8 | pre-V2, no `out100` |
| 2 | 8 | matches the header |
| 3-6 | 9 | V2 |
| 7 | 11 | V3 |

**Three row schemas under a header describing none of them.** The header was written by
an early build and never migrated, while later builds appended rows in their own current
format. §5.3's append-only rule is what allowed the drift: appending never rewrites the
header, so once the row format moved on, the header could only fall further behind.

The row data itself is sound — line 4 reads `strokes=75, in100=37, out100=38` and
`37+38=75`; line 7 gives `36+36=72`. Only the header is stale.

### 21.2 A present-but-invalid index must never be fatal

Recovery today treats a missing index as `NoIndex` (fine, create a fresh one) but a
present-and-unrecognisable one as `Failed`. So a corrupt index is *worse than no index*,
and it bricks archiving permanently with no route out from the device.

An index that cannot be recognised is **renamed aside** — to a non-colliding
`index.csv.unreadable` — and a fresh one started. Saving a round must never become
impossible because a derived file is malformed.

### 21.3 Rebuild the index from the round files

`index.csv` is **derived**; `/golf/rounds/*.json` are the source of truth. After
quarantine, rebuild the index by scanning the round files, which the decoder already
reads at v2, v3 and v4.

Do not attempt to parse the quarantined file. No single header describes lines 2, 3-6
and 7, so a header-keyed parser mis-reads most rows; the round files are both simpler
and correct. The owner's six rounds — `round-0001` through `round-0005` plus
`2026-01-01-quick-round-all-par-4.json` — must all come back.

Rebuild is also the honest general answer: any index that disagrees with the round files
should lose, because the rounds are the data and the index is a cache.

### 21.4 Migrate the header when the format changes

The drift is only possible because appending never revisits the header. Whenever the
live index's version is recognised but older than current, the append path migrates it —
staged, verified, renamed, as §12.7 already does — rather than appending a new-format row
under an old-format header.


## 22. Navigation pass (v5)

Design with 1:1 mocks: `docs/golf/design/navigation-ux.html`. Owner-approved.

### 22.1 The main menu is horizontal tiles

New round / History / Trends is a small, fixed set. A vertical list is built for an
unknown number of items; with three or four it wastes the screen and puts the last
destination a scroll away.

Tiles across the top, moved between with Left/Right, so **every destination is
visible and one Confirm away**.

> **Amended by §25.3 (v6):** the set is now four — Tips joins as a fourth tile. The
> reasoning was never the count; it was that the set is small, fixed, and fully visible
> at once. Four tiles at 118 px each still satisfy that. Four is the ceiling: a fifth
> would force awkward label wrapping, and that is the point at which the shape should
> change — a 2×2 grid, or scrolling tiles — rather than being squeezed.

Beneath the tiles sits a **detail panel describing the focused tile** — the last round's
course and score under New round, the recorded round count under Trends, the saved note
count under Tips. Going horizontal frees most of the panel; the detail is what that space
buys, and without it the change is only a rearrangement.

The Confirm hint follows the tile: **Start** for New round, **Open** for the review
screens and Tips, so the button names its own effect.

### 22.2 Course rows carry par, holes and tees

The vertical list stays — the owner can see every course at once, which is the point.
What it lacked was content: a course was a bare name.

Each row now shows the name, its hole count and available tees, and **par as a figure on
the right**. Four courses still fit without scrolling. A par-free course shows an em dash,
never a zero, matching §18.1 and the card.

### 22.3 Back returns; Confirm starts

On the roster, Back currently tees off. It is the only Back in the app that goes forwards,
and that — not its label — is why it reads as confusing.

| Button | Action |
| --- | --- |
| **Back** | returns to the player count |
| **Confirm** | starts the round, hinted as **Start** |

Renaming Back to *Complete* was considered and rejected: it leaves one button doing two
unrelated jobs, and a button called Complete that moves backwards is its own puzzle.
§16.3 already made the roster a review step where every player is playable, so there is
nothing to complete — only "go back" and "start".

### 22.4 Player pickers list only players who have rounds

History and Trends share a picker that draws all four slots, disabling absent ones with
*No rounds*. On a single-user device three of four rows are permanent dead ends.

`publishPlayers()` already computes `presentMask` from the index and then draws every row
anyway. **Emit rows only for present slots**, and give each a round count, which is what
the owner would want to know before opening it.

**The empty case needs a real state.** If no player has rounds, filtering leaves nothing
to show, and a blank screen is not an answer. It must also stay distinguishable from the
existing load-failure message: *"no rounds yet"* and *"couldn't read your rounds"* call
for different reactions.


## 23. Header overlap, Power as Confirm, and a smaller detail box (v5.1)

### 23.1 Bug: the right-hand header label overlaps the battery

`golfui::drawHeader` draws the battery at `rect.y` — the top of the band — while the
manual right-label path draws at `rect.bottom() - borderWidth - spaceSm - labelHeight`,
the bottom. The two are **stacked vertically**, which the upstream book header had room
for. §16.1 fixed the golf header at 46 px, and the stack no longer fits.

Every screen passing a right label is affected, not only the two the owner noticed:

| Screen | Right label |
| --- | --- |
| Scorecard | course name |
| History | player label |
| History round menu | round status |
| Hole review | round status |
| Trends | player label |
| Scoring | clock, once the clock is set |

Home and Message pass `nullptr` and are unaffected.

**The label sits beside the battery, not below it.** Reserve width for both in a single
row, and shorten the label rather than let it collide. The 46 px header is correct and
does not change; the two-row assumption inside `drawHeader` is what was wrong.

### 23.2 Short-press Power confirms — except while scoring

`PWR_CONFIRM` already exists as a `SHORT_PWRBTN` setting, and `wasPressed`/`wasReleased`
already fold `wasPowerConfirmClick()` into `Button::Confirm`. It is unreachable on the X4
only because `wasPowerConfirmClick()` sits behind `#if FREEINK_CAP_TOUCH` and additionally
tests `gpio.hasTouch()`. The X4 has no touch, so the feature compiles out.

Make it available on non-touch boards.

**The scoring screen keeps Power for field cycling.** §12.6 gives Power the field-cycling
job so scoring is one-handed, and the owner has confirmed he wants that kept. Without care
a single Power press would both cycle the field and open the penalty picker, because
`powerCyclesField()` returns true on X4 while `Button::Confirm` would also fire.

Scoring must therefore be able to tell a Confirm that came from Power from one that came
from the front button, and act only on the front button. Every other screen treats them
identically. Solve it once, in the input layer, rather than by having each activity guess.

### 23.3 The side rocker also moves the main menu

The main menu tiles move with Left/Right. Up/Down on the side rocker moves them too — on
this hardware people reach for whichever is under the thumb, the same reasoning §16.3
applied to the player count. Left/Right keeps working.

### 23.4 The detail box shrinks to its content

The panel under the tiles was sized to fill the space going horizontal freed, before it
was known how little text lands in it. It should be as tall as its content needs and no
taller. The tiles keep their size; the space returns to the panel background rather than
to an empty box.


## 24. UX review findings (v5.2)

Full review with evidence: `docs/golf/design/ux-review.html`.

### 24.1 Finishing a round shows the round

`GolfRoundMenuActivity::completeAction()` archives the round and calls `openGolfHome()`.
The owner lands on the menu with no score, no to-par, and no acknowledgement — the one
place the app is worse than the paper card it replaces, since on paper you total the
columns and see the number.

`GolfRoundSummaryActivity` already renders score, to-par, putts, the bucket split and
penalties, and is reachable only through History → player → round → summary: four presses
after the fact, for a screen whose moment is the second the round ends.

**Show it on finish.** Back from it goes to the main menu exactly as `openGolfHome()` does
today, so nothing downstream moves. This is a routing change against an existing, tested
screen.

An archive failure still shows its error and keeps the round open (§20). Only the success
path changes.

### 24.2 No footer prints the same label twice

Four screens label two cells identically:

| Screen | Footer today |
| --- | --- |
| Scorecard | `Back · Next tab · Prev tab · Next tab` |
| Statistics | `Back · Back · — · —` |
| Trends | `Back · Back · — · —` |
| Round summary | `Back · Back · — · —` |

A footer exists to say what each button does; a repeated word leaves one of the two
unexplained. On the card, Confirm and Right are both "Next tab" **and do the same thing**.

Letting either button exit stays — that is forgiving and worth keeping. Stop *advertising*
the duplicate: leave the Confirm cell blank where it merely mirrors Back.

### 24.3 One vocabulary for one gesture

| Screen | Open | Move | Back |
| --- | --- | --- | --- |
| Choose a course | Select | Up / Down | « Back |
| Round menu (in play) | Select | Up / Down | « Back |
| History | Select | **Prev / Next** | Back |
| History round menu | Select | Up / Down | Back |
| Player picker | **Open** | **Prev / Next** | Back |

Standardise on **Up / Down** for vertical lists, **Select** for opening a row, and one
spelling of Back. Reserve *Prev / Next* for genuinely horizontal movement — the main menu
tiles and hole review, where it is already correct.

### 24.4 Retire the duplicate string keys

`STR_GOLF_BUTTON_UP`, `STR_GOLF_BUTTON_DOWN` and `STR_GOLF_BUTTON_SELECT` carry values
identical to upstream's `STR_DIR_UP`, `STR_DIR_DOWN` and `STR_SELECT`. Each duplicate is a
second place a translator must find and a second place the two can drift apart. §24.3
settles on the upstream wording, so the golf copies go.

`STR_GOLF_BUTTON_BACK` ("Back") is **not** a duplicate — upstream's `STR_BACK` is
"« Back". Whichever spelling §24.3 chooses, retire the other key rather than leaving both.


## 25. Tips (v6)

Design with 1:1 mocks: `docs/golf/design/tips.html`. Icon choices rendered:
`docs/golf/design/tile-icons.html`.

### 25.1 Notes are plain text files the owner writes

Tips live at `/golf/tips/*.txt`, discovered by scanning the directory the way
`/golf/courses` already is. Plain text because the owner is the author: written in any
editor, dropped on the card, visible on the device. No schema, no build step, and no
on-device editor to operate with seven buttons.

Four rules:

1. The **first line is the note's title**, shown in the list.
2. A **blank line starts a new section**, and each section is one screen.
3. A section's **first line is its heading**.
4. Lines beginning `•` or `-` are bullets; anything else is a plain paragraph line.

The owner's first note is committed at `docs/golf/examples/tips/slope-strategy.txt` —
2,152 bytes, 9 sections, 37 bullets.

### 25.2 A note pages by section, never by scrolled screenful

Slope Strategy is nine named lie conditions, not prose. On the course the owner is not
reading it, he is looking one condition up. So the page unit is the **section**: one per
screen, heading at top, bullets beneath, a position counter at the bottom.

No bullet is ever split across a page break, and every screen is a complete thought.

Body text is set larger than anywhere else in the app — this is read outdoors, at arm's
length, in sun, possibly with gloves.

**A section that overflows its screen is marked, never silently truncated.** A note that
quietly drops a line is worse than one that admits it.

**Only the current section is held in RAM.** With 380 KB the app cannot assume a tips
folder is small, and a round in progress must never lose memory to a note being read.

### 25.3 Reached from the main menu and mid-round

Tips is a fourth main-menu tile and a fourth round-menu item, reaching the same two
screens — one implementation, one thing to learn.

**§22.1's claim that the destination set is fixed at three is superseded.** The reasoning
was never the number; it was that the set is small, fixed, and fully visible at once. Four
tiles at 118 px each still satisfy that, and every label clears its width.

Four is the ceiling. A fifth would leave 94 px and force awkward wrapping; that is the
point at which the shape should change — a 2×2 grid, or scrolling tiles — rather than
being squeezed.

### 25.4 The tiles get icons

The tiles are text-only today because the v5 brief called the mock glyphs placeholders the
layout did not depend on. They should carry icons.

Generated through the existing pipeline — `src/components/icons/listIcons.manifest` plus
`gen_icons.py` — so they match the stroke weight and grid of every other icon in the app:

| Tile | Lucide icon |
| --- | --- |
| New round | `land-plot` |
| History | `scroll-text` |
| Trends | `trending-up` |
| Tips | `lightbulb` |

The Lucide SVGs are not vendored in the repo or the SDK; the generator takes a `--svgdir`
pointing at a Lucide checkout. The generated header is committed, so Lucide is a
generation-time dependency only — nobody building this firmware later needs it.

## 26. Course map on a MENU long-press (v6.1)

The scoring footer's four-button budget is already full, and §24.2 forbids a duplicate
label for a second action. Holding **MENU for 500 ms** therefore opens the current hole's
course map without adding another footer cell. A short MENU press keeps opening the round
menu, and the suppressed release after a long-press cannot open both screens.

Maps are owner-supplied SD files at `/golf/maps/<slug>/hole-<N>.bmp`. `<slug>` is
`golfSlug(courseName)` and `<N>` is the one-based hole number. The slugger intentionally
strips non-ASCII text, so an entirely non-ASCII course name uses the shared `course`
fallback and can collide with another such course in v1.

A missing map is normal and renders a plain message with Back. A present image that cannot
be read renders a distinct failure message. V1 accepts 8-bit grayscale BMP maps, which
scale down to fit the map body and remain centered when smaller than it.

The map activity is read-only: it receives copied course and hole identity, never mutates
the round, and Back returns to scoring on the same hole and player.

## 27. Append-only completed-round recovery copies (v6.2)

Every completed round is written and verified twice before its rows are published to
`/golf/rounds/index.csv`: the normal archive at `/golf/rounds/<filename>.json` and an
identical recovery copy at `/golf-backup/rounds/<filename>.json`. The backup directory is
outside `/golf` so deleting or replacing the primary golf directory does not remove it.

Both files use the same sequence-numbered filename and v4 payload. Filename collision
checks cover both directories, and either write or verification failure rolls the
uncommitted pair back while `/golf/state.json` remains resumable. Once the index append is
committed, both JSON files are authoritative recovery evidence.

History deletion removes the index rows and primary JSON only. The backup is append-only;
it is restored or purged only by an explicit recovery workflow. It deliberately has no
second index because the primary index can be rebuilt by scanning verified JSON files.

This protects against accidental deletion and isolated file damage, not failure or
formatting of the SD card itself. A true backup still requires copying `/golf-backup` to
another physical device.

### 27.1 Restoring from the backup

The firmware never reads `/golf-backup` on its own; restoring is a manual step the owner
performs off the device, then the normal index recovery takes over:

1. Pull the SD card and, on a computer, copy every file from `/golf-backup/rounds/` into
   `/golf/rounds/`, creating `/golf/rounds/` first if it is missing. Existing files with
   the same name may be overwritten — the payloads are identical.
2. If `/golf/rounds/index.csv` is present but stale or damaged, delete it. A correct
   `index.csv` is safe to keep.
3. Reinsert the card and open the golf app. With `index.csv` absent, §21.3's rebuild
   scans the round JSON files and regenerates it; History then shows the restored rounds.

A round the owner deliberately deleted from History reappears if its backup copy is
copied back in step 1 — the backup has no record of the deletion. Remove that round's
JSON from `/golf/rounds/` again (and from `/golf-backup/rounds/` if the deletion should
be permanent) before step 3.

To reclaim space, `/golf-backup` can be deleted wholesale at any time; the next completed
round recreates it.

## 28. Clubhouse Home, seasonal artwork and quotes

In the **X4 Pro Golf** build, CrossPoint Reader Home opens with Scorecard
selected. The whole seasonal print and its Scorecard bar are one target.
They open the Golf dashboard, including its existing edit and recovery paths.
When a saved live round loads successfully, a separate **Resume round** bar
shows its current hole and the active player's gross score, with the score
relative to par when known. It rechecks the round before resuming.
An archived round, pending edit or unreadable file is never a live shortcut.

Browse Files and Library sit above File Transfer and Settings. The optional
Plugins or OPDS action occupies a full row between them. In landscape the
grid moves beside Scorecard. Hardware buttons and vertical swipes follow the
same order as the visible targets. Returning from a reader tool restores
that tool's focus. Back still opens the last available book, without showing a
cover or Continue Reading row. If the Clubhouse host cannot be allocated the
existing Golf list is used. Button-only X4 and non-Golf builds keep their Home.

**Settings → Display → Golf artwork**
uses the standard settings store (`golfMajorTheme`): 0 Automatic (default),
1 The Masters, 2 PGA Championship, 3 U.S. Open, 4 The Open, 5 Rotate.
Rotate cycles the four original illustrations on fresh entries from a random
starting position on reader Home, without a caption. Opening the Golf dashboard
does not advance it again. A fixed selection follows only that major.

Automatic follows the nearest day of the Thursday–Sunday championship, with
ties going to the next event. The offline schedule projects final Sundays on
or after April 8, May 17, June 15 and July 17, except The Open on August 6,
2028. Keep these anchors aligned with `ios/ScorecardCore/Sources/ScorecardCore/Engine/GolfMajor.swift`.
After Sunday, the caption counts down to the selected major's next edition
even if the nearest major has not yet changed. Starting seven days before
opening Thursday, a tournament photograph and laurel crest replace the print.
During play, a round label replaces the countdown.

Both Home screens read the same local date as round setup. Before 2021 or without a
valid date, Automatic rotates and fixed choices show their original artwork,
both without dates. While Home is open it checks the day every 30 seconds
except in Rotate, requesting a repaint only when the date changes.
Reader Home uses the native 400 × 224 image. The Golf dashboard keeps the
48-pixel crest and countdown below the detail box instead of repeating the
scene. The two caption lines take priority when space is short. The dashboard
crest has no touch action and takes no space from controls.
The optional [sleep prints](assets/README.md) use the existing SD wallpaper
mechanism and are independent of this rotation.

### Quotes on the Golf dashboard

On X4 Pro, a quote and its optional author appear above the major countdown.
In landscape they share a column beside the detail box. The countdown takes
priority over a quote that cannot fit, and the crest may be omitted when
space is tight. Rotate and an unset clock still allow quotes without dates.
The button-only build keeps its quote below the detail box. Quotes have no
border, fill or touch action.

Quotes live at `/golf/quotes.txt` as plain UTF-8 records separated by blank lines. A
record's last line is the author and every preceding line is quote text joined with single
spaces; a one-line record is an unattributed quote. Leading and trailing line whitespace
is ignored, and both LF and CRLF are accepted. This blank-separated, owner-editable format
is deliberately kin to the Tips format in §25.1.

`GolfHomeActivity::onEnter()` streams the file once and chooses one record with a one-item
reservoir sample, so every menu entry makes a fresh pick without loading the file or an
index into RAM. A missing, unreadable, or empty file simply omits the quote;
it does not hide the major countdown.

The parser uses fixed buffers only. Quote text is capped at 239 bytes plus its NUL and the
author at 63 bytes plus its NUL; longer input is truncated safely. The quote is decorative,
does not change while the menu remains open, and appears only on the Golf dashboard.

## 29. History absorbs Trends behind a player-scoped chooser (v6.4)

`Trends` is no longer its own main-menu tile. `GolfHomeActivity::Destination` drops the
`Trends` value; the tile row is `New round / History / Tips` until §30 adds a fourth tile.
`History` is the only door left to both destinations, reached through one extra screen
after the existing player picker.

`GolfPlayerSelectActivity` loses the `Mode` parameter it used to take at construction —
there was never more than one reason to reach it once `Trends` stopped opening it directly.
Its header is unconditionally `tr(STR_GOLF_HISTORY)` now. Picking a player no longer opens
`GolfHistoryActivity` or `GolfTrendsActivity` directly; it opens a new
`GolfHistoryChoiceActivity(renderer, mappedInput, slot, playerName)`, a two-row list headed
by that player's label (the same `golfFormatPlayerLabel`/`STR_GOLF_PLAYER_LABEL_FORMAT`
convention every other per-player screen already uses). Row one, `tr(STR_GOLF_TRENDS)`,
opens `GolfTrendsActivity`; row two, the new `tr(STR_GOLF_ROUNDS)`, opens
`GolfHistoryActivity`. Both are constructed with the exact `(slot, playerName)` pair the
player picker already resolved, and Back from either returns to this chooser.

Neither destination screen changed: `GolfHistoryActivity` and `GolfTrendsActivity` keep
their existing constructors, content, and behavior untouched. This is purely an
activity-graph simplification — one tile and one extra list screen replacing two
tiles — done ahead of a fourth main-menu tile (§30) that needs the slot `Trends` used to
occupy.

## 30. Course Map on the main menu (v6.5)

`GolfHomeActivity::Destination` gains `CourseMap`, third of four: New round / History /
Course Map / Tips. Its icon is Lucide `map`
(`src/components/icons/golfTileIcons.manifest`). Unlike every other tile, picking it never
touches `state.json` or starts a round — it is a read-only reference browser, reachable
with no round in progress and without disturbing one that is.

### 30.1 Two new screens, one shared image pipeline

`GolfCourseMapListActivity` lists every known course by **name**, built-ins first then SD
courses alphabetical (the existing `golfCourseSortsBefore` order, same as
`GolfSetupActivity`'s picker) — except a course split across two tee files collapses to one
row instead of two (§30.2). Picking a row opens `GolfCourseMapBrowserActivity`, which pages
one hole at a time with Prev/Next (front Left/Right or the side rocker, same convention as
`GolfHoleReviewActivity`), showing:

- **Header:** the course name.
- **Hole band:** the hole number as a large digit (`golfDrawLargeNumber`, matching
  `GolfScoringActivity::drawHoleBand`'s treatment), `PAR n`, and yardage for every tee that
  has yardage data for that hole, e.g. "Blue 325 YD · White 310 YD"
  (`STR_GOLF_TEE_YARDS_FORMAT` / `STR_GOLF_TEE_YARDS_JOIN_FORMAT`). A tee with no yardage
  data is omitted from the line rather than shown blank; the whole line is omitted if
  neither tee has yardage.
- **Body:** the course-map image, same source and pipeline as §26's in-round screen.

Back from the browser returns to the course list (not Home), so another course can be
browsed without returning to the main menu; Back from the list returns to Home.

Both screens are read-only: neither ever calls `openGolfPlayerSetup`, writes `state.json`,
or otherwise touches a `GolfRound`. `GolfCourseMapBrowserActivity` never has a `GolfRound`
in scope at all — it is driven entirely by a resolved `GolfCourseTeeSet` (§30.2), not a
live round's hole/holeCount/courseName the way §26's screen is.

§26's `GolfCourseMapActivity` (the MENU-long-press glance screen reached mid-round) is
unchanged in behavior — no paging, no info band, still driven by the live round. What
changed is internal: the `/golf/maps/<slug>/hole-<N>.bmp` resolve-load-and-render sequence
(BMP open/parse, then the `displayGrayscaleBase`/LSB/MSB/`displayGrayBuffer` grayscale
pass) moved out of `GolfCourseMapActivity` into a shared function,
`golfRenderCourseMapImage()` (`GolfCourseMapImage.h/.cpp`), returning
`Rendered`/`Missing`/`LoadFailed` instead of drawing a message itself. Both screens draw
their own chrome and their own missing/load-failed text
(`STR_GOLF_MAP_MISSING`/`STR_GOLF_MAP_LOAD_FAILED`) around it. Chrome must be drawn into
the framebuffer *before* calling the shared function on a path that might succeed: the
grayscale base pass captures whatever is already in the framebuffer, so a caller that drew
its header/footer first gets them baked into the displayed image for free; a caller that
draws them afterward would lose them to the grayscale passes' intermediate `clearScreen()`
calls.

### 30.2 The multi-tee data reality: two tees are usually two files

A `GolfCourse` struct holds one tee's data (`docs/golf/examples/sanyang-suzhou.json` /
`-white.json` are the concrete example: same `name`, different `tees`/`yards`). Before this
section, the only place two tees resolved off one course row was a hardcoded special case
for the built-in Sanyang course (`golfResolveBuiltInTeeYardages`); any SD course an owner
splits into two tee files the normal way showed as two unrelated-looking rows, each with
only its own tee's yardage.

`CourseStore::resolveAllTees(courseName, result)` generalizes this: it scans every
enumerated course file (built-ins + SD) for a matching `courseName` and resolves Blue and
White independently via the existing `CourseStore::resolveTee()`, against whichever file
actually carries each tee. The result is a `GolfCourseTeeSet` — `primary`/`primaryFile` from
the first matching file (holeCount/par/si should agree across a course's tee files; if they
don't, the primary is trusted rather than reconciled), plus `blue`/`white`
`GolfTeeResolution`s and `hasBlue`/`hasWhite` flags. The built-in Sanyang special case still
resolves through this same path — `resolveTee()` already knows about it — so
`resolveAllTees()` needed no special-casing of its own.

The SD-scanning part (`CourseStore::enumerate()` + `load()`) is not host-testable (it needs
`HalStorage`), so the merge itself is factored out as a pure function,
`golfResolveAllTeesFrom()` (`CourseOrder.h/.cpp`, alongside `golfCourseSortsBefore` — the
existing home for course-list logic that takes already-loaded `(GolfCourseFile,
GolfCourse)` pairs rather than touching SD directly). `CourseStore::resolveAllTees()` is a
thin SD-enumerating wrapper around it. `test/golf_course_order/` covers the merge directly:
two SD tee files sharing a name resolve both tees; a lone file resolves only its own tee;
the built-in Sanyang course still resolves both through this path; a non-matching name
resolves nothing.

`GolfCourseMapListActivity` uses this same generalization for its own row dedup: after
loading and sorting every course file exactly as `GolfSetupActivity` does, adjacent entries
sharing a `courseName` (guaranteed contiguous by the sort's comparator, since equal-name
entries are one equivalence class under `golfCourseSortsBefore`) collapse into a single row,
whose subtitle comes from `golfResolveAllTeesFrom()` instead of a single file's
`resolveTee()`. **`GolfSetupActivity`'s new-round course picker is deliberately unchanged**
— it still lists one row per file, since starting a round needs one concrete tee's
selection, not a merged view.


## 31. Fairway hit, and the two "in regulation" figures (v5)

*Added 2026-09-06. Design and UI mock approved by the owner
(`docs/golf/design/fairway-hit.html`).*

The hole-by-hole screen records one more thing about the tee shot on a two-shot-or-longer
hole: **did it find the fairway.** From that plus data the round already stores, the device
derives **greens in regulation**, and both figures — fairways in regulation and greens in
regulation — reach the trends screen and the phone report.

### 31.1 What a fairway hit is

A per-hole boolean on the current player: the tee shot on this hole came to rest in the
fairway. It is **not** a stroke, **not** a penalty, and it is in none of the score, `THRU`,
`HOLE`, `TOTAL` or `PENALTY +N` formulas. It is the one genuinely new datum the golfer
enters; everything else in this section is computed from it and from what was already there.

### 31.2 The "Mark" sheet replaces the "Penalty" sheet

The Confirm-opens-a-sheet flow from §12.1 / §12.6 is unchanged in mechanism. What changes:

* The footer cell and the sheet title are **`Mark`**, not `Penalty` / `ADD PENALTY`
  (`STR_GOLF_PENALTY` stays as the `PENALTY +N` band's word; the button and title get their
  own strings). The sheet now records a good outcome, so "penalty" is the wrong noun.
* **The sheet does not open while `Putts` is the focused field.** You cannot hit a hazard or
  go OB with a putt. Footer cell 2 is blank there and the open gesture is a no-op — Power
  still cycles the field and the rocker still counts, so §12.6's "never stuck" guarantee
  holds. `golfAppendPenalty` also rejects `field == Putts` outright now; the read and
  `Down`-remove paths for any pre-existing `Putts` markers stay, only entry is closed.
* On `Inside 100`, and on `To Score Zone` for a par 3, the sheet is exactly as before —
  **Hazard**, **OB**.
* On `To Score Zone` for a **par 4 or par 5**, a third row appears: **Fairway hit**. On a
  **par-free course** (no usable par data, `golfHasPar()` false) the third row appears on
  **every** `To Score Zone` hole — the device can't tell a par 3 from a par 5 and trusts the
  golfer not to tick it on a one-shotter.
* The Fairway hit row is a **checkbox**, not an add action. It shows the hole's current
  state and `Confirm` toggles the bit. Hazard and OB stay counters (you can take two). The
  checkbox is the **only** way to clear the bit — `Down` on the score-zone field stays
  strictly about strokes and penalty markers (§12.4).
* **The sheet footer is two cells, for real.** §13.3 already specified two cells, but the
  theme still paints an empty rounded pill where cells 3–4 would be. A two-cell footer mode
  (drawing only the left hint group) removes it. The side rocker still moves the sheet's
  highlight, unlabelled — §13.2/§13.3's rule is that a footer cell is a promise about a
  *front* button.

### 31.3 The marker is an icon

Beside the `To Score Zone` number, a fairway hit shows as **Lucide `circle-check`**
(`src/components/icons/golfTileIcons.manifest`, generated at 16 px for the field and 24 px
for the sheet's tag column). Not a letter: an `F` among `H` and `OB` reads as a grade or a
*false*. The icon draws left of any `H` / `OB` letters on that field — good news first, and
it is the tee shot. Nowhere else: not in the `PENALTY +N` band (that surfaces penalty
strokes, of which a fairway hit adds none), and not as a nine-strip superscript (that flags
a score inflated by a penalty).

### 31.4 Green in regulation is derived, not entered

A green is reached in regulation when the strokes to get there are at most `par - 2` — 1 on
a par 3, 2 on a par 4, 3 on a par 5.

```
strokesToGreen = golfHoleScore(round, score, hole) - score.putts[hole]
GIR            = hole entered && par 3..5 known && strokesToGreen <= par - 2
```

`golfHoleScore` is `in100 + out100 + penaltyStrokes`; `putts` is the count of strokes on
the green (a subset of `in100`, per §12.2). Subtracting it leaves exactly the strokes it
took to arrive — tee shot, recoveries and penalty drops included. A chip-in counts (0
putts, score already `<= par - 2`); a missed green scrambled to par does not. A par-free
hole has no GIR.

New helpers in `GolfStats` (host-testable, pure): `golfGreenInRegulation(round, score,
hole)`, `golfGreensInRegulation(round, score)` (count over entered par-3..5 holes),
`golfGreensEligible(round, score)` (denominator: entered holes with a known par),
`golfFairwaysHit(round, score)` (count of set bits over entered holes),
`golfFairwaysEligible(round, score)` (entered par-4/5 holes; on a par-free course, 0 — see
31.7).

### 31.5 Storage: a dedicated bit, not a fourth penalty kind

`GolfPlayerScore` gains `uint8_t fairwayHit[3]` — bit `hole` set means the tee shot found
the fairway. Packed for the same reason the penalty nibbles are (repeated per player,
serialized every flush). It is **not** a fourth `GolfPenaltyKind`: the penalty nibble's one
spare bit (`0x08`) is the corrupt-event sentinel in both `golfUnpackPenaltyEvent` and
`golfReadJsonPenalties`, and a kind that set it would be indistinguishable from a damaged
penalty to an older build.

`sizeof(GolfPlayerScore)` goes 144 → 147, `GolfPlayer` 206 → 210, `GolfRound` 906 → 922
(`GolfPlayer` and `GolfRound` keep 2-byte alignment, so their sizes round up past the
+3 the new array adds). Accessors: `golfFairwayHit(score, hole)`,
`golfSetFairwayHit(score, hole, bool)`, `golfFairwayHitsForRound(score, holeCount)` live
next to the penalty accessors in `GolfPenalty.{h,cpp}`. Seeding (§13.1) still
runs before the toggle, exactly as every mutation path must — a hole whose only recorded
event is a fairway hit is legal (unlike a penalty, §12.1, it adds no shot), and seeding
stores it at its par preview.

### 31.6 File format v5

*The round file / `state.json` are at `"v": 4` and `index.csv` at its current
`playerSlot`/`playerName` header (`golfIndexHeaderVersion` calls it `V4`). Both go to **5**
together.*

**Round file and `state.json`: `"v": 5`.** Each player object gains `"fairways"`: an
18-element `0`/`1` array, written zero-filled for disabled slots like the other per-hole
arrays. `golfDecodeRoundJson` accepts 2, 3, 4 and 5, and reads the `fairways` array on the
v5 path only; a v2/v3/v4 round reads with every `fairwayHit` bit clear and upgrades on next
write. v1 stays rejected. `golfCheckRound` / the player column-length struct gain a
`fairways` length the same way `penalties` has one.

**`index.csv`: v5 header**, gaining four columns before `file`:

```
date,course,holes,playerSlot,playerName,strokes,par,putts,in100,out100,hazards,obs,fairways,fairwayHoles,gir,girHoles,file
```

* `fairways` / `fairwayHoles` — FIR numerator and denominator for that player's round.
* `gir` / `girHoles` — GIR numerator and denominator.

Empty in any of the four means **not recorded** (the round predates this feature); trends
must exclude such a row from that figure, never read the blank as zero — the same rule
§12.7 set for `hazards`/`obs`. As with penalties, a `fairways`/`fairwayHoles` pair must be
both-empty or both-present; likewise `gir`/`girHoles`.

**Migration** follows §12.7 exactly: detect the old header, write `index.csv.new` with the
v5 header and every existing row widened with four empty fields, verify the row count, then
the two renames. `GolfIndexVersion` gains `V5`, and `GOLF_INDEX_HEADER` becomes the v5
string; the migrator's `requireV4` flag and every signature naming it become `requireV5`
(it is a "must already be the current shape" flag, not a literal 4). `GolfIndexRow` gains
the four `uint16_t` fields; re-check `sizeof(GolfIndexRow) <= 160`.

**Backfill on rebuild.** `RoundArchive`'s full index rebuild already opens every round
file, so it computes and writes `gir`/`girHoles` for *all* rebuilt rows — GIR needs no
stored input. `fairways`/`fairwayHoles` are written from the round only when that round is
v5+ (has the array); a rebuilt v4 round leaves them blank. The one-line migration does not
open round files, so it leaves all four blank; a subsequent rebuild fills the GIR pair.

### 31.7 Trends and the phone report

**Trends.** `GolfTrendStats` gains `firPercentTenths`, `girPercentTenths` and a
`regulationRounds` count:

```
girPercentTenths = 1000 * sum(gir)      / sum(girHoles)
firPercentTenths = 1000 * sum(fairways) / sum(fairwayHoles)
  folded over eligible complete rounds where that denominator was recorded and > 0
  each shown only when regulationRounds >= 2   (mirrors enoughMixRounds())
```

They render as two more percentages beside the existing long / short / putting / penalty
mix. **Par-free rounds contribute to neither** — `fairwayHoles`/`girHoles` are 0 or blank
for them, so the fold skips them by the "denominator > 0" rule with no special-casing.
§12.8's denominator discipline is why the denominators are stored per row rather than
recomputed from `holes`.

**Phone report** (`GolfRoundExport`). Per hole: `fairway` and `gir`, each
`true`/`false`/`null` (`null` = not applicable: `fairway` on a par 3, `gir` on a par-free
hole). Round summary: `fairways_hit` / `fairway_holes` / `fir_pct` and `greens_in_reg` /
`gir_holes` / `gir_pct`. The FIR fields sit behind a `fairwaysRecorded` gate on
`GolfExportData` (mirroring `penaltiesRecorded`); GIR is emitted for **any** round with par
data, old ones included, because it is computed. New `GolfExportLabel` enum entries and
writer lines in all four formats (text / CSV / JSON / HTML).

### 31.8 Build order

Four tasks, reviewed and committed in sequence:

1. **`fairwayHit` storage + round/`state.json` v5 + the `GolfStats` GIR/FIR helpers.** Host
   tests: the GIR arithmetic (the three worked cases in the mock plus par-3 / par-5 /
   chip-in / penalty / par-free edges), the bitmask accessors, v5 round JSON round-trips,
   v2/v3/v4 read-compat.
2. **`index.csv` v5** — the four columns, `GolfIndexRow`, format/parse, `golfMakeIndexRow`,
   the `V4`→`V5` migrator rename, `GolfHistory` reads, rebuild backfill. Host tests: the
   migration transaction, mixed-version tolerance, backfill.
3. **The Mark sheet** — rename, `Putts` suppression, the checkbox row, the two-cell footer,
   the `circle-check` icon asset and its draw on the score-zone field.
4. **Trends + phone report** — `GolfTrendStats` fields and fold, the trends UI rows,
   `GolfRoundExport` per-hole and summary fields.


## 32. Tees are free-form names, not a two-value enum (v6)

*Added 2026-09-08. Owner chose the general model over a fixed four-colour enum after all
four Sanyang tees (Black / Blue / White / Red) were transcribed from baigolf.com course
533.*

`TeeSelection { NotPlay, Blue, White }` cannot hold the three-to-five tees a real course
carries. Replace it with a **short free-form string** on the player.

### 32.1 The data

`GolfPlayer` gains `char tee[GOLF_TEE_CAPACITY]` (`GOLF_TEE_CAPACITY = 12`) in place of the
`TeeSelection tee` byte. An **empty string is the "did not play" sentinel** — the role
`TeeSelection::NotPlay` had. `golfPlayerIsEnabled(player)` becomes `player.tee[0] != '\0'`.

`sizeof(GolfPlayer)` and `sizeof(GolfRound)` grow by the added bytes (11 per player after
alignment, ~44 to the round); the `static_assert`s move to the real numbers. The tee
string is single-line, non-comma, valid UTF-8, 1..11 bytes — validated exactly like a
player name, just shorter.

`TeeSelection`, `golfTeeSelectionToken`, `golfParseTeeSelection`, `golfLegacyTeeSelection`
are removed. `golfInitializeLegacyRound` writes the legacy tee string directly (`"White"`
or `"Blue"`).

### 32.2 Course files and resolution

A course file's `"tees"` field is already a free-form string (`"Blue"`, `"White"`, now
`"Black"`, `"Red"`, or anything). No course-file change.

`CourseStore::resolveTee(file, course, teeName, resolved)` takes a `const char*` tee name
and matches it case-sensitively against the file's `tees` string.
`CourseStore::defaultTee` returns the **first** tee name of the course's file set in the
existing sort order (was: Blue, then White).

`GolfCourseTeeSet` (§30.2) drops `blue`/`white`/`hasBlue`/`hasWhite` for a **list**:
`GolfCourseTee tees[GOLF_MAX_TEES]` (`GOLF_MAX_TEES = 6`) each `{ char name[12];
GolfTeeResolution resolution; }`, plus `uint8_t teeCount`. `resolveAllTees` /
`golfResolveAllTeesFrom` fill the list from every course file sharing the name, in file
order, deduping by tee name.

`CourseBuiltIns.h`: the built-in Sanyang keeps **Blue** (primary array) and **White**
(`SANYANG_WHITE_YARDS`); Black and Red are SD-file-only. `golfResolveBuiltInTeeYardages`
keys on the tee string. `golfResolveTeeCourse` matches `course.tees` / the built-in tee
strings directly — no enum mapping.

### 32.3 The pickers become dynamic

* **`GolfSetupActivity`** (new-round course list) — the course-row subtitle lists the
  course's tee names joined with `STR_GOLF_TEE_PAIR_FORMAT` / a new join for 3+
  (`"A · B · C"`), from `golfResolveAllTeesFrom`.
* **`GolfPlayerSetupActivity`** — the tee panel lists the course's tees, up to
  `GOLF_MAX_TEES`, with the player's current choice selected. Each player's
  choice is independent. A course with one tee shows its name without a picker.
* **`GolfCourseMapBrowserActivity`** (§30.1) — the yardage line already iterates "every tee
  that has yardage"; it now iterates the `GolfCourseTeeSet` list instead of the blue/white
  pair, so Black and Red show for Sanyang.

### 32.4 Everywhere the tee is displayed or exported

`GolfStatisticsActivity::teeLabel`, `GolfHoleReviewActivity`, `GolfHistoryRoundMenuActivity`,
`GolfCourseMapListActivity`, `GolfRoundExport` (the tee token, already a string) all read
`player.tee` as the string directly. `STR_GOLF_BLUE` / `STR_GOLF_WHITE` stay as UI strings
for the built-in course's tees but are no longer special — an SD course's `"Championship"`
tee just prints `Championship`.

### 32.5 File format v6

Round file and `state.json` bump to `"v": 6`. The player object's `"tee"` field is
**unchanged in shape** — it was already the string `"Blue"` / `"White"`. What changes is
that new files may carry any tee name, so an older build must not read them: a v2..v5 file
still loads (its `"tee"` string copies straight in; a legacy `"tees"` doc-level field maps
as before), a v6 file is rejected by pre-v6 firmware. `golfDecodeRoundJson` /
`golfCheckRound` accept 2..6. **`index.csv` does not store the tee and does not change** —
no index migration, no `GolfIndexVersion` bump.

`RoundArchive::writeCompletedRound` writes `"v":6` and the tee string per player.

### 32.6 Read-compat

Every archived v2..v5 round and any resumable v5 `state.json` loads unchanged — the tee
was always serialised as a string. A round whose stored tee name matches no tee in the
current course file set still loads for review; only *starting* or *resuming* scoring
needs a resolvable tee, and `CourseStore::resolveTee` failing there is handled as it is
today (`LOG_ERR` + fall back to the course default).

### 32.7 The pre-selected default tee (added 2026-09-08)

When `GolfPlayerSetupActivity` opens a new round, the tee it starts every enabled player
on is chosen from the resolved `GolfCourseTeeSet`, not just `tees[0]`: **`"Blue"` if the
set contains a tee named `"Blue"`, otherwise `"White"` if present, otherwise
`teeSet.tees[0].name`** (case-sensitive name match; an empty set yields `""`). A pure
`golfDefaultTeeForSet(const GolfCourseTeeSet&)` in `CourseOrder` holds this rule so it is
host-tested. This is a *starting* value only — each player's tee row is still freely
changeable in setup, and players 2..4 simply inherit player 1's starting tee as before.
`CourseStore::defaultTee` (the single-file pre-resolve used before `resolveAllTees` runs)
is left as-is: one file cannot see its sibling tee files, so the `GolfCourseTeeSet`
override in `onEnter` is the authority.


## 33. Greenside-bunker mark and the Career Stats screen (v6)

*Added 2026-09-08. Owner: Career Stats screen with all five sections, sand-save tracking
included, per-hole data read from the round files (no `index.csv` change), handicap
deferred to a later pass.*

### 33.1 The greenside-bunker bit

Sand-save percentage needs one datum the three buckets don't capture: **was the ball in a
greenside bunker on the way to the hole.** `GolfPlayerScore` gains
`uint8_t greensideBunker[3]` — a per-hole bitmask exactly like `fairwayHit` (§31.5), same
accessor shape: `golfGreensideBunker(score, hole)`, `golfSetGreensideBunker(score, hole,
bool)`.

It rides the **v6** bump from §32 — one format change carries both the free-form tee and
this bit. `golfDecodeRoundJson` reads a `"bunkers"` 0/1 array per player on the v6 path
(absent ⇒ all clear); `golfCheckRound` length-checks it on v6; `playerPayloadIsZero`
rejects a set bit on a disabled slot; `golfAddJsonPlayers` /
`RoundArchive::writeCompletedRound` write it zero-filled for disabled slots.

### 33.2 The Mark sheet gains a "Greenside bunker" row

On the **Inside 100** field (a greenside bunker is a short-game shot), the Mark sheet
shows a third row, **Greenside bunker**, a checkbox toggling `greensideBunker` for the
hole — same interaction as the Fairway hit row (§31.2): seed, flip the bit, close, no
counter, no cap. The row shows on Inside 100 for any hole (bunkers exist on every par).
Its tag-column icon is Lucide `mountain` (a bunker/hazard shape) at 24 px; a 16 px
`mountain` marks a recorded bunker beside the Inside-100 number, left of any H / OB.

The Mark sheet's rows are now field-dependent:

| Focused field | Rows |
| --- | --- |
| Putts | *(sheet does not open — §31.2)* |
| Inside 100 | Hazard · OB · **Greenside bunker** |
| To Score Zone, par 3 | Hazard · OB |
| To Score Zone, par 4/5 (or par-free) | Hazard · OB · Fairway hit |

Row count is 2 or 3; the wrap and Power-confirm behaviour from §31 / the mark-sheet polish
pass are unchanged.

### 33.3 Sand save, and the derived career tallies

`GolfStats` gains pure helpers, all per (round, score):

```
golfSandSaves(round, score)        // greensideBunker set AND hole made par or better
golfSandSaveChances(round, score)  // greensideBunker set, on an entered hole
golfScrambles(round, score)        // GIR missed (golfGreenInRegulation false, par known)
                                   //   AND hole made par or better, on an entered hole
golfScrambleChances(round, score)  // GIR missed on an entered par-3..5 hole
golfScoreVsPar(round, score, hole) // hole score - par, for the distribution tally
```

Sand save uses "par or better" rather than textbook up-and-down — simpler, and it answers
the question a golfer actually asks ("did the bunker cost me a shot"). Scrambling is the
same shape without the bunker condition.

### 33.4 The Career Stats screen

`GolfCareerStatsActivity(slot, playerName)` — a **third row on
`GolfHistoryChoiceActivity`** (§29): `Trends` / `Stats` / `Rounds`. Back returns to the
chooser.

**Data source: it opens the round files.** On `onEnter` it streams `index.csv` for the
selected player and selects the newest 50 valid player rows, then opens and decodes their
round files to tally eligible scores. A "Reading N rounds…" frame shows while it works;
the tally is cached in the activity for its lifetime. This is deliberately *not* an
`index.csv` fold — the per-hole data isn't there, and a career-stats screen is opened
rarely enough that a ~1–3 s read is acceptable. If it ever drags, a per-player
`/golf/rounds/career-<slot>.bin` cache slots in underneath with nothing user-facing
changing.

Every career metric excludes nine-hole rounds and 18-hole rounds until the selected
player has scores entered on all 18 holes. Eligibility is per player; editing a round
to fill the last missing score makes it eligible when Stats is reopened. If no eligible
scores are found in the window, Stats shows "No complete 18-hole rounds." Trends uses
the same completion test for all its figures (§11); Rounds continues to show and edit
archived partial rounds.

**Five sections**, drawn as a scrolling sectioned list under the fixed golf header (§16.1)
and a two-cell footer (`BACK` / `MORE`):

1. **Hero** — scoring average and average-to-par over 18-hole rounds (the handicap number
   takes this slot in a later pass once `rating`/`slope` are in the course files).
2. **Score shape** — eagle-or-better / birdie / par / bogey / double / triple-plus:
   career count, percentage, and a bar. Uses `golfScoreVsPar` per hole.
3. **By par** — average score and average-to-par on par 3s, 4s, 5s.
4. **Around the green** — scrambling % (`golfScrambles` / `golfScrambleChances`), sand-save
   % (`golfSandSaves` / `golfSandSaveChances`), putts per GIR, 3-putt %.
5. **Records** — lowest round (with course), lowest nine, fewest putts, most pars in a
   round, longest bogey-free run of holes. The bogey-free run counts only rounds where
   every hole has a known par. A round with 0 recorded putts never changes fewest putts.
   With no such par round, the bogey-free run shows `—`; most pars does too unless a
   partly par-known round recorded one. A dash row has no unit suffix.

A section with no data (no par 5s played, no bunkers recorded) shows `—` in its rows
rather than disappearing, so the layout is stable. Rows past the fold reached with the
side rocker, wrapping, like every golf list.

### 33.5 Build order

1. **v6 foundation** — free-form `GolfPlayer.tee` (§32.1), `greensideBunker` bit (§33.1),
   round/`state.json`/archive v6, `GolfStats` helpers (§33.3). No `index.csv`, no UI. Host
   tests: tee-string round-trips and v2..v5 read-compat, bunker bit, the five stat helpers.
2. **Tee consumers** (§32.2–32.4) — resolution, `GolfCourseTeeSet` list, the dynamic
   pickers, course-map browser, all display/export sites.
3. **Greenside-bunker Mark row** (§33.2) — the sheet row, the `mountain` icon at 16/24 px,
   the field-dependent row set.
4. **Career Stats screen** (§33.4) — the activity, the chooser row, the round-file scan,
   the five sections.


## 34. Course-map tee lines, a tee-info page, and the History chooser as tiles (v6.1)

*Added 2026-09-08, after the four-tee Sanyang data landed and the course-map hole line
grew unreadable.*

### 34.1 The course-map hole line shows at most two tees

`GolfCourseMapBrowserActivity::formatTeeYardageLine` currently joins **every** tee with
yardage onto the hole band's yardage line. With four tees that overflows the narrow band.

**Rule:** when the course has **more than two** tees, the hole line shows exactly two — the
tees named **`Blue`** and **`Red`** (the mid and forward reference), Blue first. If the
course has more than two tees but is missing a `Blue` or a `Red`, fall back to the **first
two** tees in `GolfCourseTeeSet` order. When the course has **one or two** tees, the line
shows all of them, as today.

The full picture moves to the tee-info page (34.2); the hole line is a glance, not a table.

### 34.2 A "Tee" action opens the tee-info page

The browser footer's Confirm cell is empty. It becomes **`Tee`** (`STR_GOLF_TEE`), opening
`GolfCourseTeeInfoActivity(courseName)` — a read-only scorecard grid of **every** tee.
Back returns to the browser at the same hole.

`GolfCourseTeeInfoActivity` is modelled on `GolfCardActivity`: Front-9 / Back-9 tabs (side
rocker or front Left/Right), a `fui::table` with a hole-number header row and rows for
**Par**, **SI** (only when the course has stroke indexes), and one row per tee showing that
tee's per-hole yardage, with an `OUT` / `IN` total column. A tee with no yardage data is
listed with `—` cells rather than omitted. Header: the course name.

It resolves its own `GolfCourseTeeSet` via `CourseStore::resolveAllTees` — it does not take
one from the browser, so it stays self-contained and correct if entered by any future path.

### 34.3 The History chooser is a tile screen, not a list

`GolfHistoryChoiceActivity` (§29, §33.4) is re-shaped to match the **main-menu tile
layout** (`GolfHomeActivity` — CONTRACTS-V2 §25.3 / §28): a horizontal strip of
icon-over-label tiles, a bordered detail box under it naming the focused tile with a
one-line description, and **no quote band** (that is the main menu's alone).

The standard tiles are **Trends** / **Stats** / **Rounds**. X4 Pro adds a fourth
**Majors** tile (§51). Icons: `trending-up` for Trends, `chart-column` for Stats, `list` for Rounds
(`chart-column` and `list` added to `golfTileIcons.manifest`; the header regenerates at
16/24/32 with the other six icons byte-identical). Header stays the player label. The
detail line per tile: Trends — "Averages and the shot mix"; Stats — "Completed 18-hole
rounds"; Rounds — "N rounds recorded" (from the same count Trends/Stats read). The side
rocker and front Left/Right move the focus, wrapping; Confirm opens; Back returns to the
player picker.

If the tile-strip drawing in `GolfHomeActivity::buildScreen` factors cleanly into a
`golfui` helper both screens call, do that; otherwise a close copy is acceptable — the two
screens are small.

### 34.4 The new-round course picker dedups by name (supersedes §30.2's last paragraph)

§30.2 kept `GolfSetupActivity`'s course list at one row per file because starting a round
then meant picking one concrete tee's file. §32 moved tee choice into
`GolfPlayerSetupActivity` (resolved by course name, all tees offered), so a course split
across N tee files must now show as **one row**, exactly as `GolfCourseMapListActivity`
already collapses it (§30.2): after the shared sort, collapse each run of adjacent
same-`courseName` entries to its first (primary) entry via a `primaryIndex[]`, key every
row and `activateIndex` off `primaryIndex[row]`, and count deduped rows. The row's subtitle
is unchanged — it already lists every tee via `golfResolveAllTeesFrom` /
`golfFormatTeeList`. For the current one-file course format and round setup,
see §40.10–11.

The load-sort-dedup-and-format-row body is now identical in `GolfSetupActivity` and
`GolfCourseMapListActivity`; factor it into a `golfui` / `CourseStore` helper if it lands
cleanly, else keep the second copy.


## 35. Tees are ordered longest-first, everywhere (v6.1)

*Added 2026-09-09. Fixes: the tee-info page and the new-round tee picker listed tees in SD
file-iteration order (Red, White, Blue, Black for Sanyang) instead of a golf-conventional
order.*

`golfResolveAllTeesFrom` (the single source every consumer reads — `GolfCourseTeeSet`)
sorts `result.tees[0..teeCount)` before returning, so **every** downstream view is ordered
without each one re-sorting:

* **Primary key — descending 18-hole (or all-available-hole) total yardage.** A tee with
  `hasYards` and a larger total sorts first. This alone gives Black → Blue → White → Red
  for Sanyang and generalises to any course with real yardages.
* **Tees without `hasYards` sort after every tee that has yardage**, ordered among
  themselves by the name-priority list below, then alphabetically.
* **Tie / no-yardage name priority:** `Black, Gold, Blue, White, Green, Yellow, Red,
  Orange` (case-insensitive), then any other name alphabetically after those.

The sort is stable and pure; it lives next to `golfResolveAllTeesFrom` in `CourseOrder`
and is host-tested (Sanyang's four tees → Black/Blue/White/Red; a yardless tee sinks; two
equal-yardage tees fall back to name priority).

Consumers that already pick specific tees by **name** are unaffected: `pickGlanceTees`
(§34.1, "Blue then Red"), `golfDefaultTeeForSet` (§32.7, "Blue then White"). Consumers that
**iterate** the set now render longest-first: `GolfCourseTeeInfoActivity` rows,
`GolfPlayerSetupActivity` tee rows, `golfFormatTeeList` subtitles.

### 35.1 `GolfCourseTeeInfoActivity` renders the full grid

The hand-rolled table in `GolfCourseTeeInfoActivity` (§34.2) collapsed to a single hole
column on device. Rebuild its table on the **`GolfCardActivity` `fui::table` pattern**
(the proven scorecard grid — `golfui::makeCardLayout`, `dataPointers[]`, per-nine
`tableDataColumns`), not a bespoke `drawText` loop: hole-header row, Par, SI (only when
`primary.hasSi`), one row per tee (now longest-first per §35), `OUT`/`IN` total column,
Front/Back tabs only for an 18-hole course.


## 36. Deleting one player's History entry keeps the others (v6.1)

*Added 2026-09-09. Fixes data loss: deleting player 1's History entry for a 2-player round
deleted the shared round file, so player 2's entry vanished too.*

A multiplayer round is **one file, one index group of N rows** (one per enabled player).
The History round menu (`GolfHistoryRoundMenuActivity`) is entered for a specific
`playerSlot`. Its **Delete** action becomes slot-aware:

* **The round has one enabled player** (this slot) — unchanged: `RoundArchive::remove(file)`
  drops the file and its index group.
* **The round has more than one enabled player** — **remove only this player**:
  1. Load the round file.
  2. Disable this `playerSlot` — `golfSetTee(round.players[slot], "")` and zero that
     `GolfPlayerScore` — so `golfPlayerIsEnabled` is now false for it.
  3. Drop the file's whole index group (`rewriteIndexWithout(file)`), rewrite the round
     file from the modified `GolfRound` (`writeVerifiedRound`), then re-append the now
     `N-1`-row index group (`appendIndexGroup`). Same transactional order as an edit.
  4. If step 2 leaves **zero** enabled players (shouldn't happen given the branch, but
     guard), fall through to the whole-file delete.

`RoundArchive` gets one new entry point, `removePlayer(const char* filename, uint8_t
playerSlot)`, composing the existing `rewriteIndexWithout` / `writeVerifiedRound` /
`appendIndexGroup` primitives. Host-tested: a 3-player round minus the middle slot leaves a
2-row group and a file whose middle player is disabled; a 1-player round routes to
`remove`; the removed slot's scores do not survive the rewrite.

### 36.1 The confirmation names what happens

`STR_GOLF_DELETE_ROUND` / the prompt stays for the last-player case. For the
remove-one-player case the confirmation title is **`STR_GOLF_REMOVE_PLAYER`** ("Remove
player") and the prompt reads "Remove <name> from this round? The other players keep their
scores." (`STR_GOLF_REMOVE_PLAYER_PROMPT_FORMAT`). The History list the menu returns to
reflects the change on the next rebuild.

## 37. The Xteink X4 Pro target: same app, touch-operable (v7)

The owner now also carries an **Xteink X4 Pro**. The Scorecard app must run there with the
same screens, data files and behaviour as on the X4. This section defines the Pro build and
the one input mechanism that makes every existing screen operable on it. It adds no
feature and changes nothing on the X4.

### 37.1 What the Pro is (evidence)

`freeink-sdk/libs/hardware/BoardConfig/include/BoardConfig.h:1479-1612` (`XTEINK_X4_PRO`)
and `freeink-sdk/docs/xteink-x4pro-support.md`:

| | X4 | X4 Pro |
| --- | --- | --- |
| MCU / RAM | ESP32-C3, ~380 KB, no PSRAM | ESP32-S3, 8 MB PSRAM |
| Panel | 800x480 (480x800 portrait) | same |
| Buttons | Back, Confirm, Left, Right, Up, Down, Power | **Up (GPIO0), Down (GPIO7), Power only** |
| Touch | none | GT911 + capacitive Home key |
| Clock | none | BM8563 RTC |
| UI scale | 1.0 | 1.2 (`uiScale`) |

Consequences already implemented by the host firmware, which golf must build on rather
than re-solve:

* `Button::Back` is also a left-edge swipe (`src/MappedInputManager.cpp:314-315,324-325`).
* `Button::Confirm` exists only as a Power click when the user selects `PWR_CONFIRM`
  (`MappedInputManager.cpp:131-143`). `Button::Left` / `Button::Right` have **no** source:
  their pins are `PIN_UNASSIGNED`.
* The Home key leaves to firmware Home through `ActivityManager.cpp:93`, which already
  calls `handleHomeGesture()` (Scoring flushes there, `GolfScoringActivity.cpp:545`).
* **The button-hint footer is not drawn on touch boards** (`BaseTheme.cpp:170-174`) and its
  height is zeroed (`UITheme.cpp:59-64`). Every golf footer (20 `drawButtonHints` call
  sites) therefore disappears on the Pro.
* `UiListActivity` screens and the five `UiAppHost` screens that call `routeTouch`
  (Home, Card, TeeInfo, HistoryChoice, Trends) already take row/tile taps.

What is therefore unreachable on the Pro today: hole/turn Previous and Next on Scoring;
the mark sheet (Confirm) and the course map (Back long-press) on Scoring; Confirm on
Round Summary, Round Export, Player Setup, Course Map Browser; and every on-screen label
saying what the controls do.

### 37.2 The build

`[env:golf-x4pro]` in `platformio.ini` (an existing touchpoint): the `[env:x4pro]` profile
plus `-DCROSSPOINT_GOLF=1`, version suffix `-golf-x4pro`. `CROSSPOINT_VERSION` must be
defined exactly once (no macro-redefinition warning); if `${env:x4pro.build_flags}` cannot
be inherited without redefining it, list the flags explicitly as `[env:x4pro-gh_release]`
does. It extends `base`, **not** `firmware_tuned` (see the comment at
`platformio.ini:104-107`). `[env:golf]` is untouched.

No new upstream touchpoint. `src/main.cpp`, `MappedInputManager.*`, the themes and the HAL
are not modified; if the worker believes one must be, stop and escalate.

### 37.3 The golf touch footer

On a touch board golf draws its **own** footer in place of the hidden hint row: the same
four labels, as four finger-sized cells that are tapped instead of pressed. This keeps the
X4's screens, labels and muscle memory, and gives every screen its missing buttons through
one shared component.

* **One call replaces the pair.** `golfui::drawFooter(renderer, mappedInput, back, confirm,
  previous, next)` takes *logical* labels. Without touch it performs exactly today's
  `mappedInput.mapLabels(...)` + `GUI.drawButtonHints(...)` (pixel-identical on the X4).
  With touch it draws the cells in the fixed order Back, Confirm, Previous, Next — the
  front-button remap settings do not apply, there being no front buttons. An empty label
  draws no cell. The two-cell and side-hint variants get the same treatment where golf
  uses them.
* **Geometry is constexpr and host-tested**, in `GolfUiLayout.h` beside `makeScoringLayout`:
  footer height `GOLF_TOUCH_FOOTER_HEIGHT = 56`, four equal cells across the bezel-safe
  width, anchored to the bezel-safe bottom, plus `touchFooterCellAt(layout, x, y)`.
  `test/golf_layout` covers: cells tile the width without overlap, hit-test round-trips
  each cell centre, points above the footer and in the bezel miss.
* **The body yields the space.** On touch boards the golf chrome/scoring layouts subtract
  the footer height wherever a footer is drawn (today `hintSafeRect`,
  `GolfUiLayout.cpp:19-23`, returns the full height there). No body content may sit under
  the footer on any golf screen.
* **Input parity rule.** A tap on a labelled cell is that button's release; a long-press on
  it (`wasScreenLongPress`) is that button's long-press. Provide one golf-side helper that
  ORs the physical query with the footer query so each `loop()` changes mechanically.
  Previous/Next cells mean previous/next directly — `isNavDirectionSwapped()` applies to
  physical front buttons only. A cell with an empty label is inert.
* **Ordering.** Screens that also call `routeTouch` test the footer first and return on a
  hit, so one tap cannot both press a cell and activate a row.
* Runtime-gated on `mappedInput.hasTouch()`, not `#if`, so the X4/X3 dual binary and the
  Pro share one code path. No heap allocation; rects live on the stack or in constexpr.

### 37.4 Scoring on the Pro

Side keys count (Up `+`, Down `-`/remove mark), exactly as on the X4. Power keeps its
§12.6 role. With the footer, MENU / MARK / PREV / NEXT are all reachable, and MENU
long-press opens the course map (§26). Two additions, touch boards only:

* **Tap a counter band to focus that field** (`ScoringLayout::counters[i]`). It never
  changes a count: a stray touch on the course must not alter a score.
* **Mark sheet:** tap a row to apply it (same as highlighting it and confirming); a tap
  outside the sheet cancels.

The worker must read `handleX4ProFrontlightDoubleClick()` (`src/main.cpp:214-232`) and the
delayed power click (`MappedInputManager.h:43-47`) and state in the report what one Power
click and one double-click do on the Scoring screen on a Pro. If a double-click both
toggles the frontlight and cycles the field twice, report it — do not patch `main.cpp`.

### 37.5 Every other screen

Each golf screen is operable on the Pro with: its footer cells, row/tile taps where they
already exist, the side keys, and Back-swipe. Message dialogs additionally accept a tap
anywhere in the body (Statistics uses Back-swipe so touching while reading cannot dismiss it). The worker delivers a table, one row per
activity in `src/activities/golf/`, listing every action and the Pro input that reaches it.

### 37.6 Acceptance

1. `pio run -e golf-x4pro` and `pio run -e golf` both build with no new warnings.
2. All golf host tests pass, including the new footer-geometry tests.
3. Non-touch rendering and input are unchanged: `drawFooter` without touch is the old call
   pair, and no `loop()` changes behaviour when `hasTouch()` is false.
4. Upstream touchpoints remain six; the only upstream file in the diff is `platformio.ini`.
5. The §37.5 table has no unreachable action.
6. User-facing strings via `tr()`; CLAUDE.md resource rules hold (the C3 build is still the
   380 KB device — nothing added here may cost it heap).

Owner-side, on the device: flash, corner-tap the four footer cells on each screen, score
three holes with side keys + Power, open the mark sheet and the course map, finish a round,
confirm the 1.2 UI scale leaves no clipped text on Scoring and the Card, and check that
round dates are right without a Wi-Fi sync (the Pro has an RTC).

## 38. Touch scoring: tap-to-count and the hole strip (v7.1)

Owner decisions after first use of the Pro. Touch boards only (`mappedInput.hasTouch()`);
nothing here changes rendering or input on a board without touch. This section
**supersedes** the §37.4 sentence that a counter-band tap "never changes a count".

### 38.1 Tap-to-count on the selected row

The three counter bands are `ScoringLayout::counters[0..2]`.

* **A tap on a row that is not selected selects it** and does nothing else, wherever on
  the row it lands. (Unchanged from §37.4.)
* **A tap on the selected row** is classified by its horizontal position within the band:
  * right third — **+1**, exactly the Up side key (`mutateCounter(true)`);
  * left third — **-1**, exactly the Down side key (`removeOrDecrement()`, so it removes
    the field's latest mark first, §12.4);
  * centre third — **nothing**.
* This applies to **all three rows** (Out 100, In 100, Putts), not only Putts.
* **No visual.** No plus/minus glyphs, zone dividers, arrows or pressed-state highlight
  are drawn. The row looks exactly as it does today.
* No auto-repeat on touch: one tap, one step. The side keys keep their existing repeat.
* Archived rounds stay read-only through the existing `rejectArchivedMutation()` path.

The zone classifier is a constexpr function in `GolfUiLayout.h`, host-tested in
`test/golf_layout`: thirds tile the band exactly, the boundaries are assigned
deterministically, and a point outside the band is `None`.

### 38.2 The hole strip

**Tapping the hole band** (`ScoringLayout::hole`) opens a bottom sheet for jumping to any
hole. It reuses the mark sheet's construction (bottom-anchored in the scoring safe rect,
title row, HALF_REFRESH on open and close) and is mutually exclusive with it.

* **Content.** One page of up to nine cells, drawn like the existing nine strip
  (`drawNineStrip`): hole number above, that hole's score below (`.` when unscored, mark
  superscript as today), current hole inverted. Cells are finger-sized: at least 56 px
  tall. Page 0 is holes 1-9, page 1 is holes 10-18. A round of nine holes or fewer has one
  page. The sheet opens on the page containing the current hole.
* **Scroll.** A horizontal swipe changes page: swipe left shows the later holes, swipe
  right the earlier ones; no wrap. The Up / Down side keys page too. A small text
  indicator in the title row shows which page is showing (e.g. `1-9` / `10-18`); it is the
  only affordance — no arrow buttons.
* **Jump.** Tapping a cell makes that hole current and closes the sheet. Tapping the
  current hole just closes it.
* **Cancel.** A tap outside the sheet, the Back footer cell, or the Back edge-swipe closes
  it and changes nothing. Test Back before the page swipe so an edge swipe is never read as
  paging.
* **Footer while open:** Back only.

**The jump is a rules function**, not activity code: `golfJumpToHole(GolfRound&, uint8_t
hole)` in `src/golf/GolfRules.{h,cpp}`, host-tested. It sets `currentHole`, keeps
`currentPlayer`, returns false and changes nothing for `hole >= holeCount`. The activity
wraps it exactly as `changeTurn` wraps `advanceGolfTurn` (`GolfScoringActivity.cpp:512-534`):
under `RenderLock`, `resetTurnState()` on change, then `markDirtyForIdle()`,
`flushDirty()` because the hole changed, `requestUpdate()`. It must not seed or alter any
score on either the hole left or the hole entered.

Page geometry and the cell hit-test are constexpr in `GolfUiLayout.h` and host-tested:
nine cells tile the width, cells beyond `holeCount` on the last page are inert, page count
is 1 for <= 9 holes and 2 for 10-18.

### 38.3 Acceptance

1. `pio run -e golf-x4pro` and `pio run -e golf` build with no new warnings.
2. All host tests pass, including new tests for the tap zones, the strip geometry and
   `golfJumpToHole`.
3. With `hasTouch()` false nothing changes: the hole strip cannot open and no tap path runs.
4. The only upstream file that may be touched is `lib/I18n/translations/*.yaml` (Scorecard
   keys only), and only if a new user-facing string is needed.
5. One tap produces exactly one action: a tap that selects a row does not also count; a tap
   that opens or closes a sheet does not also reach the row or cell beneath it.

## 39. Hole navigation in place: swipe the hole number, swipe or tap the nine strip (v7.2)

Owner decision after using §38 on the device. **§38.1 (tap-to-count, row select) stands
unchanged. §38.2 (the pop-up hole strip sheet) is withdrawn and replaced by this section.**
Touch boards only; nothing changes without touch.

### 39.1 Remove the sheet

Delete the hole-strip bottom sheet and everything that exists only for it:
`holeStripOpen`, `openHoleStrip`, `closeHoleStrip`, `handleHoleStripInput`,
`drawHoleStrip`, `HoleStripLayout`, `makeHoleStripLayout`, `holeStripHoleAt`, the sheet's
title/cell-height constants, and their tests. A tap anywhere on the hole row opens the round menu (§44).
`golfJumpToHole`, `jumpToHole`, `holeStripPageCount` (rename if clearer) and the shared
`drawHoleCells` stay.

### 39.2 Swipe to step one hole

A horizontal swipe anywhere across the hole row, scoring rows, penalty band or
totals steps one hole: left for next, right for previous. It keeps the current player
(`golfJumpToHole(current ± 1)`), does **not** wrap (no-op at hole 1 and at the last hole),
and has the same side effects as any hole change (§38.2's `jumpToHole` wrapper).

### 39.3 The nine strip scrolls and selects

`ScoringLayout::nineStrip` is the row of hole cells already at the bottom of the screen.

* **Swipe to scroll.** A horizontal swipe that starts inside the nine strip changes which
  nine holes it shows: swipe left shows the later page, swipe right the earlier one, no
  wrap. This only changes the view; the current hole and all scores are untouched.
* **Tap to jump.** A tap on a cell makes that hole current (`jumpToHole`). A tap on the
  current hole's cell, or on an empty cell past `holeCount`, does nothing.
* **The view follows the round.** The viewed page is activity state (`nineStripPage`),
  reset to the page containing the current hole whenever the current hole changes by any
  means (jump, swipe step, PREV/NEXT, Power advance) and on entering the screen. When the
  viewed page does not contain the current hole, no cell is drawn inverted — the strip
  draws exactly what `drawHoleCells` produces for that page.
* A round of nine holes or fewer has a single page and the swipe is a no-op.
* The nine strip keeps its height and hit targets. Scores use the marks in §5.1;
  the penalty tag sits beside the hole number. No arrows or page label.

Geometry and hit-testing are constexpr in `GolfUiLayout.h` and host-tested: the cell
hit-test over a given strip rect (nine cells tile the width; cells past `holeCount` are
inert; a point outside the strip misses), and the page-count/page-clamp helper.

### 39.4 Knowing where a swipe started

`MappedInputManager::wasSwipe(nullptr, &startY)` supplies the original contact row
in the current orientation. Use the start, not the release point. When no sheet
is open, scoring handles horizontal swipes even from the left edge. A swipe
never opens the menu, counts a stroke or toggles FW.

### 39.5 Acceptance

Same builds, tests, formatting and scope checks as §38.3, plus: no reference to the removed
sheet remains (`grep -n "holeStripOpen\|HoleStripLayout\|drawHoleStrip"` is empty), §38.1
behaviour is unchanged, and the mark sheet is unaffected.

## 40. One course, one file, built from nines; the round picks its front and back nine (v7)

*Added 2026-10-20. Owner request: pick which nine is played out and which in (and swap
them); store each course as a single JSON instead of one file per tee. Owner decisions:
convert old files with a script and drop v1 support; Lake Hill Dragon and Phoenix stay
two separate courses; the front and back nine must be different nines.*

This supersedes §30.2 (multi-file tee merge), §32.2's per-file tee resolution, the
Sanyang flash-alternate special case, and §34.4's same-name row dedup. Everything in §35
(longest-first tee order) and §32.7 (default tee) still holds, applied to the new model.

The §37 X4 Pro target and touch controls, §38 touch scoring, and §39 in-place
hole navigation remain in effect. Round setup uses `UiAppHost` with direct touch
controls. Tee-info tabs and map paging support every course nine. Scoring strips
keep round hole order; only map image lookup uses course hole numbers.

### 40.1 Course file schema v2

```json
{
  "v": 2,
  "name": "Sanyang Golf Club",
  "nines": [
    { "name": "Out", "par": [4,5,3,4,5,3,4,4,4], "si": [15,7,13,11,9,17,3,1,5] },
    { "name": "In",  "par": [4,4,5,3,4,4,4,3,5], "si": [6,12,18,16,10,14,2,4,8] }
  ],
  "tees": [
    { "name": "Blue",  "yards": [[325,510,144,290,510,170,427,430,390],
                                 [400,395,520,175,365,375,385,165,490]] },
    { "name": "White", "yards": [[...9...], [...9...]] }
  ]
}
```

Rules — any violation rejects the whole file (`LOG_ERR` naming the file and reason, the
course is skipped, exactly as an invalid v1 file is today):

| Field | Rule |
| --- | --- |
| `v` | Must be `2`. A `"v": 1` file is rejected with `LOG_ERR("GOLF", "Skipped course %s: v1 course files are no longer supported; convert with scripts/golf_convert_courses_v2.py", ...)`. |
| `name` | Required, 1..39 bytes, single line. |
| `nines` | Required, 1..`GOLF_MAX_NINES` (4) entries, in course order (index 0 is the course's own front nine). |
| `nines[].name` | Required, 1..11 bytes, single line, no comma, unique within the file (case-sensitive). |
| `nines[].par` | Required, exactly 9 entries, each 3..6 — except that `par` may be all zeros only for the built-in Template course (built-ins are not parsed, so in practice SD files need 3..6). |
| `nines[].si` | Optional. When present: exactly 9 entries, unique within the nine, each 1..9 if the course has exactly one nine, else 1..18. Duplicates *across* nines are allowed (27-hole clubs often number each nine odd- or even-only). |
| `tees` | Optional, 0..`GOLF_MAX_TEES` (6) entries. |
| `tees[].name` | Required, 1..11 bytes, `golfTeeStringValid`, unique within the file. |
| `tees[].yards` | Optional. When present: exactly one array per nine (same count and order as `nines`), each exactly 9 entries, each 1..999. Absent means a yardless (selection-only) tee. |

A file with no `tees` (or an empty array) loads with two synthesized yardless tees,
`Blue` and `White`, so it stays playable (the §32.2 label-less behaviour, kept).

Unknown extra fields are ignored. Course files stay at `/golf/courses/*.json`; the
filename is not significant beyond the `.json` extension.

### 40.2 In-memory model (`GolfCourse.h`)

```cpp
inline constexpr uint8_t GOLF_HOLES_PER_NINE = 9;
inline constexpr uint8_t GOLF_MAX_NINES = 4;
inline constexpr uint8_t GOLF_NINE_NAME_CAPACITY = 12;
inline constexpr uint8_t GOLF_NO_NINE = UINT8_MAX;

struct GolfNine {
  char name[GOLF_NINE_NAME_CAPACITY];
  uint8_t par[GOLF_HOLES_PER_NINE];
  uint8_t si[GOLF_HOLES_PER_NINE];
  bool hasSi;
};

struct GolfCourseTee {                // replaces the old resolved-tee struct of the same name
  char name[GOLF_TEE_CAPACITY];
  bool hasYards;
  uint16_t yards[GOLF_MAX_NINES][GOLF_HOLES_PER_NINE];
};

struct GolfCourse {
  char courseName[40];
  uint8_t nineCount;                  // 1..GOLF_MAX_NINES
  uint8_t teeCount;                   // 1..GOLF_MAX_TEES after Blue/White synthesis
  GolfNine nines[GOLF_MAX_NINES];
  GolfCourseTee tees[GOLF_MAX_TEES];  // longest-first (§35) once loaded
};
```

`GolfCourse` grows from 128 bytes to roughly 700. It must **never** be a stack local
(CLAUDE.md: < 256 bytes of locals). Hold it as an activity member (activities are heap
objects) or in one `makeUniqueNoThrow<GolfCourse>()` scratch allocated once per scan,
never per file. Replace the old `static_assert(sizeof(GolfCourse) == 128)` with the real
size, and drop `GolfPlayerSetupActivity`'s `sizeof(GolfCourse) <= 256` assert.

**Removed** (no longer meaningful with one file per course): `GolfCourseTeeSet`,
`CourseStore::resolveAllTees`, `golfResolveAllTeesFrom`, `CourseStore::resolveTee`,
`CourseStore::defaultTee`, `CourseStore::initializeGolfPlayerSelection`,
`CourseStore::applyGolfCourse`, `golfResolveTeeCourse`, `golfResolveBuiltInTeeYardages`,
`golfBuiltInTeeNames`, `SANYANG_WHITE_YARDS` as a separate array, `GolfTeeResolution`,
and the `GolfCourse::tees`/`yards`/`si`/`hasYards`/`hasSi`/`holeCount` single-tee fields.
Every consumer reads `GolfCourse::tees[]` directly.

### 40.3 Parsing is pure and host-testable

`CourseStore::load()` becomes a thin SD wrapper around a new pure parser in
`src/golf/GolfCourseParse.{h,cpp}`:

```cpp
// Parses and validates one v2 course document. On success fills `course` (tees synthesized
// per §40.1 and sorted per §35) and returns valid=true; on failure leaves `course`
// untouched and returns the first violation.
GolfCourseValidationResult golfParseCourseJson(JsonVariantConst doc, GolfCourse& course);
```

`GolfCourseValidate` is rewritten to the §40.1 rules (keep the result struct and the
error/field name helpers; add whatever error/field enumerators the new rules need, e.g.
`NineCount`, `NineName`, `TeeName`, `Duplicate`, `Version`). Tee sorting reuses
`golfTeeSortsBefore` (§35), now comparing total yardage across all `nineCount` nines.

### 40.4 Built-in courses

`CourseBuiltIns.h` holds `inline constexpr GolfCourse GOLF_BUILT_IN_COURSES[]` in the new
shape (flash `.rodata`), same table order and same §7.1 override rule (an SD file whose
`name` equals a built-in's replaces it in that slot):

* **Sanyang Golf Club** — Out/In, SI as today, tees **Blue** (current primary row) and
  **White** (current `SANYANG_WHITE_YARDS`), both with yards. Keep the existing
  per-nine and total `static_assert` sums against the new arrays.
* **MoganShan Gowin** — Out/In, no SI, tee Blue with yards (keep its sum asserts).
* **Pebble Beach** — Out/In, no SI, tee Blue yardless.
* **Template course** — Out/In, par all zero, no SI, tees Blue and White yardless (the
  synthesized pair, written out literally since built-ins are not parsed).

Built-in tees must be listed already longest-first so no runtime sort is needed.

### 40.5 Enumeration and lists

`CourseStore::enumerate(files, capacity)` keeps its signature and semantics (built-ins
after SD in the scan, overrides inherit the slot), but validates each SD file through one
heap scratch `GolfCourse`. Two SD files with the same `name`: the first in sort order
wins, the other is dropped with `LOG_ERR("GOLF", "Duplicate course name %s in %s", ...)`.
`golfSortAndDedupCourses` becomes `golfSortCourses` over a lightweight summary:

```cpp
struct GolfCourseSummary {
  GolfCourseFile file;
  char courseName[40];
  uint8_t nineCount;
  uint16_t defaultPar;            // par of the default round (nine 0 + nine 1, or nine 0 alone)
  char teeList[24];               // golfFormatTeeList output, longest-first
};
```

`GolfSetupActivity` and `GolfCourseMapListActivity` hold `GolfCourseSummary[GOLF_MAX_COURSES]`
(≈ 2.6 KB) instead of `GolfCourse[GOLF_MAX_COURSES]` (would be ≈ 22 KB). Row subtitle:
`STR_GOLF_COURSE_ROW_FORMAT` with hole count = `9 * nineCount` and the tee list; value =
par of the default round. `CourseStore::findByName(name, file, course)` returns the file
and the loaded course (used by the map browser and tee-info page, which are entered by
name).

### 40.6 Composing a round from two nines

```cpp
struct GolfNineSelection {
  uint8_t front = 0;
  uint8_t back = 1;               // GOLF_NO_NINE for a one-nine course (9-hole round)
};

// Default: {0, 1} when nineCount >= 2, {0, GOLF_NO_NINE} when nineCount == 1.
GolfNineSelection golfDefaultNineSelection(const GolfCourse& course);
// front < nineCount; back < nineCount and != front, or back == GOLF_NO_NINE iff nineCount == 1.
bool golfNineSelectionValid(const GolfCourse& course, GolfNineSelection selection);
// Writes `round = {}` + player defaults, courseName, dateYmd, holeCount (9 or 18),
// par[], si[]/hasSi and round.nines[]. Returns false (round untouched) on an invalid selection.
bool golfComposeRound(const GolfCourse& course, GolfNineSelection selection, uint16_t dateYmd, GolfRound& round);
// The tee's yards for the selection, laid out as round holes 0..holeCount; false if yardless.
bool golfComposeTeeYards(const GolfCourse& course, uint8_t teeIndex, GolfNineSelection selection,
                         uint16_t (&yards)[GOLF_MAX_HOLES]);
// The default tee for a new round: "Blue", else "White", else tees[0] (§32.7 on the new model).
const char* golfDefaultTee(const GolfCourse& course);
```

**Stroke index.** `round.hasSi` is true only when every played nine has `hasSi` **and**
the composed `si[0..holeCount)` is a permutation of `1..holeCount` (the existing round
rule in `sharedSiIsCanonical`). Otherwise `hasSi = false` and `si[]` is zeroed, with a
`LOG_INF`. An 18-hole course swapped In-then-Out keeps its SI (still a permutation).

These live in `CourseOrder` (or a new `GolfCourseCompose.{h,cpp}`), pure and
host-tested.

### 40.7 The round remembers which nines it played

`GolfRound` gains `uint8_t nines[2]` — course nine indices of round holes 0..8 and 9..17
(`nines[1] = GOLF_NO_NINE` for a 9-hole round). Update the `sizeof` static_asserts.

Round file and `state.json` get an optional `"nines":[a,b]` (`[a]` for 9 holes), written
by `RoundArchive` and `GolfRoundStore`. **No version bump**: the field is additive and
optional; when absent (every existing file) it decodes as the identity `[0,1]` / `[0]`,
and pre-§40 firmware simply ignores it. The decoder rejects a present-but-malformed
value (wrong length for `holeCount`, an index ≥ `GOLF_MAX_NINES`, or two equal indices).
`index.csv` is unchanged.

`golfCourseHoleNumber(const GolfRound& round, uint8_t roundHole)` returns the 1-based
**course** hole number: `round.nines[roundHole / 9] * 9 + roundHole % 9 + 1`.

### 40.8 Course-map images use the course hole number

Images stay at `/golf/maps/<slug>/hole-N.bmp`, but **N is the course hole number**
(1..`9 * nineCount`), so existing 18-hole map folders keep working unchanged for the
default Out/In order. `GolfScoringActivity::openCourseMap` passes both the round hole
(for the "Hole N" title, which is what the player is scoring) and
`golfCourseHoleNumber()` (for the image). `GolfCourseMapBrowserActivity` pages through
all `9 * nineCount` course holes; its hole band shows the nine name before the hole
number (e.g. "In · 3") when `nineCount >= 2`.

### 40.9 Tee-info page shows one tab per nine

`GolfCourseTeeInfoActivity` keeps the §35.1 `fui::table` grid, but its tabs become one
per nine (label = `nines[i].name`; no tabs for a one-nine course) instead of Front/Back.
Rows: hole header (course hole numbers), Par, SI (only when that nine `hasSi`), one row
per tee; total column labelled `STR_GOLF_TOTAL_SHORT`.

`pickGlanceTees` (§34.1) and `golfFormatTeeList` take `const GolfCourse&` and index into
`course.tees`; their selection rules are unchanged.

### 40.10 New round setup

This replaces the separate count and roster flows in earlier sections.
From My courses, the Play catalog or course details, `startGolfCourse` passes the
course file to `GolfPlayerSetupActivity`. Setup loads the course, derives the default
nines and keeps a draft until Start round. A load failure leaves only Back available.
Back from setup restores the previous list or course details.

Front 9 and Back 9 show the selected names and par. Choosing the other slot’s nine
swaps the order. Choosing a third or fourth nine changes only the requested slot.
A nine-hole course shows one fixed nine and uses `{0, GOLF_NO_NINE}`.
The summary and tee distances follow the selected nines.

### 40.11 Players and tees

The count control selects one to four consecutive players, initially one. Each name
and tee can be edited separately. A fixed tee needs no picker. Use `golfDefaultTee`
for initial choices. Four tee indices retain individual choices while changing count.
Hidden players keep their names in the draft but have empty tee strings, so they
cannot enter scoring. Leaving setup discards this temporary selection.

Touch selects a count directly. On button devices, move focus to Players, confirm,
adjust and confirm again. Back cancels a pending edit. Back from a choice returns
to the corresponding field. Only Start round saves. Validate enabled tees, compose
the chosen nines, and populate each enabled player’s yardages in playing order.
Tees without yardages keep zeroes. A failed save leaves setup open for retry.

### 40.12 Converting the owner's files

`scripts/golf_convert_courses_v2.py <in_dir> <out_dir>`:

* Reads every `*.json` in `in_dir`; skips (with a printed reason) anything that is not a
  valid v1 course per CONTRACTS §5/§9 (e.g. the deliberately incomplete
  `sanyang-suzhou.json` template) and anything already `"v": 2` (copied through unchanged).
* Groups v1 files by exact `name`. Within a group, `holes`, `par` and `si` must agree; if
  they don't, the group is reported as an error and not written.
* Emits one v2 file per group at `<out_dir>/<slug(name)>.json` (slug per CONTRACTS §5):
  18-hole → nines `Out` (holes 1–9) and `In` (10–18); 9-hole → one nine `Out`. SI is split
  per nine as-is. Tees in input filename order, yards split per nine, `yards` omitted for
  a file with none; a v1 file with no `tees` label contributes no tee (the firmware
  synthesizes Blue/White).
* Never overwrites an existing output file unless `--force`. Prints a one-line summary per
  output (name, nines, tees). Stdlib only, Python 3.9+.

`docs/golf/examples/` is converted with it: one v2 file per course replaces the per-tee
files (Sanyang, Dragon, Phoenix, MoganShan, Pebble Beach, example-course), the
incomplete Sanyang template is rewritten by hand as a v2 template that still deliberately
fails to load, and `docs/golf/examples/README.md` documents the v2 schema (§40.1) and the
conversion command.

### 40.13 Tests

Host tests (`test/golf_*`, run the same way the existing 13 golf suites run) must cover:
the parser accepting every v2 file in `docs/golf/examples/` (except the template) and
rejecting each §40.1 violation including v1; Blue/White synthesis; tee sort across nines;
`golfDefaultNineSelection`, `golfNineSelectionValid`, `golfComposeRound` (default order,
swapped order keeps SI, 27-hole duplicate-SI combination drops SI, 9-hole course);
`golfComposeTeeYards`; `golfCourseHoleNumber`; round JSON `nines` round-trip, absence →
identity, and malformed rejection. Existing tests for removed APIs are rewritten against
the new ones, not deleted wholesale.

## 41. A course catalog from baigolf.com, browsed by region (v8)

*Added 2026-10-24. Design and research: `docs/golf/design/v8-course-catalog.md`.*

Owner decisions: **China only** (the sitemap's 中国 group: 442 courses, 31 regions);
**English names**; **hole maps for every course**; the 5-point user rating with review
count, plus category scores on Course info; and the **same picker in New round** as in
Course Map.

### 41.1 Provenance: nothing scraped enters the repo

baigolf's terms allow copying for personal, non-commercial use only and forbid
republishing; `Lucidedream/scorecard` is public. Therefore:

* The repo holds only code and **synthetic** test fixtures: invented names and numbers,
  never a copied baigolf response or image.
* The scrape cache defaults to `~/golf-catalog-cache/`. Both tools **refuse** a `--cache`
  or `--out` path inside a git work tree (`git -C <path> rev-parse` succeeds), and say why.
* Images keep the baigolf watermark. The app shows **no** separate text credit (owner
  decision 2026-10-25; the copies stay on the owner's own devices).
* Network politeness: one request at a time, at least `--delay` seconds apart (default 2.0,
  minimum 1.0), User-Agent `scorecard-catalog/1 (personal use)`. Each URL is fetched once
  and cached. On HTTP 403/429 or a non-JSON API reply, it backs off 60 s, retries twice,
  then stops with a resumable error. It never runs requests in parallel.

### 41.2 `scripts/baigolf_scrape.py` (network → cache)

`python3 scripts/baigolf_scrape.py [--cache DIR] [--ids 533,611] [--no-images]
[--refresh-details] [--delay S] [--limit N]`

1. `sitemap.php` → `cache/sitemap.html`, parsed into `cache/sitemap.json`:
   `[{"id": 533, "region_zh": "江苏", "name_zh": "…"}]` for the course links between the
   h2 `中国` (under the h1 `高尔夫球场`) and the next h2 or h1 only, with h3 = region. On
   2026-10-24 that is exactly **442** unique ids in 31 regions. Each id is listed once;
   a duplicate or a link outside that span is a parser bug. `--ids` restricts to those
   ids.
2. Per course: POST `api.php?_mod=BaiGolfOrder&_cmd=GET_GOLF_COURSE_DETAIL`
   (`golf_course_id`, `language=zh-cn`, `playDate` = tomorrow, `currency_type=CNY`) →
   `cache/detail/<id>.json`. Then POST `api.php?_mod=BaiGolfCourse&_cmd=getScorecards`
   (`golf_course_id`, `language=zh-cn`) → `cache/scorecards/<id>.json`. A cached file
   is reused unless `--refresh-details`; `succeed != 1` is recorded in
   `cache/errors.json` and the course is skipped.
3. Images (unless `--no-images`): each `ball_path_img_list[].images_url` without its
   `?x-oss-process=…` query → `cache/images/<id>/<image id>.png`. Writes go to a temp
   file and are renamed, so an interrupted run never leaves a partial file.
4. Progress goes to stdout as one line per course: `[n/total] <id> ok|skip|error <reason>`.

### 41.3 `scripts/baigolf_export.py` (cache → SD tree)

`python3 scripts/baigolf_export.py [--cache DIR] --out ROOT [--bpp 2|8] [--force]`
writes under `ROOT` (an SD card root or a staging folder):

```
golf/catalog/regions.txt
golf/catalog/index.dat
golf/catalog/courses/bg-<id>.json
golf/maps/bg-<id>/hole-<N>.bmp
```

It is deterministic: the same cache produces byte-identical output. It never touches
`golf/courses/`, `golf/rounds/` or any other path. Without `--force` it refuses to
overwrite an existing `golf/catalog/`. It writes `cache/export-report.txt` listing every
skipped course with its reason, every name that was shortened, and suggested
owner-course duplicates: a name in `ROOT/golf/courses/*.json` sharing two or more
significant words with a catalog name.

**Course file** `bg-<id>.json` is a §40 v2 file plus two fields the parser treats as
unknown today:

```json
{"v":2,"name":"Sanyang Golf & Country Club","maps":"bg-533",
 "baigolf":{"id":533,"region":"Jiangsu","rating":42,"reviews":37,
            "scores":[40,43,41,42,39,38],"holes":18,"par":72,"yards":6850,
            "designer":"Example Designs","opened":2004},
 "nines":[{"name":"Out","par":[…],"si":[…]},{"name":"In","par":[…],"si":[…]}],
 "tees":[{"name":"Black","yards":[[…],[…]]}]}
```

* **Nines:** one per scorecard table, in API order. A table with 18 holes splits into Out
  and In. Each nine has exactly 9 holes, taken from the first 9 values; the `TOTAL`
  column is dropped. A course with 0 or more than 4 nines, or any par outside 3..6, is
  skipped.
* **Nine names**, in this order: NFKC; strip a trailing ` COURSE`/` Course`; an all-caps
  word becomes Title case (`OUT`→`Out`, `OCEAN`→`Ocean`). The result must be unique,
  1–11 bytes and comma-free; otherwise nines are named `Nine 1`…`Nine 4`.
* **SI:** from the HDCP row, only when every nine's HDCP passes the §40 SI rules.
  Otherwise `si` is omitted on every nine.
* **Tees:** every row except `HOLE`, `Par`, `HDCP`, `N/D`. Chinese colour names map to
  English (黑 Black, 金 Gold, 蓝 Blue, 白 White, 红 Red, 黄 Yellow, 绿 Green, 银 Silver).
  Any other name must already pass `golfTeeStringValid` and fit 11 bytes, or the tee is
  dropped (reported).
  - A tee with a 1..999 yard value for **every** hole of **every** nine keeps `yards`.
  - A tee with anything else becomes yardless: no `yards` field.
  - Keep at most 6 tees, the longest first (the §35 order).
  - No tees left means `tees` is omitted (§40 synthesises Blue/White).
* **Name** (English, ≤39 bytes, unique, no `|`, `,`, CR or LF): start from
  `course_name_en`, else `golf_course_name_en`; missing both means the course is skipped.
  1. NFKC, then collapse whitespace; `&` gets a space on each side.
  2. Drop a leading region English name (`Jiangsu Sanyang…` → `Sanyang…`) when at least two
     words remain.
  3. If still over 39 bytes, apply in order until it fits:
     - remove bracketed segments `(…)` (ASCII parentheses after NFKC), last first, while
       one stays outside brackets;
     - `Golf & Country Club`→`G&CC`, `Golf and Country Club`→`G&CC`,
       `International`→`Intl`, `Country Club`→`CC`, `Golf Club`→`GC`;
     - then cut at the last space at or before byte 39. If an unmatched `(` remains, cut
       before it. Trim trailing `&`, `-`, `(` or spaces.
     A name under 39 bytes keeps its brackets (`Mission Hills Haikou Golf Course 3(The
     Vintage)` is shortened only because it is too long).
  4. Duplicates, compared case-insensitively, get ` 2`, ` 3` … appended in id order,
     shortening the base to fit.
* **`baigolf`:** `id` (the sitemap id) always.
  - `region`: the English region name.
  - `rating` (`eval_score_avg`×10, rounded) and `reviews` (`total_eval.peop_total`), only
    when reviews > 0.
  - `scores` ×10, rounded, in the order green_fairway, course_diff, caddie_service,
    price_exp, club_facilities, catering_qlty; only when all six are present.
  - `holes`, `par`, `yards` (from `yardage`, else `distance`) when positive.
  - `designer`: only when ASCII and ≤31 bytes.
  - `opened`: a four-digit year.
* **`maps`:** always `bg-<id>`, which is always ≤15 bytes of `[a-z0-9-]`.

**Hole images:**
* Matching titles: each title is NFKC-normalised and whitespace is removed. Its **hole
  number** is the last run of digits in the title, and its **group key** is the text
  before that run, minus trailing `-`, `_`, `号`, `洞`, `场`, `区` and a leading `第`. Ignore
  a title whose hole number is 0 or above `9 × nineCount`, or whose group key contains 6
  or more consecutive digits (camera/WeChat filenames such as `微信图片_20241121160759`).
* Which image is which hole. With one group, or groups whose numbers do not overlap,
  order does not matter. Otherwise each group must be matched to scorecard nines **by
  meaning, never by upload order**:
  - **Tokens.** Each group key and each raw scorecard table name gets a token
    (case-insensitive, NFKC):
    - compass: `n`/`north`/`北` → N, `s`/`south`/`南` → S, `e`/`east`/`东` → E,
      `w`/`west`/`西` → W, `m`/`mid`/`middle`/`center`/`centre`/`中` → M;
    - a standalone letter A–D (`A`, `A Course`, `A-course`, `A场`) → that letter;
    - `out`/`前` → OUT, `in`/`后` → IN.
    Full English compass words and OUT may occur inside compact keys. IN must be a
    whole word or follow a separator/compass word, so Spring and Links do not match.
    Single ASCII letters must be the entire group key, or standalone words in raw
    scorecard names. Chinese compass/前/后 keys must be exactly that character after
    suffix stripping, so place names such as 中山 do not match. Compass takes precedence
    over letters, then OUT/IN. An empty key is A when every other group key is a letter.
  - **Matched by name:** if every group token matches the token of exactly one
    scorecard nine, or of exactly two nines for a 1..18 group (e.g. `North Course Out`
    and `North Course In`, in API order), the groups follow those nines.
  - **Letters only:** if the scorecard names carry **no** tokens at all and every group
    token is a distinct letter, the groups follow the letters (A, B, C, D), as with
    Nine Dragons. Letters keep fixed positions: A=nine 0, B=1, C=2, D=3; missing
    letters leave missing nines, and a letter outside the course is ambiguous. An
    eighteen-hole letter group covers two consecutive nines at twice its letter index.
  - **Anything else** (unknown keys such as course names, a token with no match, or two
    groups on one nine) is ambiguous, so the course gets **no maps**. There is no
    appearance-order fallback.
  Then, for each numbering below, the first that fits decides course hole *H*:
  - **one group** (including all-empty keys), or **groups whose numbers do not overlap**
    (e.g. `A场…-1..9`, `B场…-10..18`): *H* = the number; this is checked first and needs
    no token matching;
  - **groups numbered 1..9 each**, with group count ≤ nineCount: group *g* hole *n* →
    *H* = 9g + n;
  - **groups numbered 1..18 each**, each containing a number above 9, with twice the
    group count ≤ nineCount: group *g* hole *n* → *H* = 18g + n;
  - Anything else is ambiguous, so the course gets **no maps**.
* Partial sets are fine: export every resolved *H* ≤ `9 × nineCount` that exactly one
  image claims. Holes with no image, or claimed twice, get none, and the device shows
  its normal missing-map message. Report each course's resolved/expected count.
* Conversion: PNG → RGB → **colour-aware tone map** → fit within **480×640**, keeping
  the aspect ratio, scaling up or down (LANCZOS). Plain luminance makes water and grass
  the same grey on a 4-level panel, so each source pixel's tone comes from its HSV class,
  tested in this order (h, s, v in 0..1):
  - path or white: s < 0.18 and v > 0.75 → 255;
  - water: 0.45 < h < 0.72 and s > 0.30 → 20;
  - sand: 0.08 < h < 0.17 and v > 0.60 → 245;
  - grass or trees: 0.17 ≤ h ≤ 0.45 → 60 + 190·v^1.6 (fairways and greens lighter than
    rough and trees);
  - anything else: 200·v.
  The thresholds are module constants with one host test per class.
  - `--bpp 2` (default): Floyd–Steinberg to 4 levels; 2-bit BMP with palette 0=black,
    1=dark, 2=light, 3=white.
  - `--bpp 8`: 8-bit grayscale palette BMP.
  - Both are BI_RGB, bottom-up, rows padded to 4 bytes, readable by
    `lib/GfxRenderer/Bitmap.cpp`.

**`regions.txt`:**
* Line 1 is `# golf-catalog 1 <YYYY-MM-DD> <regions> <courses>`.
* Then one line per region with at least one exported course, sorted by English name:
  `<idx>|<English name>|<count>|<first record>`, where `idx` is the two-digit, 0-based line
  order.
* Region English names come from a fixed table in the exporter covering all 31 China
  sitemap groups (中国台湾→Taiwan, 香港→Hong Kong, 澳门→Macau, 内蒙古→Inner Mongolia, …).
  An unknown region fails the export loudly.

**`index.dat`:** one **96-byte** record per exported course, sorted by region `idx`, then
name (case-insensitive), then id. All ASCII except the name field (UTF-8, here ASCII).

| Offset | Bytes | Field |
|---|---|---|
| 0 | 8 | id, zero-padded decimal |
| 9 | 2 | region idx |
| 12 | 1 | nine count `1`–`4` |
| 14 | 3 | course par (default Out/In for ≥2 nines), zero-padded |
| 18 | 2 | rating ×10 `00`–`50`, or `--` |
| 21 | 5 | reviews, zero-padded, capped 99999 |
| 27 | 1 | `Y` if at least one hole map was exported, else `N` |
| 29 | 40 | name, space-padded |
| 70 | 25 | spaces (reserved) |
| 95 | 1 | `\n` |

Bytes 8, 11, 13, 17, 20, 26, 28, 69 are `|`. Record *k* starts at byte 96·k.

### 41.4 Firmware: catalog courses are first-class (P2)

* `GolfCourse` gains only `char mapsDir[16]` (update its `static_assert`). The v2 parser
  reads optional `maps` (`[a-z0-9-]{1,15}`, else the file is rejected).
* The `baigolf` object is **not** stored in `GolfCourse`. A separate
  `GolfCourseCatalogInfo` (id, rating ×10, reviews, `scores[6]` ×10, `region[24]`, holes,
  par, yards, `designer[32]`, opened, plus a has-flag per optional field) is filled by its
  own `golfParseCatalogInfo(json, info)`. It is called only by Course info, so rounds,
  the History index and every other `GolfCourse` user stay the same size. A malformed
  `baigolf` object makes Course info show no catalog facts; it never rejects the course. Every
  `/golf/maps/...` lookup uses `mapsDir` when set, else `golfSlug(name)`, so existing
  map folders keep working.
* `GolfCourseFile` records its source (built-in / owner `/golf/courses` / catalog
  `/golf/catalog/courses`), and `CourseStore::load` honours it.
* `CourseStore::findByName` searches owner files first (an owner file named like a
  built-in **overrides** it, §7.1), then the built-ins not overridden, then the catalog
  (a sequential `index.dat` name scan, then loading `bg-<id>.json`). So rounds, resume
  and History work for catalog courses unchanged.
* Memory: catalog screens hold `regions.txt` (≤64 regions × 32 B) and, per open region,
  a `uint16_t` record list (≤512 entries) plus one page of rows. They never hold more
  than one page of names.

### 41.5 Firmware: the picker (P2 for Course Map, P3 for New round)

One picker, `GolfCoursePickerActivity(mode)`, where mode is `Browse` (Course Map) or
`Play` (New round). All levels are `GolfUiListActivity` lists (button + touch footer).

1. **Hub** rows:
   * **Recent**, shown when it has entries: up to 5 distinct course names, newest first,
     from `/golf/rounds/index.csv` across all players, each resolved by `findByName`;
     unresolved names are hidden. Courses are listed directly under the Recent row.
   * **My courses**: built-ins + `/golf/courses`, today's list.
   * **By region**: shown when `regions.txt` loads.
   With no catalog and no Recent, the hub is skipped and My courses opens directly.
2. **Regions:** `<name>` with the count as detail.
3. **Region courses:** row 1 is a sort toggle, `Sort: Rating` / `Sort: Name`
   (`STR_GOLF_SORT_RATING`/`STR_GOLF_SORT_NAME`), default Rating. Rating order is
   descending, unrated last, ties by name.
   * `index.dat` is already name-ordered within a region, so **Name order is record
     order** and needs no sort.
   * Rating order sorts the region's ordinals using a `uint8_t` rating key per record,
     read once when the region loads (0 for unrated, sorted last), with ties by
     ordinal. The sort itself reads nothing from SD.
   * Each course row has the name and the detail line
     `tr(STR_GOLF_CATALOG_ROW_FORMAT)` → `4.2/5 (37) · 27 holes`. An unrated course shows
     `tr(STR_GOLF_NO_RATING)` in place of the rating; a course with maps flag `N` appends
     ` · no maps`.
4. Picking a course: `Browse` → **Course info**; `Play` → New round setup. Back returns one level.

**Course info** (`GolfCourseInfoActivity`, read-only; also reachable for owner courses,
which show only the facts they have):
* Header: the course name.
* Facts: region · holes · par · yards; the rating line `4.2/5 from 37 reviews`; the six
  category scores as label + bar + value; designer and year when present.
* Rows: **Hole maps** (the existing browser), **Tee info** (the existing page), **Play
  this course** (the existing start flow, P3).

All new user-facing text uses `tr()` (English YAML; other languages fall back).

**`Play` mode and the Play row (P3):**
* **New round:** the main menu's New round tile opens `GolfCoursePickerActivity(Mode::Play)`
  in place of `GolfSetupActivity`'s course list.
  - The levels are the same as in Browse.
  - **My courses** in Play mode is today's New round list, unchanged.
  - Picking a course opens New round setup with `golfDefaultNineSelection`.
  - `openGolfSetup` (used by Back from round setup) opens the Play
    picker at the **same level, region, sort and selected row** the course was chosen
    from. That context is a small value kept by `GolfNavigation`, not a file.
* **Play this course:** the Course info row (`STR_GOLF_PLAY_THIS_COURSE`) appears exactly
  when the main menu offers New round (`golfDecideHomeEntry(...).showNew`). It behaves
  exactly like New round. That includes today's behaviour: starting a round while one is
  open replaces it without a prompt. Whether to confirm first is a separate decision for
  both entry points.
  - It runs the same start flow.
  - Back from that flow returns to Course info.
* Rounds started from catalog courses store the course name as usual. Resume, History,
  Recent and the in-round map glance resolve them through `findByName` (§41.4).
* Linking an owner file to a catalog id (`"baigolf":{"id":N}` in an owner course) is
  **deferred**: P3 does not merge or hide duplicates.

### 41.6 Acceptance for P1

* Host tests `python3 scripts/test_baigolf_export.py` run on synthetic fixtures under
  `scripts/fixtures/baigolf/`. They cover every bullet in §41.3: nine split and naming,
  SI drop, tee mapping and yardless, name shortening and dedupe, image title mapping for
  numeric, lettered and full-width titles, and the overview ignored. They also cover
  byte-exact `index.dat` offsets and sort, `regions.txt`, determinism, and the refusal to
  write inside a git work tree.
* A host CTest `golf_catalog_check` (in `test/`) takes a directory from the
  `GOLF_CATALOG_DIR` environment variable (skips when unset) and parses every
  `golf/catalog/courses/*.json` with the firmware's v2 parser. Every file must parse.
* A live smoke run, `--ids 533,589,611,605,623`, exports all five. Course 611 has nines
  Ocean/Lake/Quarry with par and Black/Blue/Red yards equal to the owner's hand-entered
  `~/golf-sd-backup/2026-10-24-courses-v2/nine-dragons-hill.json` (read-only, not
  copied into the repo), and 27 maps.

## 42. Hole map in the round menu (v8)

*Added 2026-10-25, owner request.* The §26 MENU long-press stays. The scoring page's round
menu (`GolfRoundMenuActivity`, MENU short press) also gains **Hole map** as its
**second row**, so the map is discoverable without the long press. The rows become: View
card, **Hole map**, Abandon round, Finish round, Send, Tips.

* The label is `tr(STR_GOLF_HOLE_MAP)` (English "Hole map").
* The row opens the same `GolfCourseMapActivity` with the same arguments as
  `GolfScoringActivity::openCourseMap()`: the live round's current hole, holeCount,
  course name and `golfCourseHoleNumber(...)`. Share one helper rather than duplicating
  the call.
* It opens as a child of the menu, so **Back returns to the menu**, like View card and
  Tips. Back from the menu returns to scoring on the same hole and player.
* The row is read-only and never mutates the round. A missing map shows §26's normal
  missing-map message.
* The menu's row handling uses named row constants or an enum, not bare indices, so
  inserting a row cannot silently shift Finish or Abandon.

## 43. The course picker in blocks (v8)

*Owner-approved 2026-10-25. Mocks, 1:1: `docs/golf/design/catalog-blocks.html`.* This section
restyles the §41.5 picker (both modes) and Course info in the main menu's vocabulary. It
covers bordered blocks, the focused block drawn inverted, a big figure where a number
matters, and a detail box. Levels, Back behaviour, the return context, Play visibility and
memory bounds from §41.4–41.5 are unchanged. It applies on the X4 and the X4 Pro.

### 43.1 Shared drawing

The main menu's tile strip and bordered detail box are factored out of
`GolfHomeActivity::buildScreen` into a shared golf component, as §34.3 anticipated, and
reused here. **The main menu must render pixel-identically on the X4 after the refactor.**
Pure layout (tile widths, grid cell rects, card rects, hit-tests, page counts) is
`constexpr` in `GolfUiLayout.h` and host-tested.

New Lucide tile icons are added to `golfTileIcons.manifest` and regenerated at 16/24/32 px:
`history` (Recent), `flag` (My courses, Play), `map-pin` (By region), `map` (Hole maps,
already present) and `table` (Tee info). Existing icons stay byte-identical. Stock Lucide
SVGs are MIT-licensed; fetch only those files.

### 43.2 Hub

* A top tile strip with **My courses** (`flag`) and, when the catalog is present,
  **By region** (`map-pin`). The strip keeps the main menu's 112 px height, icon and
  label geometry, with label only and no sub-line.
* When Recent is non-empty, up to **5 most recently played courses** (newest first) are
  listed directly on the Hub under a **Recent** heading, each directly tappable/selectable
  without an extra hop. Full course cards (`drawCourseCard`, 96–104 px) are used whenever
  all entries fit (e.g. portrait and 1–2 entries in landscape); compact single-line rows
  (`drawCompactCourseRow`) keep all 5 visible without scrolling when height is tighter
  (landscape with 3–5 entries). Fresh entry defaults selection to the most recent course.
* When Recent is empty and the catalog is present, the detail box describes the focused
  tile (`N on card` for My courses; `N courses · R regions · M with hole maps` for By
  region). With no catalog and no Recent, the hub is skipped (§41.5).
* Confirm reads **Start** on a recent course in Play mode and **Open** otherwise.
  Left/Right and the side rocker move between tiles and recent courses; touch taps any
  tile or recent course directly.

### 43.3 Regions

* A **2-column grid of blocks**, 5 rows (10 per page). Each block shows the region name
  and its course count as a big figure with the label `courses`.
* **Order: course count descending**, ties A–Z. The device sorts the ≤64 entries it
  already holds, so no file format changes.
* Below the grid there is a page indicator, `p / n` plus pips.
* Every button steps through blocks in reading order, wrapping onto the next or previous
  page. Confirm opens the region. Touch: tap a block; a horizontal swipe turns the page.

### 43.4 Course cards

These cards are used by Region courses, Recent and My courses.

* A full-width card, at least 96 px tall. The name sits on the first line, ellipsised.
  The sub-line reads `N holes · par P · maps` or `· no maps`.
* On the right is a big figure:
  - catalog courses: the rating `x.y`, with `N reviews` underneath, or `—` when unrated;
  - owner courses (My courses, or a Recent course resolved to an owner file): **par**,
    with `par` underneath, as on today's §22.2 rows.
* **Region courses** add a two-block **sort segment** (`Rating` | `Name`) as the first
  focusable item on page 1. The active sort uses solid inverted fill (`StateSelected`);
  on button-only boards an outer stroke shows focus when row 0 is selected. Confirm on it,
  or a touch on either half, sets the sort.
* Confirm on a card reads **Start** in Play mode and **Open** in Browse mode.
* At most one page of names is held in memory (§41.4).

### 43.5 Course info

* The header block holds the name, then `region · N holes · par P · Y yd`.
* Below it is a tile strip identical to the main menu's (112 px, label only): **Play**
  (`flag`, only under the §41.5 rule), **Hole maps** (`map`) and **Tee info** (`table`). These tiles are the only focusable items.
  Confirm reads Start / Open / Open, following the tile.
* Below the tiles, read-only:
  - the rating as a big `x.y / 5` with `from N reviews`;
  - six labelled bars (Greens, Difficulty, Caddies, Value, Clubhouse, Food) with their
    values;
  - a line `Nines: A · B · C`, then `Designer … · opened YYYY` when known.
* Owner courses without catalog facts show the header, the tiles, and holes, par, yards
  and nines only.

## 44. Footerless touch screens and in-round controls

*Owner decision 2026-10-25.* §37.3 drew a four-cell touch footer on every golf screen on the
X4 Pro. On a touch board (`mappedInput.hasTouch()`), golf screens now draw **no footer and
reserve no footer height**. Only the temporary Mark and fairway sheets reserve
space for their own actions.

**Nothing changes on the X4**, where the footer labels the physical buttons.

**Back on touch boards** is the host's left-edge swipe (plus the Home key).
Except on the scoring page itself (§39), paging must ignore a swipe that the
host classifies as Back. The round menu and scoring sheets still use Back.

Every action a footer cell performed must stay reachable by touch:

| Screen | Footer action without its own touch target | Touch replacement |
|---|---|---|
| Main menu, History chooser, picker hub, Course info | Open / Start / ◀ ▶ | tap the tile |
| All `GolfUiListActivity` lists | Select / ▲ ▼ | tap the row; Up/Down buttons and list scrolling |
| Scorecard (Card), Tee info | ◀ ▶ tab | tap the tab/pill **or** horizontal swipe (portrait Scorecard stacks holes 1–9 vertically; landscape keeps horizontal table) |
| Course-map browser | ◀ ▶ hole, **Tee** | horizontal swipe (existing); **tap the hole band** (chevron cue `›`) opens Tee info |
| Archived round menu | Select / ▲ ▼ | 2-column (landscape 3-column) icon tiles (**View card**, **Hole by hole**, **Statistics**, **Recap**, **Side games**, **Send to phone**) + bottom icon buttons (**Edit round**, **Delete round / Remove player**) |
| History player picker & rounds | Select / ▲ ▼ | solo golfers auto-open **History choice** and return to Golf Home on Back; archived rounds render as big-figure cards |
| Round summary & Trends | Back / Send / Recap | left-aligned labels with right-aligned bold values; Summary **Send** button carries smartphone icon and, for a finished round, shares its bar with **Recap** (book icon); Messages wrap up to 4 lines |
| Round recap | Back, Side games when available, ◀ ▶ player | **Side games** when available (§50.2); player name pills or horizontal swipe; left-edge swipe is Back |
| Side games | Back only | left-edge swipe |
| Hole review, Tip note, Round export pages | ◀ ▶ | **new** horizontal swipe, left = next, right = previous |
| Round export | Next / Previous page (Confirm), Done (Back) | the horizontal swipe toggles Join ↔ Report; the left-edge swipe is Done; no extra block |
| New round setup | Select, adjust, Start | Tap a nine, count, name, tee or Start round |
| Statistics, Trends, messages | Back only | left-edge swipe |
| Career stats | Back, **More** (next page) | left-edge swipe; More = the side Up/Down page buttons (existing) **and** a horizontal swipe, left = next, right = previous |
| Scoring | Menu, Mark, Field, Prev, Next | Tap the hole row, hold a scoring row, tap the focused number, or swipe right/left |
| Mark and fairway sheets | Back / Confirm or Skip / Done / Hit / Missed | The sheet keeps its own actions and owns side-button navigation |

**Scoring on X4 Pro.** These bindings supersede the earlier scoring footer and
counter shortcuts on touch boards. The left side button subtracts from the
focused field (including the usual marker undo), and the right adds to it.
Each press acts once without changing holes. Swipe left for the next hole
or right for the previous hole. Tap the player name in a multiplayer header
to cycle through enabled players on this hole. Neither swiping nor switching
players accepts a par preview.

Tap an unfocused row to select it. On the focused row, tap left to subtract,
right to add or the centre to cycle fields. On To Score Zone, the centre uses
the normal Confirm action: accept a pending par if present, then advance the
turn. Hold In 100 or To Score Zone to open Mark for that field, even if it
wasn't selected. Putts has no Mark action. The FW chip remains independent.

Only a tap on the hole row (including the number, dots, par or yardage) opens
the round menu. View card, Hole map, Send to phone, Tips and Side games use the Golf Home
tile style. Finish and Abandon are separate confirmed actions. Editing omits
Send and Side games and replaces those actions with Save changes and Discard changes.
Back returns to the same player and hole.

The worker's report lists every golf screen with every action and how it is reached on the
X4 Pro. Any action that cannot be reached means the work is not done.

## 45. Recent shows a count; search the catalog from By region (v8)

*Owner feedback 2026-10-26.*

### 45.1 Recent courses inline on the Hub

Superseded by §43.2: instead of a separate **Recent** tile and count-only detail box,
up to 5 recent courses appear directly under the **Recent** heading on the Hub so a
recent course starts in one tap.

### 45.2 Search courses

* **Entry.** The Regions level (§43.3) gains a full-width **Search courses** bar (Lucide
  `search` icon plus the label `tr(STR_GOLF_SEARCH_COURSES)`) above the grid, the same
  height as the §43.4 sort segment. It is the first focusable item. Confirm or a tap
  opens the existing `KeyboardEntryActivity`, titled `tr(STR_GOLF_SEARCH_COURSES)`, with a
  limit of 24 characters, the same component Player setup uses for names.
* **Grid.** The grid keeps 10 regions per page below the bar. If the bar leaves less than
  5 rows of at least 56 px, the grid drops to 4 rows (8 per page); choose by measured
  height, not by device.
* **Matching** runs over every catalog course: one sequential `index.dat` read, the same
  scan as `findCatalogByName`. The query and the 40-byte record name are compared after
  ASCII case-folding. Split the query on spaces; a course matches when **every** word is
  a substring of its name. An empty or all-space query returns to Regions without a
  search.
* **Results** form a new picker level, `Search`, listing matching ordinals (cap 512). It
  shows the same §43.4 course cards and sort segment as Region courses, defaulting to
  Rating.
  - The header reads `"<query>" · N`.
  - Zero matches shows `tr(STR_GOLF_NO_COURSES_MATCH)` with Back only.
  - Picking a card behaves as in Region courses: Start in Play mode, Open → Course info in
    Browse mode.
* **Back.** Back from Results returns to Regions with the search bar focused. The §41.5
  return context also records the Search level and the query (`char[25]`, RAM only), so
  Back from round setup returns to the same results and row.
* **Sorting without re-reading SD.** The single matching scan stores, per match, the
  ordinal, the rating key (as in §41.5) and the first 12 bytes of the ASCII case-folded
  name. Both sorts then run in RAM with zero SD reads:
  - Rating: key descending, ties by ordinal;
  - Name: prefix, ties by ordinal.
  This sort-key array (≤512 × 15 B ≈ 7.5 KB) is allocated with `makeUniqueNoThrow` when
  Results opens and freed when Results is left. On OOM, log it and show Results in index
  order with the sort segment hidden.
* **Cap:** keep the first 512 matches in index order, then sort those. When capped, the
  header reads `"<query>" · 512+` so the owner knows to narrow the search.
* **Memory:** apart from that sort-key array, nothing new beyond the existing ordinal list
  and one query buffer. The scan reads one 96-byte record at a time.
* **Both devices:** the X4 types with its buttons (slow but complete), and the X4 Pro with
  the touch keyboard.

## 46. Quick fairway hit: a chip, a prompt on leaving the hole, and "not answered" (v8)

*Owner request 2026-10-26: "I always forget to mark the fairway hit."* Today (§31) the
fairway is a checkbox three presses deep in the Mark sheet. A forgotten hole is stored as a
**miss**, which quietly lowers fairway %. Three changes fix both problems. The §31.2
eligibility rule is unchanged: par-4/5 holes, or every hole on a par-free course. For short,
an **eligible hole** below is an eligible hole the player has a score on.

### 46.1 Three states: hit, missed, not answered

* `GolfPlayerScore` gains `uint8_t fairwayAnswered[3]`, the same bit shape as `fairwayHit`
  (§31.5): bit set = the player answered for that hole.
  - Answered with the hit bit set means **hit**.
  - Answered with the hit bit clear means **missed**.
  - Not answered means **no answer**; the hit bit is then clear.
  Update the size `static_assert`s. Accessors sit next to the §31.5 ones:
  `golfFairwayState(score, hole)` → `{None, Hit, Missed}` and
  `golfSetFairwayState(score, hole, state)`. Seeding (§13.1) runs before any change, as
  for every mutation.
* **Round file / `state.json`:** each player object gains an optional `"fairwaysAnswered"`
  18-element `0/1` array. There is **no version bump**, the same approach as §40's `nines`.
  - Absent, in every older file: an eligible hole counts as answered (hit or miss, as its
    `fairways` bit says), so legacy rounds keep exactly the statistics they had.
  - Present but malformed: the round is rejected, like any malformed per-hole array.
* **Statistics:** the FIR denominator becomes **answered** eligible holes, through
  `golfFairwaysAnswered(round, score)`, which replaces the denominator use of
  `golfFairwaysEligible`. The numerator is unchanged. `index.csv` keeps its v5 columns;
  `fairwayHoles` simply holds the answered count. History, Trends and Career stats
  therefore need no change and stay correct for old rows. In the **phone report**, the
  per-hole fairway value for an eligible hole with no answer is `null` (rendered as `—`),
  not `false`, so a forgotten hole never reads as a miss. Legacy rounds are unaffected:
  every eligible hole counts as answered. Rebuild (§31.6)
  uses the same rule, including legacy files.

### 46.2 The FW chip in the To Score Zone row

*Revised 2026-10-26 (owner): the chip moves from the hole band into the To Score Zone row.*

* On every §31.2-eligible hole, from the moment it is current and scored or not, the
  current player's **To Score Zone** counter row (`ScoringLayout::counters` for that field)
  shows a **FW chip** at its **right end**. The chip draws **no border or fill** (owner
  2026-10-26), only the text `FW` and the state icon, both centred in its rect. Its
  tap rect is unchanged. The icons are:
  Lucide `circle` = no answer, `circle-check` = hit, `circle-x` = missed. Use the icons
  `circle` and `circle-x` (16 and 24 px) already added. It never appears on non-eligible
  holes, and the hole band no longer has a chip.
* **Chip geometry:** full row height, width `max(56, min(row height, rightThird / 2))` px.
  On the 480 px portrait panel that is 80 px, so the chip never reaches the centre third
  and +1 keeps the other half of the right third. It sits **flush with the
  row's right edge** (0 px inset, so no sliver of +1 remains beyond it). Visual padding
  goes inside the chip's own rect. The chip replaces the §31.3 marker beside the To Score Zone number, which
  is removed because the chip shows the same state in the same row.
* **Tap zones in that row** (§38.1, revised): the row is still split into thirds of its
  **full** width. Left third = −1 and centre third = Confirm on the focused row (§44). The right
  third = +1 **minus the chip rect**, so on eligible holes +1 is narrower by exactly the
  chip's width. Boundaries are deterministic. The classifier stays a host-tested
  `constexpr` in `GolfUiLayout.h` and gains a `Fairway` zone. On non-eligible holes the
  row is exactly as in §38.
* **Touch:** tapping the chip cycles **no answer → hit → missed → no answer**, whether or
  not the row is selected. It does not change the selected row or count a stroke.
  Setting a state on an unscored hole seeds it first (§13.1/§31.5).
* **X4 (buttons):** the chip shows the state in the same place. On an eligible hole's To
  Score Zone field, the Mark sheet opens with the **Fairway** row highlighted first, and
  that row is the same three-state cycle, so Confirm, Confirm records a hit.
* `golfFairwayChipVisible(round, hole)` remains the single rule for drawing, tapping and
  the zone split.

### 46.3 Ask on leaving the hole

* **When:** the current hole changes by any means (NEXT/PREV, a hole-band swipe, a
  nine-strip tap, an auto-advance) away from a hole that is eligible for at least one
  enabled player with a score and no answer. Each hole asks **at most once per scoring
  session**, tracked in an activity RAM bitmask that is never saved. After a reboot it
  may ask again, which is acceptable.
* **What:** an in-place sheet like the Mark sheet, titled `Fairway · hole N`.
  * **Rows:** one per such player, showing the name and the current answer icon
    (`circle` / `circle-check` / `circle-x`). One row is selected, the first unanswered
    one. Touch: tap a row to select it. X4: the rocker moves the selection.
  * **Footer (both boards, owner 2026-10-26):** **Skip · Done · Hit · Missed**. Hit and
    Missed sit in the Previous/Next positions, so on the X4 ◀ = Hit and ▶ = Missed, and on
    the X4 Pro they are tapped.
  * Hit or Missed answers the selected row, then moves the selection to the next
    unanswered row. When every row is answered, the sheet closes and the interrupted hole
    change completes. With one player, one tap or press finishes it.
  * **Done** (Confirm, or a Power-as-Confirm click) closes the sheet. **Skip** (Back) also
    closes it. Either way, answers already given are kept and the rest stay unanswered.
  * It asks on any move away, backwards included, so the rule is simple and predictable.
* **Never blocks scoring.** Any input not meant for the sheet behaves like Skip:
  - MENU or a MENU long press simply skips (it does not also open the menu or map);
  - the Home key skips, then goes Home normally;
  - on the Pro, a tap outside the sheet.
  The sheet adds no new save path; its answers go through the §46.1 setter.
* **Finish and Abandon** do not show the prompt. That is the optional "remind at Finish"
  idea, which the owner did not choose.

### 46.4 Tests and limits

Host tests, synthetic only:
* the three-state accessors;
* the legacy rule for a file without `fairwaysAnswered`;
* the FIR numerator and denominator for hit/miss/none mixes;
* the chip cycle order;
* the prompt trigger: which players are asked, at most once per hole, and none on
  non-eligible or unscored holes;
* JSON round trip, including a malformed `fairwaysAnswered`.

RAM: three bytes per player plus a 3-byte prompted mask; the sheet reuses the Mark sheet
drawing.

## 47. Player count on the New round screen

Sections 40.10 and 40.11 supersede the separate count and roster screens. On touch
boards the four numbered controls update the roster immediately. The selected
number has a solid fill. Start round stays at the bottom for every count.
`GolfRoundSetupLayout.h` defines the shared display and touch geometry.

## 48. Edit a past round from History (v8)

*Owner request and decisions, 2026-10-29.* History → a player → Rounds → a round's menu
(`GolfHistoryRoundMenuActivity`) gains **Edit round**. It edits **hole scores and marks
only**, for every enabled player of that round: In 100, Out 100, putts, hazard/OB marks,
the fairway state (§46.1) and the greenside bunker (§33). Course, date, tees, nines, hole
count and player names are fixed.

### 48.1 Entry and the one-session rule

* **Edit round** is a row in the round menu, placed after Hole by hole.
* **One session at a time:**
  - If a live round exists (`golfReadHomeEntry().showResume`, i.e. `/golf/state.json`
    resumable), the row opens a message, `tr(STR_GOLF_EDIT_BLOCKED)` ("Finish or abandon
    the round in progress first."), with Back.
  - If an edit session already exists, the row resumes that session when it is for the
    same file; otherwise it shows `tr(STR_GOLF_EDIT_PENDING)` ("Save or discard the
    other edit first.").

### 48.2 The edit session

* Opening loads the archived round file into a **separate** edit store,
  `/golf/edit.json`. It is persisted exactly like `state.json` (the same JSON, plus
  `"editOf": "<round filename>"`) and never touches `state.json`.
* Scoring runs on the edit store **in Edit mode**:
  - The header reads `tr(STR_GOLF_EDITING_FORMAT)` → `Editing · <date>`.
  - Hole navigation, player switching, the counters, the Mark sheet, the FW chip and the
    §46.3 prompt all behave as in play.
  - Seeding and every mutation rule are unchanged.
  - The round is never "archived" during editing, so `rejectArchivedMutation()` does not
    fire.
* The scoring screen reads and writes through whichever store is active, so live play and
  editing share one code path. **Do not duplicate the scoring screen.** Pass the store
  (or a small `GolfRoundSession` interface) in, and keep live play behaviourally
  identical.
* **Round menu in Edit mode:** View card, Hole map, **Save changes**, **Discard
  changes**, Tips. Finish, Abandon and Send are hidden.
  - **Discard** asks for confirmation (`ConfirmationActivity`), then deletes
    `/golf/edit.json` and returns to the History round menu. The archive is untouched.
  - **Save** asks for confirmation, then runs 48.3, then returns to the History round
    menu, whose figures now reflect the edit.
* **Reboot or Home mid-edit:** `edit.json` persists. On the main menu, the Resume slot
  becomes **Resume edit** (`tr(STR_GOLF_RESUME_EDIT)`) and New round is hidden until the
  edit is saved or discarded. Resuming reopens Scoring in Edit mode at the saved hole and
  player.

### 48.3 Saving: `RoundArchive::replace(filename, editedRound)`

Saving uses the same transactional order as `removePlayer` (§36):

1. Recover the live index and validate the filename.
2. Drop the file's index group.
3. **Replace the primary without ever losing it** (`writeVerifiedRound` truncates in place
   and deletes on failure, so it must not touch the live primary here):
   - write and verify `<stem>.json.new`;
   - rename the primary to `<stem>.json.old`;
   - rename `.new` to the primary;
   - delete `.old` only after steps 4 and 5 succeed.
   On any failure before the index commit (step 4), restore `.old` to the primary and
   delete `.new`. The filename, sequence number and every non-editable field stay
   byte-for-byte as loaded.
   **Boot recovery** (`RoundArchive::recoverIndex`):
   - primary missing but `.old` present: rename `.old` back;
   - a stray `.new`: delete it;
   - primary and `.old` both present: the replace had published. **Complete the
     interrupted edit before deleting `.old`.** If
     `/golf-backup/rounds/<filename>.json` differs byte-wise from the primary, rotate it
     into `edits/` and write and verify a backup of the primary, as in step 5. This keeps
     a recovered edit restorable. Only a `.old` triggers this path; plain archival is
     unaffected;
   - then the normal §21.3 rebuild restores any missing index group.
   History scans must ignore `.new`/`.old` files.
4. Re-append the file's index group, with stats recomputed for every enabled player:
   strokes, par, putts, In/Out, hazards, OB, fairways/fairwayHoles, GIR. It goes at the
   same position (rows stay in date order). The edit is **committed** once this succeeds.
5. **Rotate the backup after commit.** The backup stays append-only; nothing is deleted:
   - move `/golf-backup/rounds/<filename>.json` to
     `/golf-backup/rounds/edits/<stem>.<n>.json`, where *n* is the next free integer
     from 1 and `edits/` is created if needed;
   - write the edited round as the new `/golf-backup/rounds/<filename>.json` and verify
     it.
   §27.1's restore copies only `rounds/*.json`, so a restore brings back the latest edit,
   and `edits/` keeps every earlier version. If rotation fails, return
   `CommittedCleanupPending` and retain `.old` so boot recovery completes the backup.
6. Delete `/golf/edit.json`. If only this cleanup fails, Save reports **success**
   (`CommittedCleanupPending`, as archival does) and the deletion is retried later:
   - on the next Home entry or boot, an `edit.json` whose scores equal its `editOf`
     primary is deleted silently;
   - one that differs is offered as Resume edit.

**Failure before commit** leaves the round file as the source of truth, recoverable by
the existing §21.3 index rebuild. The primary and backup remain unchanged, and the edit
session is **not** deleted, so the owner can retry Save. Such an error shows
`tr(STR_GOLF_EDIT_SAVE_ERROR)`. After commit, backup or cleanup failures report success
with `CommittedCleanupPending`; recovery completes them without asking the owner to
save again.

**Memory:** reuse the existing `ArchiveScratch` pattern (`makeUniqueNoThrow`, freed after
Save). The edit store lives in the same RAM slot the live round uses; only one session
exists at a time (48.1).

### 48.4 Tests

Host tests, synthetic only:
* `replace()` round trip: index rows recomputed, row order kept, non-editable fields
  byte-identical, backup rotated to `edits/<stem>.1.json` and then `.2.json`;
* failure after the index drop leaves a rebuildable state and keeps `edit.json`;
* `edit.json` load and resume, including `editOf`;
* Edit-mode round-menu rows;
* the one-session rules (live round blocks; another file's edit blocks; the same file
  resumes);
* Home showing Resume edit.

Every existing live-play test must still pass, unchanged.

## 49. One-scan round export: the round inside a QR code (v8)

*Owner decision 2026-10-31.* Export today takes two QR scans and moves the phone onto the
device's Wi-Fi. **Send** now shows one QR code that carries the whole round. The iPhone camera
opens a static report page that decodes it locally. The Wi-Fi export stays as a fallback.

### 49.1 The flow

* **Send** (Round menu, Round summary, History round menu) opens the **QR page** first:
  title `tr(STR_GOLF_SCAN_TO_SEND)`, the course and date, and one large QR code.
* The existing Wi-Fi export pages follow it: on the X4 Pro swipe left, on the X4 press ▶. A
  small hint, `tr(STR_GOLF_WIFI_EXPORT_HINT)`, names them. Back leaves as today.
* The Wi-Fi server, and the access point, start **only** when those pages open, not for
  the QR page, so a one-scan send uses no radio.
* If the payload does not fit (49.3), Send opens the Wi-Fi pages directly.

### 49.2 The link

`https://lucidedream.github.io/scorecard/r/#<payload>`, where `<payload>` is base64url
without padding. Everything after `#` stays on the phone: browsers do not send fragments to
servers. No analytics, no external scripts and no network request carries round data.
The base URL is a single constant.

### 49.3 Payload format v1

Binary, versioned by its first byte (`1`), packed, then base64url. It is documented
byte-for-byte in `docs/golf/qr-export-format.md`.

Contents:
* date, hole count, per-hole par (and SI when present);
* the course name, the nine names;
* per enabled player:
  - name and tee;
  - per-hole In 100, Out 100 and putts;
  - hazard and OB counts;
  - the three-state fairway (§46.1);
  - the greenside bunker bit.

Also included: compact flags (in-progress/archived, recorded/repaired provenance), each
player's original slot, and the round's nine indices. Nine **names** are resolved on the
device at encode time (`CourseStore::findByName`) and written to the payload; if the course
is unavailable they are omitted and the page shows the hole numbers only. Yardages and
penalty event detail are not carried: the CSV keeps its columns with those cells blank.
A summary-only History row (no hole data) goes straight to the Wi-Fi pages.

Rules:
* Values that fit a nibble use a nibble, with an escape for larger counts.
* Strings are UTF-8 with a length prefix.
* Totals and statistics are **not** stored; the page derives them with the same formulas
  as `GolfStats`.
* Target: a full 18-hole round with 4 players under 480 bytes before base64url.
* The encoder is pure and host-tested. It writes into a fixed buffer and returns false when
  the link would exceed the QR capacity.

### 49.4 The QR code

`GolfQrCode` grows from version 5 to **version 20, ECC M** (byte mode, 666 bytes), and picks
the smallest version that fits. Workspace is allocated with `makeUniqueNoThrow` on entering
the QR page and freed on leaving; the small Wi-Fi codes keep working unchanged. Draw it
at the largest whole-pixel module size that fits the body with a 4-module quiet zone, with no
dithering, using a full refresh so scanning sees maximum contrast.

### 49.5 The report page

A single self-contained static page at `site/r/index.html` (no external fonts, scripts or
trackers), plus a web manifest and a service worker, so it works offline after the
first visit. It decodes the fragment and shows:
* course, date, nines;
* each player's score, to-par and hole-by-hole table (par, strokes, putts, marks);
* fairways and greens in regulation, with `—` for a hole with no fairway answer.

It looks like the current phone report and reads well on an iPhone in light and dark.

**Share** uses the Web Share API, offering a text summary and a CSV file in the same
columns as `/round.csv`; if file sharing is unavailable, it falls back to copying the
text. An empty or invalid fragment shows a short, plain message.

Publishing is GitHub Pages from `site/`. Enabling Pages is an owner-approved step done at
merge time, not by a worker.

### 49.6 Tests

Host tests, synthetic data only:
* encoder size bound for 4 players and 18 holes, including long names;
* escape values, the three fairway states, nine-hole rounds;
* over-capacity returns false;
* QR version selection, and a module-matrix check against a reference vector for a large
  version;
* a **cross-language round trip**: fixture → C++ encoder → the page's own JS decoder (run
  under `node`) → fields equal, and derived totals equal `GolfStats`.

### 49.7 The page matches the full report (owner feedback 2026-10-31)

The first version dropped most of the Wi-Fi report, including the agent file. The scanned page
must carry the **same detail as `/round.html` and `/round.txt`**.

* **Agent file:** Share's primary file is `scorecard-round.txt`, the same content as the
  device's `/round.txt` (`GolfExportFormat::Text`), including its dictionary, summary,
  hole-by-hole and worst-holes sections. The CSV is still offered alongside it. The JS
  formatter reuses the same label text as `GolfExportStrings`/`english.yaml`.
  For multiple players, one file contains a complete report per enabled player in original
  slot order, with clear player separators; a single-player file has no separator.
* **Page:** shows everything `/round.html` shows:
  - per player: score, to par, thru, front and back totals, long/short game, In 100,
    Out 100, putts, one-putts, three-putts, penalty strokes, hazards, OB, fairways, GIR
    and worst holes;
  - per hole: par, SI, yards, In 100, Out 100, putts, strokes, FW, GIR and marks.
  All of this is derived with the same formulas as `GolfStats`.
* **Payload format 2:** first byte `2`, adding per-hole **yards** at 10 bits each, stored
  once per distinct tee and referenced by each player. Target: a 4-tee, 4-player, 18-hole
  round fits the version 20 ECC M link limit. If it does not, the encoder drops yards
  (flag cleared) before giving up; the page then shows `—` and the text file omits them.
  The page still reads format 1.
* **Penalty event order** is not carried. Per-hole hazard and OB counts are; the text
  file's events line lists those counts for each hole.
* **Test:** for shared fixtures, the page's text output equals the C++ `Text` export byte
  for byte, apart from the documented event-order difference, which is normalised in the
  test. Derived figures equal `GolfStats`.

### 49.8 Undated rounds on the report page (owner 2026-10-31)

A round's date comes from the device clock at archive time, and it is blank when the clock
was never synced.

* When the payload has no date, the page shows a **Date** field (`<input type="date">`)
  defaulting to the phone's local today, editable. The header, the text file and the CSV use
  it. It is marked as entered on the phone: the text file's date line reads
  `<date> (set on phone)`. A round that has a device date shows it read-only, with no
  field.
* Shared filenames carry the date when known: `scorecard-round-YYYY-MM-DD.txt` and `.csv`.
* The chosen date lives only on the page; it is not written back to the device.
* The byte-for-byte text test still applies to rounds with a device date. Add a test for
  the undated path.

## 50. Side games and round recap

Both are read-only views derived from stored scores. They add no persisted field, file
format or setting.

### 50.1 Side games

Gross scores only; there is no handicap or net scoring. A hole counts for a player once
it is stored; the seeded par preview on the scoring screen does not count.

* **Skins:** participants are enabled players with a score on at least one hole; with
  fewer than two, all skins are zero. A hole every participant has a score on counts. A
  hole only some have counts once it is finished (the round is archived, or a
  participant has a score on a later hole in card order), so a pickup cannot win it. A
  hole nobody has a score on never counts and adds nothing to the pot. On a counted
  hole the lowest entered score alone wins the skin plus any carried, even if it is the
  only score; a tie for lowest carries.
* **Stableford points:** `max(0, 2 - (strokes - par))` per hole. Requires every hole to
  have a known par.
* **Match play** (two or more players): each player against the first enabled player,
  over holes both have entered. Holes stop counting once the lead exceeds the holes left.
  Shown as `AS`, `n UP`, `n DN`, or `Won n&m` / `Lost n&m`.
* **Entry points:** the round menu (not while editing a past round), the History round
  menu, and the recap.
* **Layout (both orientations):** left-aligned names, right-aligned bold values, a 2 px
  rule under the header and 1 px under each player. The match column has room for a
  result such as `Won 10&8`. These are totals and standings, not marked hole scores.

### 50.2 Round recap

One player's archived round. It opens on the summary's or History player; with two or
more enabled players, previous/next pages through them, wrapping and skipping disabled
slots. Button boards use the Previous/Next footer and side buttons. Touch boards show
one name pill per player (active one solid; tapping it does nothing) and also page by
horizontal swipe. Each switch recomputes both sections, including a new history scan;
nothing is cached per player.

Rows use the shared stat style (left label, right-aligned bold value, 1 px rule) under
inverted section headers. A wide screen puts Highlights and Personal bests in two
columns. Recap offers **Side games** for a group or a solo round with all pars known.
It uses a bottom button on touch boards and Confirm on button boards.

* **Highlights** (needs known pars): holes under par, pars, best and worst hole (the
  first on a tie), and the longest run of consecutive holes at par or better. Best and
  worst show the hole number, score relative to par and gross strokes with the same
  compact marks as the live strip (§5.1).
* **Personal bests** (needs all 18 holes): lowest round, lowest nine, fewest putts, most
  pars and longest bogey-free run, using the Career Stats definitions (§33.4). This round
  must beat every *other* archived round; ties and a first round do not count. The last
  two need known pars in this round and in at least one other complete round, so the
  first round with pars is not a record. A round with 0 recorded putts sets no putts
  record (§33.4). Like Career Stats, the comparison covers at most the newest 50 rounds,
  and unreadable round files are skipped.
* **Entry points:** the finished-round summary (**Recap** beside **Send to phone**; the
  Next button on button boards) and the History round menu.

Career Stats and the recap share `golfScanCareer()`. One pass through the index keeps
the newest 50 filenames for the selected player. The scan reads those archives newest
first and skips the current filename when comparing personal bests.

## 51. Personal Majors and card editions (X4 Pro)

**History → player → Majors** shows the four championship seals for that stable
player slot. A complete 9- or 18-hole round archived from Monday through Sunday
of a championship earns that stamp. All holes need an entered score for that
player; penalties alone do not count. The rule is independent of Home artwork,
including the longer photo window. Undated and future rounds do not qualify.
With no valid clock the screen asks for a clock sync rather than reporting zero.

A filled seal indicates an earned stamp. Each row shows the newest qualifying
date, holes and gross, plus course where space allows. On a date tie the last
qualifying index row wins. Four distinct seals across any years earn a
**Personal Grand Slam**. Back returns to the same History chooser.

Only opening Majors runs the collection scan. History owns index recovery;
Majors validates and reads the live index one 128-byte block per loop and
checks candidate dates, slot and completion against the archived JSON.
Back cancels the scan and releases the open file. One temporary allocation
holds the reusable scan buffers, and only four
score summaries survive the scan. Read failures on individual candidates
show an incomplete-data notice; an index read failure publishes no collection.
The next visit reflects edits and deletions. The newest-50 window for Trends
and Stats is unchanged.

Finished summaries and archived **View card** show the date and the existing
`round-NNNN-` archive sequence as an edition number when space permits.
It identifies the local archive, not a global or permanent serial. An outlined
emblem is decorative. A filled seal and player number identify an earned stamp
for the summary or History-selected player. Live cards and CSV-only fallback
summaries have no imprint. No new file, QR field or index column is needed.
