#!/usr/bin/env python3
"""The brand checks of the KoG client (kog-checks.yml): no old name, the pinned logos, the channel icons. Run: python3 -I scripts/kog/test_brand.py

Replaces check_brand.sh, check_brand_assets.sh and check_channel_icons.sh with the same checks and the same messages. Needs git, and runs from any folder.
"""

import hashlib
import re
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BRAND = ROOT / "other" / "brand"
OLD_NAME_IN_NAME = re.compile(r'#define KOG_CLIENT_NAME "[^"]*(TClient|T-Client|DDNet)[^"]*"')
CMAKE_COMMENT = re.compile(r"^CMakeLists\.txt:[0-9]+:\s*#")
CHANNEL = re.compile(r'^\s*\{EKogChannel::[A-Z]*, "([a-z]*)", "(.*)"\},', re.MULTILINE)
CMAKE_CHANNELS = re.compile(r'.*KOG_CHANNEL MATCHES "\^\((.*)\)\$".*')
GENERATOR_CHANNEL = re.compile(r'^    "([a-z]*)",$', re.MULTILINE)
WINDOW_ICON_FILES = ("{id}.ico", "{id}.icns", "{id}.rc", "{id}_16x16x32.png", "{id}_512x512x32.png")


def text(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8")


def git_grep(*arguments: str) -> list[str]:
    """The lines `git grep` finds in the tracked files (none when it finds nothing)."""
    found = subprocess.run(["git", "-C", str(ROOT), "grep", "-n", *arguments], capture_output=True, text=True, check=False, timeout=120)
    return found.stdout.splitlines()


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


class OldName(unittest.TestCase):
    """The product is KoG: the name of the engine's fork does not come back."""

    def test_the_client_name_is_not_the_name_of_the_fork_or_of_ddnet(self):
        self.assertIsNone(OLD_NAME_IN_NAME.search(text("src/game/kog_version.h")), "KOG_CLIENT_NAME must not be TClient or DDNet")

    def test_no_old_name_in_the_packaging_files(self):
        # GENERATED.sha256 lists the data path data/tclient/ (the folder of the menu logos, not a product name) beside its hashes
        hits = git_grep("-I", "-i", "-E", "tclient|t-client|taterclient|tater", "--", "other", ":!other/icons/license.txt", ":!other/emscripten", ":!other/brand/GENERATED.sha256")
        self.assertEqual(hits, [], "old name in packaging files")

    def test_no_old_name_in_cmake_outside_comments(self):
        hits = [line for line in git_grep("-w", "-E", "TClient|T-Client|TaterClient|Tater", "--", "CMakeLists.txt") if not CMAKE_COMMENT.match(line)]
        self.assertEqual(hits, [], "old name in CMakeLists.txt")

    def test_no_old_product_file_name(self):
        hits = git_grep(
            "-E", r"TClient\.(app|exe)|TClient-", "--", ".",
            ":!NOTICE_KOG.md", ":!README_TCLIENT.md", ":!.github/workflows/build*.yml", ":!.github/workflows/fast-build.yml",
            ":!.github/workflows/debug-build.yml", ":!scripts/kog/test_brand.py",
        )  # fmt: skip
        self.assertEqual(hits, [], "old product file name")

    def test_no_old_name_in_a_window_title_or_label(self):
        hits = git_grep("-E", r'Init\("TClient|TCLocalize\("TClient( Settings)?"\)|SetCaption\("TClient', "--", "src")
        self.assertEqual(hits, [], "old name in a window title or label")


class BrandAssets(unittest.TestCase):
    """The committed logos are the unmodified files of the pinned brand_and_media commit."""

    def listed(self) -> dict[str, str]:
        rows = (line.split("  ", 1) for line in (BRAND / "SHA256SUMS").read_text(encoding="utf-8").splitlines() if line.strip())
        return {name: digest for digest, name in rows}

    def test_every_listed_file_is_unmodified(self):
        differing = sorted(name for name, digest in self.listed().items() if not (BRAND / name).is_file() or sha256(BRAND / name) != digest)
        self.assertEqual(differing, [], "a file differs from SHA256SUMS (the logos must not be edited, run scripts/kog/sync_brand.sh)")

    def test_every_logo_is_listed(self):
        unlisted = sorted(path.relative_to(BRAND).as_posix() for path in (BRAND / "logo").rglob("*") if path.is_file() and path.relative_to(BRAND).as_posix() not in self.listed())
        self.assertEqual(unlisted, [], "not listed in SHA256SUMS")

    def test_the_readme_names_the_commit_that_sync_brand_pins(self):
        pinned = re.search(r"[0-9a-f]{40}", text("scripts/kog/sync_brand.sh"))
        self.assertIsNotNone(pinned, "sync_brand.sh pins no commit")
        self.assertIn(pinned.group(0), (BRAND / "README.md").read_text(encoding="utf-8"), "README.md names another commit than sync_brand.sh")

    def test_the_license_is_there(self):
        self.assertIn("NonCommercial-NoDerivatives", (BRAND / "LICENSE").read_text(encoding="utf-8"), "LICENSE is missing")


class VersionSingleSource(unittest.TestCase):
    """The version of the client, of DDNet and of TClient is typed once (src/game/kog_version.h, src/game/version.h); code reads KogBuild
    (src/game/kog_build.h). A ratchet: a second string literal with one of these numbers fails, so a release can not leave one behind."""

    ALLOWED = ("src/game/kog_version.h", "src/game/version.h", "src/test/", "src/engine/external/")

    def numbers(self) -> dict[str, str]:
        kog = re.search(r'#define KOG_CLIENT_VERSION "([^"]+)"', text("src/game/kog_version.h"))
        ddnet = re.search(r"#define GAME_RELEASE_VERSION_INTERNAL ([0-9.]+)", text("src/game/version.h"))
        tclient = re.search(r'#define TCLIENT_VERSION "([^"]+)"', text("src/game/version.h"))
        self.assertTrue(kog and ddnet and tclient, "a version constant is missing")
        return {"KoG client": kog.group(1), "DDNet": ddnet.group(1), "TClient": tclient.group(1)}

    def test_no_second_literal_of_a_version(self):
        found = []
        for name, number in self.numbers().items():
            pattern = re.compile(r'"[^"\\\n]*(?<![0-9.])' + re.escape(number) + r'(?![0-9])[^"\\\n]*"')
            for line in git_grep("-n", "-I", "-E", re.escape(number).replace("\\", "\\"), "--", "src", ":!src/game/kog_version.h", ":!src/game/version.h", ":!src/test", ":!src/engine/external", ":!*.rs"):
                path, _, rest = line.split(":", 2)
                if pattern.search(rest):
                    found.append(f"{name} {number}: {path}")
        self.assertEqual(found, [], "a version number typed in a string again: use KogBuild (src/game/kog_build.h)")

    def test_the_bases_are_not_typed_in_the_kog_header(self):
        header = text("src/game/kog_version.h")
        self.assertIn("#define KOG_BASED_ON_DDNET GAME_RELEASE_VERSION", header)
        self.assertIn("#define KOG_BASED_ON_TCLIENT TCLIENT_VERSION", header)


class GeneratedAssets(unittest.TestCase):
    """The rasters made from the logos (icons, banners) are exactly what scripts/kog/make_brand_assets.py made: not edited by hand,
    not stale against the logos or the script, and every banner slot of the menus is one of them (the KoG art, never another image)."""

    @classmethod
    def setUpClass(cls):
        rows = (line.split("  ", 1) for line in (BRAND / "GENERATED.sha256").read_text(encoding="utf-8").splitlines() if line.strip())
        cls.listed = {name: digest for digest, name in rows}

    def test_every_listed_file_is_as_generated(self):
        differing = sorted(name for name, digest in self.listed.items() if not (ROOT / name).is_file() or sha256(ROOT / name) != digest)
        self.assertEqual(differing, [], "differs from other/brand/GENERATED.sha256: do not edit these files; run scripts/kog/make_brand_assets.py and commit the result")

    def test_the_logos_in_the_list_are_the_pinned_ones(self):
        sums = {name: digest for digest, name in (line.split("  ", 1) for line in (BRAND / "SHA256SUMS").read_text(encoding="utf-8").splitlines() if line.strip())}
        for name, digest in self.listed.items():
            if name.startswith("other/brand/logo/"):
                self.assertEqual(sums.get(name.removeprefix("other/brand/")), digest, name)

    def test_every_banner_slot_of_the_menus_is_generated_art(self):
        slots = re.findall(r'Image\("(banner[a-z_]*)", "([^"]+)"\)', text("datasrc/content.py"))
        self.assertTrue(slots, "no banner slot found in datasrc/content.py")
        for name, path in slots:
            self.assertIn(f"data/{path}", self.listed, f"the {name} image is not made from the KoG logo by make_brand_assets.py")

    def test_the_window_icons_are_generated_art(self):
        self.assertIn("data/kog_icon.png", self.listed)

    def test_the_rule_is_written_down(self):
        self.assertIn("scaled and converted only", text("docs/BRANDING.md"))


class ChannelIcons(unittest.TestCase):
    """The channel icons (canary, dev) exist, match the channel list of the code and are not stale against their inputs."""

    @classmethod
    def setUpClass(cls):
        cls.id = re.search(r'^#define KOG_CLIENT_EXECUTABLE "(.*)"', text("src/game/kog_version.h"), re.MULTILINE).group(1)
        cls.code = CHANNEL.findall(text("src/game/kog_channel.h"))
        cls.names = sorted(name for name, _ in cls.code)
        cmake = next((CMAKE_CHANNELS.sub(r"\1", line) for line in text("CMakeLists.txt").splitlines() if CMAKE_CHANNELS.fullmatch(line)), "")
        cls.cmake = sorted(cmake.split("|")) if cmake else []
        cls.generator = sorted(GENERATOR_CHANNEL.findall(text("scripts/kog/make_channel_icons.py")))

    def test_the_header_lists_channels(self):
        self.assertTrue(self.code, "no channels found in src/game/kog_channel.h")

    def test_the_channel_names_are_the_same_in_the_header_cmake_and_the_generator(self):
        self.assertEqual(self.names, self.cmake, "channels differ: kog_channel.h and CMakeLists.txt")
        self.assertEqual(self.names, sorted([*self.generator, "stable"]), "channels differ: kog_channel.h and make_channel_icons.py plus stable")

    def test_every_channel_has_its_window_icon_and_the_others_their_icon_files(self):
        missing = []
        for name, icon in self.code:
            if not (ROOT / "data" / icon).is_file():
                missing.append(f"data/{icon} of channel {name} is missing")
            if name == "stable":
                if icon != "kog_icon.png":
                    missing.append("stable must keep data/kog_icon.png")
                continue
            missing += [f"other/icons/{name}/{pattern.format(id=self.id)} is missing" for pattern in WINDOW_ICON_FILES if not (ROOT / "other" / "icons" / name / pattern.format(id=self.id)).is_file()]
            if (ROOT / "data" / icon).is_file() and (ROOT / "data" / icon).read_bytes() == (ROOT / "data" / "kog_icon.png").read_bytes():
                missing.append(f"{name} has the same window icon as stable")
        self.assertEqual(missing, [])

    def test_no_two_channels_share_a_window_icon(self):
        icons = [icon for _, icon in self.code]
        self.assertEqual(len(set(icons)), len(icons), "two channels share a window icon")

    def test_the_icons_are_made_from_the_current_logos_and_generator(self):
        hashes = ""
        for name in self.generator:
            logo = ROOT / "other" / "brand" / "logo" / "env" / name / "logo_short_black.1024.png"
            self.assertTrue(logo.is_file(), f"{logo.relative_to(ROOT)} is missing (scripts/kog/sync_brand.sh)")
            hashes += sha256(logo)
        want = hashlib.sha256((hashes + sha256(ROOT / "scripts" / "kog" / "make_channel_icons.py")).encode()).hexdigest()
        have = text("other/icons/channel_inputs.sha256").split()[0]
        self.assertEqual(have, want, "stale: run scripts/kog/make_channel_icons.py and commit the result")


if __name__ == "__main__":
    unittest.main()
