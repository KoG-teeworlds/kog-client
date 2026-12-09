#!/usr/bin/env python3
"""Derive the icon files of the canary and dev channels from the stable ones, so no extra artwork is kept by hand.

Input: other/icons/<ID>_512x512x32.png (made by make_brand_assets.py from the official logo, which stays untouched).
A rounded band with the channel name in capitals is drawn over the bottom of the fox: the name is text, so the channel
does not depend on colour alone, and every pair of band and text colour is checked for a WCAG contrast of at least 7.
Output per channel: other/icons/<channel>/ (ICO, ICNS, RC, PNG 16 to 512) and data/kog_icon_<channel>.png (window icon).
Stable keeps the unchanged files. Also writes other/icons/channel_inputs.sha256, which check_brand_assets.sh compares with
the inputs, so a changed logo or generator fails the check until this script is run again.
The channel names here must be the ones of KOG_CHANNEL in CMakeLists.txt and of src/game/kog_channel.h (checked).
"""
import hashlib
import os
import re
import sys
from PIL import Image, ImageDraw, ImageFont

SCRIPT = os.path.abspath(__file__)
ICONS = "other/icons"
ID = re.search(r'#define KOG_CLIENT_EXECUTABLE "([^"]+)"', open("src/game/kog_version.h").read()).group(1)
SOURCE = f"{ICONS}/{ID}_512x512x32.png"
MANIFEST = f"{ICONS}/channel_inputs.sha256"
SIZES = (16, 32, 48, 64, 128, 256, 512)
ICO_SIZES = (16, 24, 32, 48, 64, 128, 256)
ICNS_SIZES = (16, 32, 64, 128, 256, 512)
WINDOW_ICON_SIZE = 256
MIN_CONTRAST = 7.0
OUTLINE = (0x1D, 0x1D, 0x1B)  # the ink colour of the logo, so the band reads on light and dark backgrounds

# name -> (label on the band, band colour, text colour). Stable is not listed: it keeps the unchanged logo.
CHANNELS = {
    "canary": ("CANARY", (0xFF, 0xC2, 0x0E), (0x1D, 0x1D, 0x1B)),
    "dev": ("DEV", (0x5B, 0x2E, 0x9E), (0xFF, 0xFF, 0xFF)),
}


def luminance(rgb):
    def lin(c):
        c /= 255
        return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4
    r, g, b = (lin(c) for c in rgb)
    return 0.2126 * r + 0.7152 * g + 0.0722 * b


def contrast(a, b):
    hi, lo = sorted((luminance(a), luminance(b)), reverse=True)
    return (hi + 0.05) / (lo + 0.05)


def with_band(base, label, fill, ink):
    scale = 4  # drawn at 4x and scaled down for smooth edges
    size = base.width * scale
    layer = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(layer)
    margin, top, bottom = size * 5 // 100, size * 68 // 100, size * 95 // 100
    draw.rounded_rectangle((margin, top, size - margin, bottom), radius=size // 14, fill=fill, outline=OUTLINE, width=size // 64)
    height = bottom - top
    inner = size - 2 * margin
    font_size = height * 6 // 10
    while True:
        font = ImageFont.load_default(font_size)
        box = draw.textbbox((0, 0), label, font=font, stroke_width=size // 200)
        if box[2] - box[0] <= inner * 85 // 100 or font_size < 8:
            break
        font_size -= 2
    x = (size - (box[2] - box[0])) // 2 - box[0]
    y = top + (height - (box[3] - box[1])) // 2 - box[1]
    draw.text((x, y), label, font=font, fill=ink, stroke_width=size // 200, stroke_fill=ink)
    layer = layer.resize(base.size, Image.LANCZOS)
    out = base.copy()
    out.alpha_composite(layer)
    return out


def write_channel(name, label, fill, ink, source):
    assert contrast(fill, ink) >= MIN_CONTRAST, f"{name}: text contrast {contrast(fill, ink):.2f} is below {MIN_CONTRAST}"
    full = with_band(source, label, fill, ink)
    directory = f"{ICONS}/{name}"
    os.makedirs(directory, exist_ok=True)

    def at(size):
        return full.resize((size, size), Image.LANCZOS)

    for size in SIZES:
        at(size).save(f"{directory}/{ID}_{size}x{size}x32.png", optimize=True)
    ico = [at(s) for s in ICO_SIZES]
    ico[-1].save(f"{directory}/{ID}.ico", sizes=[(s, s) for s in ICO_SIZES], append_images=ico[:-1])
    icns = [at(s) for s in ICNS_SIZES]
    icns[-1].save(f"{directory}/{ID}.icns", append_images=icns[:-1])
    open(f"{directory}/{ID}.rc", "w").write(f'ID ICON "{ID}.ico"\n')
    at(WINDOW_ICON_SIZE).save(f"data/kog_icon_{name}.png", optimize=True)


def input_hash():
    digest = hashlib.sha256()
    for path in (SOURCE, SCRIPT):
        digest.update(hashlib.sha256(open(path, "rb").read()).hexdigest().encode())
    return digest.hexdigest()


def main():
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    source = Image.open(SOURCE).convert("RGBA")
    for name, (label, fill, ink) in CHANNELS.items():
        write_channel(name, label, fill, ink, source)
    open(MANIFEST, "w").write(f"{input_hash()}  {SOURCE} + scripts/kog/make_channel_icons.py\n")


if __name__ == "__main__":
    sys.exit(main())
