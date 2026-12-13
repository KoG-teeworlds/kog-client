#!/usr/bin/env python3
"""Tests of make_cask.py: the cask byte for byte against test_make_cask_expected.rb, the tap rule, and every refusal.

Signs its manifests with test keys in a copy of the key header; run by kog-checks.yml. Needs cc, and ssh-keygen for the
stable cases (skipped without it).
"""
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import keys_from_header
import make_cask

EXPECTED = os.path.join(HERE, "test_make_cask_expected.rb")
ISSUED = 1795904915
NOW = ISSUED + 3600
failures = []


def check(condition, what):
    print(("ok    " if condition else "FAIL  ") + what)
    if not condition:
        failures.append(what)


class Fixture:
    def __init__(self, work):
        self.work = work
        self.kogsign = make_cask.build_kogsign(work)
        self.key = os.path.join(work, "ci.key")
        self.pub = self.keygen(self.key)
        self.other_key = os.path.join(work, "other.key")
        self.keygen(self.other_key)
        self.header = os.path.join(work, "header.h")
        text = open(os.path.join(ROOT, "src", "engine", "client", "kog_update_pubkey.h")).read()
        for channel in ("CANARY", "DEV"):
            text = keys_from_header.set_array(text, "KOG_%s_CI_KEYS" % channel, [self.pub])
        open(self.header, "w").write(text)
        self.count = 0

    def keygen(self, path):
        return subprocess.run([self.kogsign, "keygen", path], check=True, capture_output=True, text=True).stdout.strip()

    def manifest(self, channel="canary", number=56, key=None, raw=None, **changes):
        self.count += 1
        version = {"canary": "0.1.0-canary.%d", "dev": "0.1.0-dev.%d", "stable": "0.1.%d"}[channel] % number
        tag = "v" + version if channel == "stable" else "%s-%d" % (channel, number)
        release = "https://github.com/KoG-teeworlds/kog-client/releases/download/%s/" % tag
        manifest = {
            "format": 2, "channel": channel, "version": version, "sequence": 40, "issued": ISSUED, "expires": ISSUED + 30 * 86400,
            "files": [], "remove": [],
            "packages": [
                {"name": "KoG-Client-linux.tar.xz", "sha256": "b3" * 32, "size": 44575564, "url": release + "KoG-Client-linux.tar.xz"},
                {"name": "KoG-Client-macOS.dmg", "sha256": "aed77185a3a23c20096bcb6dad9ab5276823986fe1fbcabb74ceb60b025bd083",
                 "size": 54054740, "url": release + "KoG-Client-macOS.dmg"},
            ],
        }
        for name, value in changes.items():
            if name.startswith("dmg_"):
                manifest["packages"][1][name[4:]] = value
            else:
                manifest[name] = value
        path = os.path.join(self.work, "update%d.json" % self.count)
        with open(path, "wb") as f:
            f.write(raw if raw is not None else json.dumps(manifest, indent=2).encode())
        sig = path + ".sig"
        with open(sig, "w") as f:
            subprocess.run([self.kogsign, "sign", key or self.key, path], check=True, stdout=f)
        return path, sig

    def run(self, channel, manifest, sig, *extra, header=None):
        env = dict(os.environ, KOG_PUBKEY_HEADER=header or self.header)
        command = [sys.executable, os.path.join(HERE, "make_cask.py"), "--channel", channel, "--manifest", manifest, "--sig", sig,
                   "--kogsign", self.kogsign, "--now", str(NOW)] + list(extra)
        return subprocess.run(command, env=env, capture_output=True, text=True, check=False)


def refused(fixture, what, needle, channel="canary", manifest=None, header=None, extra=()):
    manifest = manifest or fixture.manifest()
    out = os.path.join(fixture.work, "refused.rb")
    result = fixture.run(channel, manifest[0], manifest[1], "--out", out, *extra, header=header)
    check(result.returncode == 1 and needle in result.stderr and not os.path.exists(out),
          "refuses %s (%s)" % (what, result.stderr.strip() or "accepted"))


def main():
    work = tempfile.mkdtemp()
    try:
        fixture = Fixture(work)

        out = os.path.join(work, "cask.rb")
        result = fixture.run("canary", *fixture.manifest(), "--out", out)
        check(result.returncode == 0 and open(out, "rb").read() == open(EXPECTED, "rb").read(),
              "the canary cask equals test_make_cask_expected.rb byte for byte")
        again = os.path.join(work, "again.rb")
        fixture.run("canary", *fixture.manifest(), "--out", again)
        check(open(out, "rb").read() == open(again, "rb").read(), "the output is deterministic")

        dev = os.path.join(work, "dev.rb")
        fixture.run("dev", *fixture.manifest("dev", 3), "--out", dev)
        text = open(dev).read() if os.path.exists(dev) else ""
        check('cask "kog-client@dev" do' in text and 'conflicts_with cask: ["kog-client", "kog-client@canary"]' in text
              and '/download/dev-#{version.split(".").last}/KoG-Client-macOS.dmg' in text, "the dev cask has its token, conflicts and URL")
        for channel, version, tag in (("canary", "0.1.0-canary.56", "canary-56"), ("dev", "0.2.1-dev.1234", "dev-1234"),
                                      ("stable", "1.20.3", "v1.20.3")):
            check(make_cask.expand_ruby_url(channel, version) ==
                  "https://github.com/KoG-teeworlds/kog-client/releases/download/%s/KoG-Client-macOS.dmg" % tag,
                  "the URL Ruby makes from %s is the release URL" % version)

        tap = os.path.join(work, "tap")
        cask = os.path.join(tap, "Casks", "kog-client@canary.rb")
        first = fixture.run("canary", *fixture.manifest(number=56), "--tap", tap)
        newer = fixture.run("canary", *fixture.manifest(number=57), "--tap", tap)
        check(first.returncode == 0 and newer.returncode == 0 and 'version "0.1.0-canary.57"' in open(cask).read(),
              "a newer version replaces the cask in the tap")
        for number in (57, 56):
            older = fixture.run("canary", *fixture.manifest(number=number), "--tap", tap)
            check(older.returncode == 1 and "not newer" in older.stderr and 'version "0.1.0-canary.57"' in open(cask).read(),
                  "refuses canary.%d over canary.57 and keeps the cask" % number)

        path, sig = fixture.manifest()
        with open(path, "r+b") as f:
            data = f.read().replace(b"aed77185", b"aed77186")
            f.seek(0)
            f.write(data)
        refused(fixture, "a manifest changed after signing", "CI signature", manifest=(path, sig))
        refused(fixture, "a signature by a key the header does not have", "CI signature", manifest=fixture.manifest(key=fixture.other_key))
        garbage = fixture.manifest()
        with open(garbage[1], "w") as f:
            f.write("kog-update-sig-v1 00000000 " + "00" * 64 + "\n")
        refused(fixture, "a signature that is not one", "CI signature", manifest=garbage)
        refused(fixture, "the keys of the real header for a test key", "CI signature",
                header=os.path.join(ROOT, "src", "engine", "client", "kog_update_pubkey.h"))
        refused(fixture, "a dev manifest for the canary cask", "channel", manifest=fixture.manifest("dev", 3))
        refused(fixture, "a halted manifest", "halted", manifest=fixture.manifest(halted=True))
        refused(fixture, "an expired manifest", "expired", manifest=fixture.manifest(expires=NOW - 1))
        refused(fixture, "a manifest from the future", "not yet valid", manifest=fixture.manifest(issued=NOW + 2 * 86400))
        refused(fixture, "format 1", "format 2", manifest=fixture.manifest(format=1))
        refused(fixture, "a version that is not a canary version", "not a canary version", manifest=fixture.manifest(version="0.1.0"))
        refused(fixture, "Ruby in the version", "not a canary version",
                manifest=fixture.manifest(version='0.1.0-canary.56" do system("id") end #'))
        base = "https://github.com/KoG-teeworlds/kog-client/releases/download/"
        for what, url in (("another repository", "https://github.com/someone/kog-client/releases/download/canary-56/KoG-Client-macOS.dmg"),
                          ("plain http", "http://github.com/KoG-teeworlds/kog-client/releases/download/canary-56/KoG-Client-macOS.dmg"),
                          ("the tag of another build", base + "canary-55/KoG-Client-macOS.dmg"),
                          ("a query", base + "canary-56/KoG-Client-macOS.dmg?x=1"),
                          ("another file", base + "canary-56/KoG-Client-linux.tar.xz"),
                          ("a quote", base + 'canary-56/KoG-Client-macOS.dmg"'),
                          ("no URL", None)):
            refused(fixture, "a URL with %s" % what, "release URL", manifest=fixture.manifest(dmg_url=url))
        for what, value in (("upper case", "AED77185" + "a" * 56), ("short", "aed77185"), ("a quote", '"' + "a" * 63), ("a number", 1)):
            refused(fixture, "a SHA-256 in %s" % what, "SHA-256", manifest=fixture.manifest(dmg_sha256=value))
        refused(fixture, "a size of 0", "size", manifest=fixture.manifest(dmg_size=0))
        refused(fixture, "no macOS package", "0 entries", manifest=fixture.manifest(packages=[]))
        twice = fixture.manifest()
        data = json.load(open(twice[0]))
        data["packages"].append(dict(data["packages"][1]))
        refused(fixture, "two macOS packages", "2 entries", manifest=fixture.manifest(packages=data["packages"]))
        refused(fixture, "a signed file that is not JSON", "not JSON", manifest=fixture.manifest(raw=b"{not json"))
        refused(fixture, "a manifest over 1 MiB", "larger", manifest=fixture.manifest(raw=b" " * ((1 << 20) + 1)))
        refused(fixture, "stable while its keys are placeholders", "placeholders", channel="stable", manifest=fixture.manifest("stable", 2))

        if shutil.which("ssh-keygen"):
            stable(fixture)
        else:
            print("skip  the stable cases need ssh-keygen")
        push(fixture, out)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    if failures:
        print("%d failed" % len(failures), file=sys.stderr)
        return 1
    print("make_cask ok")
    return 0


def stable(fixture):
    owner_key = os.path.join(fixture.work, "owner.key")
    fixture.keygen(owner_key)
    path, sig = fixture.manifest("stable", 2)
    sigb = path + ".sigb"
    with open(sigb, "w") as f:
        owner = subprocess.run([sys.executable, os.path.join(HERE, "sk_emulate.py"), fixture.kogsign, owner_key, "ssh:",
                                "kog-client-release", path], check=True, stdout=f, stderr=subprocess.PIPE, text=True).stderr.strip()
    header = os.path.join(fixture.work, "stable.h")
    text = keys_from_header.set_array(open(fixture.header).read(), "KOG_STABLE_CI_KEYS", [fixture.pub, "ab" * 32])
    open(header, "w").write(keys_from_header.set_owner(text, [owner], ["cd" * 32]))
    out = os.path.join(fixture.work, "stable.rb")
    result = fixture.run("stable", path, sig, "--sigb", sigb, "--out", out, header=header)
    text = open(out).read() if os.path.exists(out) else ""
    check(result.returncode == 0 and 'cask "kog-client" do' in text and 'version "0.1.2"' in text
          and '/download/v#{version}/KoG-Client-macOS.dmg' in text,
          "a stable manifest with both signatures gives the stable cask (%s)" % result.stderr.strip())
    refused(fixture, "stable without the owner signature", "owner signature", channel="stable", manifest=(path, sig), header=header)
    other = fixture.manifest("stable", 3)
    refused(fixture, "an owner signature of another manifest", "owner signature", channel="stable", manifest=other, header=header,
            extra=("--sigb", sigb))


def push(fixture, cask):
    git = ["git", "-c", "user.name=test", "-c", "user.email=test@example.invalid", "-c", "init.defaultBranch=main"]
    remote = os.path.join(fixture.work, "tap.git")
    seed = os.path.join(fixture.work, "seed")
    subprocess.run(git + ["init", "-q", "--bare", remote], check=True)
    subprocess.run(git + ["init", "-q", seed], check=True)
    open(os.path.join(seed, "README.md"), "w").write("tap\n")
    subprocess.run(git + ["-C", seed, "add", "-A"], check=True)
    subprocess.run(git + ["-C", seed, "commit", "-qm", "seed"], check=True)
    subprocess.run(git + ["-C", seed, "push", "-q", remote, "HEAD:refs/heads/main"], check=True)
    named = os.path.join(fixture.work, "kog-client@canary.rb")
    shutil.copyfile(cask, named)
    script = os.path.join(HERE, "push_cask.sh")
    env = dict(os.environ, KOG_TAP_REMOTE="file://" + remote, GIT_AUTHOR_NAME="test", GIT_AUTHOR_EMAIL="test@example.invalid",
               GIT_COMMITTER_NAME="test", GIT_COMMITTER_EMAIL="test@example.invalid")
    run = lambda *args: subprocess.run(["bash", script] + list(args), env=env, capture_output=True, text=True, check=False)
    result = run("canary", "0.1.0-canary.56", named)
    shown = subprocess.run(["git", "--git-dir", remote, "show", "bump/canary-56:Casks/kog-client@canary.rb"], capture_output=True, check=False)
    main_files = subprocess.run(["git", "--git-dir", remote, "ls-tree", "-r", "--name-only", "main"], capture_output=True, text=True, check=True).stdout
    check(result.returncode == 0 and shown.stdout == open(cask, "rb").read() and "Casks" not in main_files,
          "push_cask.sh pushes the cask to bump/canary-56 and leaves main alone (%s)" % result.stderr.strip())
    changed = os.path.join(fixture.work, "changed", "kog-client@canary.rb")
    os.makedirs(os.path.dirname(changed))
    open(changed, "w").write(open(cask).read().replace("Unstable canary build", "Changed canary build"))
    again = run("canary", "0.1.0-canary.56", changed)
    shown = subprocess.run(["git", "--git-dir", remote, "show", "bump/canary-56:Casks/kog-client@canary.rb"], capture_output=True, check=False)
    check(again.returncode != 0 and shown.stdout == open(cask, "rb").read(),
          "push_cask.sh does not overwrite a branch that exists with another cask")
    for what, args in (("another version", ("canary", "0.1.0-canary.57", named)), ("stable", ("stable", "0.1.0", named)),
                       ("a version with a path", ("canary", "0.1.0-canary.56/../x", named)), ("another file name", ("canary", "0.1.0-canary.56", cask))):
        result = run(*args)
        check(result.returncode != 0, "push_cask.sh refuses %s (%s)" % (what, result.stderr.strip()))


if __name__ == "__main__":
    sys.exit(main())
