# Scorecard has moved to [Golf Dept.](https://github.com/Lucidedream/golf-dept)

Scorecard firmware, the Clubhouse iPhone app and the web round viewer are
developed together in **[Lucidedream/golf-dept](https://github.com/Lucidedream/golf-dept)**.

- [Build the apps or get the source](https://github.com/Lucidedream/golf-dept#readme)
- [Find firmware releases](https://github.com/Lucidedream/golf-dept/releases)
- [Report a bug or request a feature](https://github.com/Lucidedream/golf-dept/issues/new)
- [Contribute a change](https://github.com/Lucidedream/golf-dept/compare)

## Existing QR codes still work

Keep using your saved links and printed QR codes. This repository hosts the
[round viewer](https://lucidedream.github.io/scorecard/r/) at its original
address and preserves the [source history](https://github.com/Lucidedream/scorecard/tree/f2bbd1eb).
You don't need to update your device or regenerate a code.

## Maintaining the viewer

Edit [Golf Dept. `apps/web/r`](https://github.com/Lucidedream/golf-dept/tree/main/apps/web/r),
not the historical `site/r` copy here. Bump the cache version in `sw.js` when
changing cached files so returning browsers receive the update.

[Sync round viewer](https://github.com/Lucidedream/scorecard/actions/workflows/sync-viewer.yml)
checks Golf Dept. `main` hourly, tests both QR formats and publishes changes
to `gh-pages/r/`. Run it manually for an immediate update. If GitHub pauses
scheduled runs after inactivity, re-enable the workflow on that page.
To roll back, revert the viewer change in Golf Dept. and run the sync again.
