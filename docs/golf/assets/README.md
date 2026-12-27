# Scorecard sleep wallpaper

## Major championship prints

The four files in [`majors/`](majors/) are separate 480 × 800, 1-bit sleep
posters for Augusta National, Fields Ranch East, Pebble Beach and St Andrews.
They work with the existing custom sleep screen, without a firmware update.

1. Copy the four `.bmp` files directly into `/.sleep/` on the SD card (not
   into another subdirectory). Back up or rename `/sleep.bmp` if present:
   a root image overrides the rotation.
2. Select **Settings → Display → Sleep Screen → Custom**. Sleep and wake the
   device several times. The random selection includes other images already
   in the folder. To use just one print, copy it to `/sleep.bmp` instead.

The reader Home illustrations are separate. The `golf-x4pro` build includes
them in flash; they need no SD files and do not change the reader's sleep
setting. Set **Settings → Display → Golf artwork** to **Automatic** (nearest
major), one of the four tournaments, or **Rotate** (a different illustration
on each fresh reader Home entry). Tap Scorecard for the matching crest.
Automatic and fixed choices show a countdown or tournament round when the
clock is set. Rotate deliberately shows no date. The calendar works offline.

From seven days before opening Thursday through the final Sunday, Automatic
and fixed choices use laurel emblems and 1-bit adaptations of the following
photos. They show past or present hosts, not necessarily the current venue.

- [Augusta National Golf Club](https://www.flickr.com/photos/71018547@N00/8689649100) — Dan Perry (danperry.com), [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/).
- [Whistling Straits Golf Course, Kohler, Wisconsin](https://www.flickr.com/photos/71018547@N00/2871104608) — Dan Perry (danperry.com), [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/).
- [Putting at US Open Course, Pebble Beach](https://www.flickr.com/photos/72752141@N00/4652485797) — Supermac1961, [CC BY 2.0](https://creativecommons.org/licenses/by/2.0/).
- [Swilcan Bridge, St Andrews](https://commons.wikimedia.org/wiki/File:St-andrews-3188376_1920.jpg) — Noah_Jurik, [CC0](https://creativecommons.org/publicdomain/zero/1.0/).

To regenerate both sets from the iOS artwork, run `python3 scripts/golf_major_art.py`
from the repository root with Pillow, `rsvg-convert` and the Georgia regular,
italic and bold fonts available. The script writes the four posters and
`src/golf/assets/majorPrints.h`. Normal firmware builds need none of those tools.

## Original Scorecard wallpaper

`sleep.bmp` is the device-ready Scorecard sleep wallpaper for the Xteink X4. It is a 1-bit (pure black and white) BMP at the X4's native 480x800 portrait resolution. Thresholded from the original grayscale artwork rather than dithered, since the mark is flat background plus fine linework, not a photo. Pure black and white avoids the fading the 4-level grayscale waveform shows on content left on screen for a long time (the sleep screen's whole reason to exist) -- 1-bit is the panel's native, fully stable state.

## Install

1. Copy `sleep.bmp` to the root of the device's SD card as `/sleep.bmp`.
2. On the X4, select **Settings -> Display -> Sleep Screen -> Custom**.

This wallpaper is separate from the Scorecard app logo master in `src/golf/assets/`. The wallpaper remains SD-loaded rather than embedded in firmware, avoiding a full-screen image payload in firmware flash. The original high-resolution PNG is intentionally not duplicated here because the device-ready BMP is sufficient for deployment.
