# Round QR payload formats 1 and 2

The link prefix is `GOLF_REPORT_BASE_URL` in `src/golf/GolfQrPayload.h`.
Its fragment is unpadded, canonical base64url (RFC 4648 §5) of the binary below.
The entire link is limited to 666 UTF-8 bytes (QR version 20, byte mode, ECC M).
No compression, totals, checksums, padding bytes, or native structs are stored.
All fixtures in this repository are synthetic. Firmware now emits format 2;
the page continues to decode existing format-1 links.

## Format 1 (legacy)

### Byte header

| Offset | Meaning |
| --- | --- |
| 0 | Version, exactly 1 |
| 1 | Flags: bit 0 SI present, 1 archived (clear: in progress), 2 penalties recorded, 3 fairways recorded, 4 repaired; bits 5–7 zero |
| 2–3 | Packed date, little endian: `(year-2000)<<9 \| month<<5 \| day`; 0 means unset |
| 4 | Hole count: 9 or 18 |
| 5 | Enabled player count: 1–4 |
| 6–7 | Original selected course-nine indices; 0–3, or 255 if unspecified/absent |

Immediately following: course name, then one nine name per nine played. Each string
has a one-byte UTF-8 **byte** length followed by those bytes (no NUL). Maximum lengths
are 39 bytes for course, 11 for each nine. An empty nine name means unavailable;
the report then uses hole numbers alone. Names are resolved with `CourseStore` at
export time, so renamed course files can affect those labels.

Next, in ascending original player slot order, for each enabled player: one-byte
zero-based slot (0–3), player name string (0–23 bytes), tee string (1–11 bytes).
Disabled players are omitted, preserving gaps in slot numbering.

### Nibble stream

The remaining fields form a continuous nibble stream, high nibble first.
A **count** 0–14 occupies one nibble; 15–255 occupies the escape nibble `F`
followed by the full eight-bit value (two nibbles), at the current nibble position.
Escapes below 15 are invalid. A final unused low nibble must be zero.

In order:

1. One count per hole for par (0 or 3–6).
2. If flag 0 is set, one count per hole for SI (0–18).
3. For each enabled player, for each hole, six fields:
   In 100 count, Out 100 count, putts count, hazard count, OB count, marks nibble.
   The marks nibble stores fairway state in bits 0–1 (0 unanswered, 1 hit,
   2 missed; 3 invalid), greenside bunker in bit 2; bit 3 must be zero.

Hazards contribute one penalty stroke each and OB contributes two, as in
`GolfPenalty.cpp`. A hole is entered
iff `in100 + out100 != 0`. Gross = In 100 + Out 100 + hazards + 2 × OB.
Totals count only entered holes. GIR uses gross minus putts <= par minus 2,
for par 3–5 only. FIR numerator follows `golfFairwaysHit`; denominator counts
answered entered par-4/5 holes, and is zero unless all pars are known (3–6).
No fairway answer is displayed as `—`, never as a miss. Provenance flags control
availability in the display and CSV, without changing the raw derived totals.

CSV uses exactly `/round.csv`'s header and quoting, with one row per player/hole.
Format-1 yardages and penalty-event details are empty (not encoded); status/provenance and
original player slots are preserved. CSV hole is round-relative, as `/round.csv`.
The on-screen hole number uses the original nine index when known.

The encoder uses caller-owned fixed buffers, never allocates, never truncates,
and returns false for absent detail, invalid sizes, or any link exceeding capacity.
The JS decoder rejects malformed UTF-8, noncanonical base64url, bad fields,
truncation, and trailing data. There is no authenticity guarantee: anyone can
construct a link. Round content is rendered as text, never HTML.

## Format 2

The eight-byte header has the same fields as format 1, except byte 0 is `2`
and flag bit 5 means **yardages present**. Bits 6–7 remain reserved and zero.
Course and nine strings follow exactly as in format 1.

Next comes a one-byte distinct tee count (1–4), then that many length-prefixed
UTF-8 tee names (1–11 bytes each). Tees appear in first-enabled-slot order.
Each enabled player then stores a one-byte original slot, length-prefixed name,
and a one-byte zero-based **tee-table reference**, replacing format 1's repeated
tee string. This table is present even when yardages are omitted.

The par, optional SI, and player/hole nibble streams follow in the same order
and encoding as format 1. After the final marks nibble, if flag bit 5 is set,
the yardage array for each distinct tee follows in table order: one unsigned
**10-bit value per hole, most significant bit first**, without alignment between
fields, tees, or the preceding nibble stream. Zero means no yardage recorded;
values 1–1023 are yards. The unused bits in the final byte must be zero.
The page distributes a tee's yardages to every player referencing that tee.

The encoder first attempts to include yardages. If that link cannot fit the
666-byte limit, it reuses the same caller-owned scratch and retries with flag
bit 5 cleared and no yardage bits. If even that cannot fit, it returns false and
the activity uses Wi-Fi export. Out-of-range yardages or conflicting yardage
arrays under the same tee name also use the no-yardage representation rather
than truncating or silently assigning another player's distances.

Format-2 CSV fills the yards column when a nonzero yardage is available.
Missing yards display as `—` on the page and `Unavailable` in Text, exactly as
`GolfRoundExport` handles a zero yardage. No numeric distance is fabricated.

## Agent text parity

`scorecard-round.txt` is the primary shared file, with CSV offered alongside it;
both can also be downloaded on the scanned page. One-player output is the device
Text export layout and English label text. Multi-player output contains one full
report per enabled player in original slot order, with a line such as
`=== Player 2 of 4: Synthetic 2 ===` before each section. No separator is added
for a single-player file.

The sole content difference within a report is each per-hole **Penalty events**
line: format 1 and 2 retain hazard/OB counts, not event order or the originating
counter field. The JS line therefore reads, for example,
`Penalty events: Hazards (+1): 1; Out of bounds (+2): 2`.
Unrecorded provenance still produces `Penalty events: Unavailable`.
The cross-language test normalizes only these C++ event lines to counts, then
compares every remaining byte, including labels, dictionary, blank lines,
metadata, all summary metrics, front/back totals, worst holes and hole details.
For a no-yardage payload, the C++ comparison uses a snapshot with yardages zeroed.

The inline label table is synchronized from `GolfExportStrings.cpp` and the
English YAML with `python3 scripts/sync_golf_report_labels.py`; CTest runs its
`--check` mode so label changes cannot silently drift between device and page.
