#!/usr/bin/env python3
"""Scale the official KoG logos in other/brand/ to the icon and banner files the client needs.

Needs rsvg-convert (librsvg 2.63.4 was used) and Pillow. The artwork itself is never edited, only scaled.
Icons: logo_short_black.svg (the fox carries its own outline, so it reads on light and dark).
Menu banner: logo_long_white.svg (the menu background is dark), logo_long_black.svg for the light theme.
Outputs: other/icons (ICO 16 to 256, ICNS, PNG for the hicolor theme and the .desktop file), data/kog_icon.png (window icon),
data/tclient/gui_logo.png and gui_logo_light.png (menu logos). The Linux scalable icon is the unmodified
logo_short_black.svg, installed by CMake.
"""
import hashlib
import io
import os
import re
import shutil
import subprocess
import sys
import tempfile
from PIL import Image

LOGO = "other/brand/logo"
OUT_ICONS = "other/icons"
SIZES = (16, 32, 48, 64, 128, 256, 512)
WINDOW_ICON_SIZE = 256  # data/kog_icon.png, set as the window icon at runtime (SDL_SetWindowIcon)
ICO_SIZES = (16, 24, 32, 48, 64, 128, 256)
ICNS_SIZES = (16, 32, 64, 128, 256, 512, 1024)
BANNER_WIDTH = 768
NAME = re.search(r'#define KOG_CLIENT_NAME "([^"]+)"', open("src/game/kog_version.h").read()).group(1)
ID = re.search(r'#define KOG_CLIENT_EXECUTABLE "([^"]+)"', open("src/game/kog_version.h").read()).group(1)


def render(svg, width):
    png = subprocess.run(["rsvg-convert", "-w", str(width), f"{LOGO}/{svg}"], check=True, capture_output=True).stdout
    return Image.open(io.BytesIO(png)).convert("RGBA")


def write_icns(path):
    """Full standard iconset through iconutil on macOS, Pillow's reduced set elsewhere."""
    if shutil.which("iconutil"):
        with tempfile.TemporaryDirectory() as tmp:
            iconset = os.path.join(tmp, "KoG.iconset")
            os.mkdir(iconset)
            for base in (16, 32, 128, 256, 512):
                render("logo_short_black.svg", base).save(f"{iconset}/icon_{base}x{base}.png")
                render("logo_short_black.svg", base * 2).save(f"{iconset}/icon_{base}x{base}@2x.png")
            subprocess.run(["iconutil", "-c", "icns", iconset, "-o", path], check=True)
        return
    images = [render("logo_short_black.svg", s) for s in ICNS_SIZES]
    images[-1].save(path, append_images=images[:-1])


MANIFEST = "other/brand/GENERATED.sha256"


def outputs():
    """Every file this script writes, in a fixed order."""
    files = [f"{OUT_ICONS}/{ID}_{size}x{size}x32.png" for size in SIZES]
    files += [f"{OUT_ICONS}/{ID}.ico", f"{OUT_ICONS}/{ID}.icns", f"{OUT_ICONS}/{ID}.rc", "data/kog_icon.png",
              "data/tclient/gui_logo.png", "data/tclient/gui_logo_light.png", f"other/{ID.lower()}.desktop"]
    return files


def digest(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()


def record():
    """Write the hash of every logo that is an input and of every file made from them. scripts/kog/test_brand.py compares
    them, so a raster edited by hand, or a logo or this script changed without regenerating, fails the checks."""
    rows = [f"{digest(path)}  {path}" for path in sorted(os.path.join(dp, f) for dp, _, fs in os.walk(LOGO) for f in fs if f.endswith(".svg"))]
    rows.append(f"{digest(__file__)}  scripts/kog/make_brand_assets.py")
    rows += [f"{digest(path)}  {path}" for path in outputs()]
    open(MANIFEST, "w").write("\n".join(rows) + "\n")


def main():
    if "--record" in sys.argv:
        record()  # only the hashes, from the files as they are (no renderer needed)
        return
    for size in SIZES:
        render("logo_short_black.svg", size).save(f"{OUT_ICONS}/{ID}_{size}x{size}x32.png")
    ico = [render("logo_short_black.svg", s) for s in ICO_SIZES]
    ico[-1].save(f"{OUT_ICONS}/{ID}.ico", sizes=[(s, s) for s in ICO_SIZES], append_images=ico[:-1])
    write_icns(f"{OUT_ICONS}/{ID}.icns")
    render("logo_short_black.svg", WINDOW_ICON_SIZE).save("data/kog_icon.png", optimize=True)
    render("logo_long_white.svg", BANNER_WIDTH).save("data/tclient/gui_logo.png", optimize=True)
    render("logo_long_black.svg", BANNER_WIDTH).save("data/tclient/gui_logo_light.png", optimize=True)
    open(f"{OUT_ICONS}/{ID}.rc", "w").write(f'ID ICON "{ID}.ico"\n')
    open(f"other/{ID.lower()}.desktop", "w").write(
        f"[Desktop Entry]\nType=Application\nName={NAME}\nGenericName=Platform Game\nExec={ID} %u\n"
        f"Icon={ID.lower()}\nTerminal=false\nKeywords=game;multiplayer;teeworlds;kog;\nCategories=Game;ArcadeGame;\n"
        f"Comment=Launch {NAME}\n"
    )
    record()


if __name__ == "__main__":
    sys.exit(main())
