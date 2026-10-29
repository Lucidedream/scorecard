# Task: X4 Pro sleep-drain diagnostic log (temporary)

Worktree: `/Users/noah/orca/workspaces/scorecard/sleep-log`, branch `Lucidedream/sleep-log`,
based on `Lucidedream/edit-round` (`78961fb5`, not yet on main; the owner's device runs it).
First: `git submodule update --init freeink-sdk`.

**Problem:** the owner sees clear battery drain while the **X4 Pro** is in sleep. Measure
it before fixing it. This is a **diagnostic**: it is compiled only with
`-DGOLF_SLEEP_LOG=1`, which is added to `[env:golf-x4pro]` only. Every other env must build
byte-identical behaviour.

## Context (read first)

* `HalPowerManager::startDeepSleep`:
  - holds the GPIO1 master rail HIGH;
  - `powerDownRailsForSleep()` cuts touch (GPIO2), SD (GPIO5) and the frontlight (§ fix
    `be0471d0`);
  - the panel rail stays powered with RESET held HIGH;
  - wake is the power button via `deepSleepUntilPowerButton()`.
* `src/main.cpp` `enterDeepSleep()` is the sleep entry. Battery is `BatteryMonitor` (I2C
  CW2017 gauge on the Pro), and the clock is the `Rtc` (BM8563).
* The boot log shows `[GYR] SDK IMU not found`, so an IMU may be present but unmanaged.

## Build

1. **Log file** `/.crosspoint/sleep-log.csv`, created with a header if missing:
   `event,rtc,soc_pct,mv,charging,wake_cause,reset_reason,uptime_ms,note`. Rotate it to
   `sleep-log.1.csv` past 64 KB. All writes go through `HalStorage`, each row as one
   append. Do not log while the SD card is unmounted.
   `rtc` is seconds since 2000-01-01 in the RTC time basis; unknown values are `-1`.
   Wake `note` records `asleep_s` and the address-only IMU ACK results.
2. **`sleep` row:** written at the start of `enterDeepSleep()`, before any teardown. It
   records the RTC time, SoC, mV, charging, `uptime_ms` since the last wake, and in `note`
   `timeout` or `button`.
3. **`wake` row:** written on boot after storage and the RTC/gauge are up. It records
   `esp_sleep_get_wakeup_cause()`, `esp_reset_reason()` and the time asleep, computed from
   the RTC against the previous `sleep` row. Keep that last sleep time in RTC memory
   (`RTC_DATA_ATTR`), not SD.
4. **Hourly probe while asleep:** dropped: unsafe without hardware validation of hold semantics.
   No timer wakeup is armed and there is no probe path. The shared sleep path releases
   the GPIO1 master-rail and GPIO14 panel-RESET holds before reconfiguring their outputs;
   after a timer-wake reset this could drop device power or disturb the sleeping panel.
   Measure overnight drain using the sleep/wake SoC readings and RTC interval instead.
5. **IMU check:** on the normal boot, log in a `note` whether anything answers on the
   shared I2C bus at the usual IMU addresses, read-only, so we learn whether an
   unmanaged IMU is present. Do not change IMU behaviour.

## Verify

- Host tests for the pure parts (CSV row formatting, rotation threshold, sleep-duration
  maths), plus full `ctest` with
  `CPLUS_INCLUDE_PATH=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1`.
- Builds `golf-x4pro` (with the flag), `golf` and `default` (without it; confirm via a
  symbol or size check that the diagnostic is absent there). Copy `golf-x4pro` to
  `/tmp/golf-sleeplog-artifacts/golf-x4pro/`.
- `./bin/clang-format-fix -g` and `git diff --check`.

Commit (local; no push, no flash): `diag: X4 Pro sleep/wake battery log (GOLF_SLEEP_LOG)`.
No assistant attribution trailers. In the report, explain how the probe path keeps every
rail and hold identical to a normal sleep.
