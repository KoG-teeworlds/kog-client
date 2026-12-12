# Branding

## Where the KoG logos come from

The official logos are in `other/brand/`, unmodified, from the public repository
[brand_and_media](https://github.com/KoG-teeworlds/brand_and_media) at a pinned commit (see
`other/brand/README.md`). They are under CC BY-NC-ND 4.0, not under the zlib licence of the code. Forks that are
not KoG must replace them. The logo does not make a build an official release.

To update: change the commit in `scripts/kog/sync_brand.sh` and the hashes in `other/brand/SHA256SUMS`, run
`scripts/kog/sync_brand.sh`, then `scripts/kog/make_brand_assets.py`.

## What is used where

| Use | File | Why |
| --- | --- | --- |
| Windows icon, macOS icon, Linux icons (16 to 512) | `logo_short_black.svg` (the fox) | The fox has its own outline and reads on light and dark backgrounds, and the full logo is unreadable at 16 px |
| Menu logo `data/tclient/gui_logo.png` | `logo_long_white.svg` (full logo with name) | The menu background is dark; the logo is drawn at its own aspect ratio and not stretched |

The artwork is only scaled and converted, never edited (CC BY-NC-ND 4.0: no derivatives, so no recolouring, cropping or redrawing in
the client; the artwork is scaled and converted only). `other/brand/GENERATED.sha256` holds the hash of every logo that is an input, of the
generator and of every file made from them. `scripts/kog/test_brand.py` (KoG checks, CI) fails on a raster that was edited by hand, on a logo or the
generator changed without regenerating, and when a banner slot of the menus (`datasrc/content.py`) is not one of the generated files.
`make_brand_assets.py --record` rewrites only that list from the files as they are. The ICNS is compared as a committed file only; it is
regenerated on macOS (`iconutil`). Generated files: `other/icons/KoG-Client*` (ICO with 16, 32,
48 and 256 px; ICNS with the standard iconset; PNG 16, 32, 48, 64, 128, 256, 512) and `data/tclient/gui_logo.png`
(768 x 448).

## Regenerating

`scripts/kog/make_brand_assets.py` from the repository root. It needs `rsvg-convert` (librsvg 2.63.4 was used,
`brew install librsvg` or `apt install librsvg2-bin`) and Pillow. On macOS the ICNS is built with `iconutil`; elsewhere
Pillow writes a reduced iconset, so regenerate on macOS before committing.

## One icon per channel

Stable uses the files above unchanged. Canary and dev builds show the same fox recoloured, purple for canary and blue for
dev: the colours the website uses for those environments. The recoloured fox comes from brand_and_media
(`brand/logo/env/<environment>/`, pinned by `sync_brand.sh` into `other/brand/logo/env/`), where the colours and their
contrast are decided once for every KoG service. Nobody draws these icons here:
`scripts/kog/make_channel_icons.py` only scales and converts them into `other/icons/<channel>/` (ICO, ICNS, RC, PNG) and
`data/kog_icon_<channel>.png` (window icon). The colour is the only difference in the icon; the channel is also written in the version string (`-canary.N`, `-dev.N`).

The channel list is `src/game/kog_channel.h` (an enum and a table, which also names the window icon of each channel).
CMake picks the icon directory from `KOG_CHANNEL` (`KOG_ICON_DIR`): the Windows executable icon, the macOS bundle icon and
the Linux hicolor icons. The window icon (the Linux window manager, and the dock while running from a build directory) is
chosen by the client from the same table. The scalable SVG is installed for stable only.

`scripts/kog/test_brand.py` (in the KoG checks) fails when the channel names in the header, in CMake and in the
generator differ, when a file is missing, or when the logo or the generator changed without regenerating.
