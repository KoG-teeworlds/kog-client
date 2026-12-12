#!/usr/bin/env python3
"""The Homebrew cask of a channel, from its signed manifest (docs/HOMEBREW.md, section 4).

usage: make_cask.py --channel CHANNEL --manifest update.json --sig update.json.sig [--sigb update.json.sigb]
                    (--tap DIR | --out FILE) [--kogsign PATH] [--now SECONDS]

The signature is checked with the keys of src/engine/client/kog_update_pubkey.h (KOG_PUBKEY_HEADER names another header)
before any value of the manifest is read, and the bytes that were checked are the bytes that are read. Every value that
goes into the cask must match a fixed form, so nothing from the manifest can change the Ruby code around it. Nothing is
written when a check fails. With --tap the cask is Casks/<token>.rb in that directory and must be newer than the one there.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import keys_from_header
import make_manifest

PACKAGE = "KoG-Client-macOS.dmg"
URL = re.compile(r"https://github\.com/KoG-teeworlds/kog-client/releases/download/([A-Za-z0-9.-]+)/KoG-Client-macOS\.dmg")
SHA256 = re.compile(r"[0-9a-f]{64}")
MAX_MANIFEST_BYTES = 1 << 20
CLOCK_SKEW = 86400
TEMPLATE = os.path.join(HERE, "make_cask_template.rb")
CASKS = {
    "stable": ("kog-client", "Client for the King of Gores Teeworlds servers", "This app is not notarised by Apple, so"),
    "canary": ("kog-client@canary", "Unstable canary build of the KoG Teeworlds client",
               "This is an unstable build and it is not notarised by Apple, so"),
    "dev": ("kog-client@dev", "Unstable dev build of the KoG Teeworlds client",
            "This is an unstable build and it is not notarised by Apple, so"),
}


class Refused(Exception):
    pass


def expected_tag(channel, version):
    # kog-channel.yml tags canary and dev builds <channel>-<run number>, kog-release.yml tags stable releases v<version>
    return "v" + version if channel == "stable" else "%s-%s" % (channel, version.rsplit(".", 1)[1])


def ruby_url(channel):
    # The URL as Ruby derives it from the version: Homebrew's audit wants a versioned URL, or a sha256 :no_check. The ends
    # match expected_tag(), which the manifest's own URL has to pass.
    tag = 'v#{version}' if channel == "stable" else channel + '-#{version.split(".").last}'
    return "https://github.com/KoG-teeworlds/kog-client/releases/download/%s/%s" % (tag, PACKAGE)


def expand_ruby_url(channel, version):
    return ruby_url(channel).replace('#{version.split(".").last}', version.rsplit(".", 1)[1]).replace("#{version}", version)


def check_signatures(channel, manifest, sig, sigb, kogsign):
    header = os.environ.get("KOG_PUBKEY_HEADER") or os.path.join(ROOT, "src", "engine", "client", "kog_update_pubkey.h")
    text = open(header).read()
    if re.search(r"#define KOG_UPDATE_KEYS_PLACEHOLDER_%s 1" % channel.upper(), text):
        raise Refused("the keys of the %s channel are placeholders" % channel)
    keys = keys_from_header.array(text, "KOG_%s_CI_KEYS" % channel.upper())
    if channel == "stable":
        keys += keys_from_header.array(text, "KOG_STABLE_BACKUP_CI_KEYS")
    if not any(subprocess.run([kogsign, "verify", key, manifest, sig], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                              check=False).returncode == 0 for key in keys):
        raise Refused("the CI signature is not valid for any key of the %s channel" % channel)
    if channel == "stable":
        signers = keys_from_header.allowed_signers(text)
        if not sigb or not signers:
            raise Refused("a stable manifest needs the owner signature")
        allowed = os.path.join(os.path.dirname(manifest), "allowed_signers")
        with open(allowed, "w") as f:
            f.write(signers + "\n")
        with open(manifest, "rb") as f:
            result = subprocess.run(["ssh-keygen", "-Y", "verify", "-f", allowed, "-I", "owner", "-n", "kog-client-release",
                                     "-s", sigb], stdin=f, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
        if result.returncode != 0:
            raise Refused("the owner signature is not valid")


def cask_values(channel, manifest, now):
    if not isinstance(manifest, dict) or manifest.get("format") != 2:
        raise Refused("not a manifest of format 2")
    if manifest.get("channel") != channel:
        raise Refused("the manifest is of channel %r, not %s" % (manifest.get("channel"), channel))
    version = manifest.get("version")
    if not isinstance(version, str) or not re.fullmatch(make_manifest.VERSION_FORMS[channel], version):
        raise Refused("not a %s version: %r" % (channel, version))
    if manifest.get("halted"):
        raise Refused("the manifest is halted")
    issued, expires = manifest.get("issued"), manifest.get("expires")
    if type(issued) is not int or type(expires) is not int or issued > now + CLOCK_SKEW or expires < now:
        raise Refused("the manifest is expired or not yet valid")
    entries = [p for p in manifest.get("packages") or [] if isinstance(p, dict) and p.get("name") == PACKAGE]
    if len(entries) != 1:
        raise Refused("the manifest has %d entries for %s" % (len(entries), PACKAGE))
    url, sha256, size = entries[0].get("url"), entries[0].get("sha256"), entries[0].get("size")
    match = URL.fullmatch(url) if isinstance(url, str) else None
    if not match or match.group(1) != expected_tag(channel, version) or url != expand_ruby_url(channel, version):
        raise Refused("not the release URL of %s %s: %r" % (channel, version, url))
    if not isinstance(sha256, str) or not SHA256.fullmatch(sha256):
        raise Refused("not a SHA-256: %r" % sha256)
    if type(size) is not int or size <= 0:
        raise Refused("not a size: %r" % size)
    return version, sha256


def render(channel, version, sha256):
    token, desc, notarisation = CASKS[channel]
    others = ", ".join('"%s"' % CASKS[other][0] for other in ("stable", "canary", "dev") if other != channel)
    values = {"@TOKEN@": token, "@VERSION@": version, "@SHA256@": sha256, "@URL@": ruby_url(channel), "@DESC@": desc,
              "@CONFLICTS@": others, "@NOTARISATION@": notarisation}
    text = open(TEMPLATE).read()
    for key, value in values.items():
        text = text.replace(key, value)
    if re.search(r"@[A-Z]+@", text):
        raise Refused("the template has a placeholder that is not filled")
    return text


def tap_version(path):
    if not os.path.exists(path):
        return None
    match = re.search(r'^  version "([^"]+)"$', open(path).read(), re.MULTILINE)
    if not match:
        raise Refused("no version in %s" % path)
    return match.group(1)


def write_atomically(path, text):
    directory = os.path.dirname(os.path.abspath(path))
    os.makedirs(directory, exist_ok=True)
    fd, temporary = tempfile.mkstemp(dir=directory, prefix=".cask-")
    with os.fdopen(fd, "w") as f:
        f.write(text)
    os.chmod(temporary, 0o644)
    os.replace(temporary, path)


def build_kogsign(work):
    path = os.path.join(work, "kogsign")
    external = os.path.join(ROOT, "src", "engine", "external", "monocypher")
    subprocess.run(["cc", "-O2", "-o", path, os.path.join(HERE, "kogsign.c"), os.path.join(external, "monocypher.c"),
                    os.path.join(external, "monocypher-ed25519.c"), "-I" + external], check=True)
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--channel", required=True, choices=sorted(CASKS))
    parser.add_argument("--manifest", required=True)
    parser.add_argument("--sig", required=True)
    parser.add_argument("--sigb")
    target = parser.add_mutually_exclusive_group(required=True)
    target.add_argument("--tap", help="the checkout of the tap; the cask is written to Casks/<token>.rb in it")
    target.add_argument("--out", help="the file to write, without a comparison to a tap")
    parser.add_argument("--kogsign", help="a built scripts/kog/kogsign.c (built into a temporary directory if not given)")
    parser.add_argument("--now", type=int, help="the time in seconds, for tests")
    args = parser.parse_args()
    now = args.now if args.now is not None else int(time.time())

    work = tempfile.mkdtemp()
    try:
        with open(args.manifest, "rb") as f:
            data = f.read(MAX_MANIFEST_BYTES + 1)
        if len(data) > MAX_MANIFEST_BYTES:
            raise Refused("the manifest is larger than %d bytes" % MAX_MANIFEST_BYTES)
        checked = os.path.join(work, "update.json")
        with open(checked, "wb") as f:
            f.write(data)
        kogsign = args.kogsign or build_kogsign(work)
        check_signatures(args.channel, checked, args.sig, args.sigb, kogsign)
        try:
            manifest = json.loads(data)
        except ValueError:
            raise Refused("the manifest is not JSON")
        version, sha256 = cask_values(args.channel, manifest, now)
        path = args.out or os.path.join(args.tap, "Casks", CASKS[args.channel][0] + ".rb")
        if args.tap:
            previous = tap_version(path)
            if previous is not None and make_manifest.version_key(version) <= make_manifest.version_key(previous):
                raise Refused("version %s is not newer than %s in the tap" % (version, previous))
        write_atomically(path, render(args.channel, version, sha256))
        print("wrote %s: %s %s" % (path, CASKS[args.channel][0], version))
    except Refused as error:
        print("make_cask: refused: %s" % error, file=sys.stderr)
        return 1
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
