#!/usr/bin/env python3
"""Make the icon files of the canary and dev channels from the recoloured fox the brand repository provides for them.

Input: other/brand/logo/env/<channel>/logo_short_black.1024.png (brand_and_media, pinned by sync_brand.sh): the official fox with
the orange replaced by blue (dev) or purple (canary), the same colours the website uses for those environments. Nothing is
drawn or recoloured here, the files are only scaled and converted, like make_brand_assets.py does for stable.
Output per channel: other/icons/<channel>/ (ICO, ICNS, RC, PNG 16 to 512) and data/kog_icon_<channel>.png (window icon).
Stable keeps the unchanged files. Also writes other/icons/channel_inputs.sha256, which check_channel_icons.sh compares with the
inputs, so a changed logo or generator fails the check until this script is run again.
The channel names here must be the ones of KOG_CHANNEL in CMakeLists.txt and of src/game/kog_channel.h (checked).
"""
import hashlib
import os
import re
import sys
from PIL import Image

SCRIPT = os.path.abspath(__file__)
os.chdir(os.path.join(os.path.dirname(SCRIPT), "..", ".."))
ICONS = "other/icons"
BRAND_ENV = "other/brand/logo/env"
ID = re.search(r'#define KOG_CLIENT_EXECUTABLE "([^"]+)"', open("src/game/kog_version.h").read()).group(1)
MANIFEST = f"{ICONS}/channel_inputs.sha256"
SIZES = (16, 32, 48, 64, 128, 256, 512)
ICO_SIZES = (16, 24, 32, 48, 64, 128, 256)
ICNS_SIZES = (16, 32, 64, 128, 256, 512)
WINDOW_ICON_SIZE = 256

# Not stable: it keeps the unchanged logo. Each name is also the folder of the brand repository's environment logos.
CHANNELS = (
    "canary",
    "dev",
)


def source_path(name):
    return f"{BRAND_ENV}/{name}/logo_short_black.1024.png"


def write_channel(name):
    full = Image.open(source_path(name)).convert("RGBA")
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
    for path in [source_path(n) for n in CHANNELS] + [SCRIPT]:
        digest.update(hashlib.sha256(open(path, "rb").read()).hexdigest().encode())
    return digest.hexdigest()


def main():
    for name in CHANNELS:
        write_channel(name)
    open(MANIFEST, "w").write(f"{input_hash()}  {' '.join(source_path(n) for n in CHANNELS)} + scripts/kog/make_channel_icons.py\n")


if __name__ == "__main__":
    sys.exit(main())
