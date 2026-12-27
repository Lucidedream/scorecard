"""Make the X4 Pro Home masks and optional SD sleep prints from Clubhouse artwork."""

import io
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageOps

ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "ios/ScorecardApp/Resources/Assets.xcassets"
SLEEP = ROOT / "docs/golf/assets/majors"
MASKS = ROOT / "src/golf/assets/majorPrints.h"
WIDTH, CREST, GAP, SCENE = 400, 48, 14, 162

# Portrait windows and sky lettering bounds in the original 1440 x 612 artwork.
PRINTS = [
    ("Masters", "AzaleaBloom", "The Masters", "Augusta National", "Augusta, Georgia",
     (159, 40, 984, 590), (426, 73, 754, 123)),
    ("Pga", "ChampionshipCup", "PGA Championship", "Fields Ranch East", "Frisco, Texas",
     (303, 53, 1091, 590), (150, 92, 415, 144)),
    ("Us", "StarShield", "U.S. Open", "Pebble Beach", "Pebble Beach, California",
     (481, 104, 1255, 590), (325, 53, 856, 101)),
    ("Links", "LinksJug", "The Open", "Old Course", "St Andrews, Scotland",
     (370, 43, 1132, 590), (78, 69, 521, 119)),
]


def emblem(name, side):
    svg = CATALOG / f"{name}.imageset/{name}.svg"
    png = subprocess.check_output(["rsvg-convert", "-w", str(side * 4), str(svg)])
    alpha = Image.open(io.BytesIO(png)).getchannel("A").resize((side, side), Image.Resampling.LANCZOS)
    return ImageOps.invert(alpha).point(lambda v: 255 if v >= 128 else 0, "1")


def ink(image):
    # Fixed screen angles keep large flat tones from turning into diffusion streaks.
    screen = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
    gray = ImageOps.autocontrast(image.convert("L"), cutoff=2)
    gray = gray.filter(ImageFilter.UnsharpMask(radius=1.3, percent=160, threshold=5))
    result = Image.new("1", gray.size)
    pixels = gray.load()
    result.putdata([255 if pixels[x, y] > screen[y % 4][x % 4] * 16 + 7 else 0
                    for y in range(gray.height) for x in range(gray.width)])
    return result


def home(scene, symbol, tournament=False):
    image = Image.new("1", (WIDTH, CREST + GAP + SCENE), 1)
    image.paste(emblem(symbol, CREST), ((WIDTH - CREST) // 2, 0))
    draw = ImageDraw.Draw(image)
    for left, right in [(0, 156), (243, WIDTH - 1)]:
        draw.line((left, CREST // 2, right, CREST // 2), 0)
    view = ImageOps.fit(scene, (WIDTH, SCENE), Image.Resampling.LANCZOS)
    if tournament:
        for side in (-1, 1):
            for i in range(6):
                x = WIDTH // 2 + side * (49 + 11 * i)
                for direction in (-1, 1):
                    y = CREST // 2 + direction * (7 + i)
                    draw.polygon([(x, 24), (x + side * 2, y), (x + side * 8, y + direction * 2)], fill=0)
        photo = ImageOps.autocontrast(view.convert("L"), cutoff=2)
        photo = photo.filter(ImageFilter.UnsharpMask(radius=1, percent=110, threshold=5))
        image.paste(photo.convert("1"), (0, CREST + GAP))
        return image
    print_image = ink(view)
    # Keep the dark lettering in the sky solid at native resolution.
    lettering = view.convert("L").point(lambda v: 255 if v <= 135 else 0, "1")
    print_image.paste(0, (0, 0, WIDTH, 36), lettering.crop((0, 0, WIDTH, 36)))
    image.paste(print_image, (0, CREST + GAP))
    return image


def sleep_print(scene, symbol, championship, course, location, window, lettering):
    poster = Image.new("1", (480, 800), 1)
    draw = ImageDraw.Draw(poster)
    draw.rectangle((18, 18, 461, 781), outline=0, width=3)
    draw.rectangle((24, 24, 455, 775), outline=0)
    poster.paste(emblem(symbol, 64), (208, 50))
    for left, right in [(47, 182), (297, 432)]:
        draw.line((left, 82, right, 82), 0, width=2)

    def title(text, y, size, font):
        face = ImageFont.truetype(font, size)
        while face.getlength(text) > 394:
            size -= 1
            face = ImageFont.truetype(font, size)
        draw.text((240, y), text, font=face, anchor="mm", fill=0)

    title(championship, 156, 40, "Georgia Bold.ttf")
    # Leave the lettering on the wide Home print; re-typeset it outside the tall crop.
    left, top, _, _ = lettering
    draw_scene = ImageDraw.Draw(scene)
    sky = scene.getpixel((left, top))
    draw_scene.rectangle(lettering, fill=sky)
    if symbol == "LinksJug":
        # Recompose the sun above the roofline as a circle in the new aspect ratio.
        sunlight = scene.getpixel((520, 196))
        sun = scene.crop((410, 90, 630, 302)).convert("L").point(lambda v: 255 if v > 202 else 0)
        scene.paste(sky, (410, 90, 630, 302), sun)
    image = scene.crop(window).resize((396, 388), Image.Resampling.LANCZOS)
    if symbol == "LinksJug":
        ImageDraw.Draw(image).ellipse((26, 32, 134, 140), fill=sunlight)
    poster.paste(ink(image), (42, 208))
    title(course, 652, 36, "Georgia Italic.ttf")
    title(location.upper(), 715, 20, "Georgia.ttf")
    return poster


def packed_rows(images):
    rows = []
    for name, image in images:
        data = image.tobytes()
        rows.append(f"    {{  // {name}")
        for i in range(0, len(data), 16):
            rows.append("        " + ", ".join(f"0x{v:02x}" for v in data[i:i + 16]) + ",")
        rows.append("    },")
    return "\n".join(rows)


def main():
    SLEEP.mkdir(parents=True, exist_ok=True)
    prints = []
    week = []
    for prefix, symbol, championship, course, location, window, lettering in PRINTS:
        name = prefix + "Poster"
        scene = Image.open(CATALOG / f"{name}.imageset/{name}.jpg")
        prints.append((name, home(scene.crop((20, 20, 1420, 592)), symbol)))
        poster = sleep_print(scene, symbol, championship, course, location, window, lettering)
        poster.save(SLEEP / f"{prefix.lower()}.bmp")
        photo = prefix + "Week"
        week.append((photo, home(Image.open(CATALOG / f"{photo}.imageset/{photo}.jpg"), symbol, tournament=True)))
    MASKS.write_text(f"""#pragma once

// Generated by scripts/golf_major_art.py. FreeInkUI Mask1: MSB first, zero is ink.
#include <cstdint>

namespace golfart {{
inline constexpr uint16_t WIDTH = {WIDTH};
inline constexpr uint16_t CREST_HEIGHT = {CREST};
inline constexpr uint16_t HEIGHT = {CREST + GAP + SCENE};
// clang-format off
inline constexpr uint8_t PRINTS[][WIDTH / 8 * HEIGHT] = {{
{packed_rows(prints)}
}};
inline constexpr uint8_t WEEK_PRINTS[][WIDTH / 8 * HEIGHT] = {{
{packed_rows(week)}
}};
// clang-format on
}}  // namespace golfart
""", encoding="ascii")


if __name__ == "__main__":
    main()
