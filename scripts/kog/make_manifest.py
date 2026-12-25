#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import re
import sys
import time

MAX_FILES = 4096
MAX_UPLOADS = 900
MAX_VALIDITY_DAYS = {"stable": 90, "canary": 30, "dev": 14}
VERSION_FORMS = {
    "stable": r"[0-9]+\.[0-9]+\.[0-9]+",
    "canary": r"[0-9]+\.[0-9]+\.[0-9]+-canary\.[0-9]+",
    "dev": r"[0-9]+\.[0-9]+\.[0-9]+-dev\.[0-9]+",
}
SERVER_NAMES = ("ddnet-server", "kog-server", "ddnet-server.exe")
FORBIDDEN = (".exe", ".dll", ".so", ".dylib", ".sh", ".bat", ".cmd", ".ps1", ".app", ".jar", ".py")


def allowed_path(path):
    if not path.startswith("data/") or len(path) > 200:
        return False
    parts = path.split("/")
    for part in parts:
        if not part or not re.fullmatch(r"[A-Za-z0-9._ +-]+", part) or part.startswith("."):
            return False
    return not path.lower().endswith(FORBIDDEN)


def is_server(path):
    name = path.replace("\\", "/").rsplit("/", 1)[-1].lower()
    return name in SERVER_NAMES or name.startswith("ddnet-server")


def check_version(channel, version):
    if channel not in VERSION_FORMS or not re.fullmatch(VERSION_FORMS[channel], version):
        sys.exit("version %s does not have the form of the %s channel" % (version, channel))


def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()


def tree_hashes(root):
    result, skipped = {}, []
    data_root = os.path.join(root, "data")
    for folder, _, names in os.walk(data_root):
        for name in names:
            full = os.path.join(folder, name)
            rel = os.path.relpath(full, root).replace(os.sep, "/")
            if allowed_path(rel):
                result[rel] = full
            else:
                skipped.append(rel)
    return result, skipped


def asset_url(repo, tag, name):
    return "https://github.com/%s/releases/download/%s/%s" % (repo, tag, name)


def write_json(path, value):
    with open(path, "w") as f:
        json.dump(value, f, indent=2)
        f.write("\n")


NOTES_MAX_BYTES = 1500
NOTES_MAX_LINES = 24
NOTES_MAX_LINE = 200
CHANGE_MAX_BYTES = 120
MAX_CHANGES = 3
NOTES_URL_MAX = 400
NOTES_URL_PREFIXES = ("https://client.kog.tw/", "https://github.com/KoG-teeworlds/")
NOTES_URL_FORBIDDEN = '\\"@?#'
DIRECTION_MARKS = frozenset("\u200e\u200f\u202a\u202b\u202c\u202d\u202e\u2066\u2067\u2068\u2069")


def utf8_len(text):
    """The length in UTF-8 bytes, or None when the text is not valid UTF-8 (a lone surrogate, which is how invalid argv bytes arrive)."""
    try:
        return len(text.encode("utf-8"))
    except UnicodeEncodeError:
        return None


def is_plain_text(text, max_bytes):
    """kog_update.cpp IsPlainText: non-empty, valid UTF-8 of at most max_bytes bytes, no control character, no angle bracket, no direction override."""
    size = utf8_len(text)
    if not text or size is None or size > max_bytes:
        return False
    return not any(ord(ch) < 0x20 or ord(ch) == 0x7F or ch in "<>" or ch in DIRECTION_MARKS for ch in text)


def is_plain_notes(text):
    """kog_update.cpp IsPlainNotes: at most NOTES_MAX_LINES lines of plain text (blank lines allowed), NOTES_MAX_BYTES bytes in all."""
    size = utf8_len(text)
    if not text or size is None or size > NOTES_MAX_BYTES:
        return False
    lines = text.split("\n")
    return len(lines) <= NOTES_MAX_LINES and all(not line or is_plain_text(line, NOTES_MAX_LINE) for line in lines)


def is_allowed_notes_url(url):
    """kog_update.cpp IsAllowedNotesUrl."""
    size = utf8_len(url)
    if size is None or size > NOTES_URL_MAX:
        return False
    if any(ord(ch) <= 0x20 or ch in NOTES_URL_FORBIDDEN for ch in url):
        return False
    for prefix in NOTES_URL_PREFIXES:
        if url.startswith(prefix):
            rest = url[len(prefix):]
            if rest and ".." not in rest:
                return True
    return False


def read_notes(path):
    """The release notes as the client accepts them (kog_update.cpp IsPlainNotes), so a bad file stops the release here."""
    try:
        with open(path, encoding="utf-8", newline="") as f:
            text = f.read().rstrip("\n")
    except UnicodeDecodeError:
        sys.exit("notes: %s is not valid UTF-8, which kog_update.cpp IsPlainNotes requires" % path)
    if not is_plain_notes(text):
        sys.exit("notes: not accepted by kog_update.cpp IsPlainNotes (empty, over %d bytes, over %d lines, a line over %d bytes, markup, control or direction characters)" % (NOTES_MAX_BYTES, NOTES_MAX_LINES, NOTES_MAX_LINE))
    return text


def apply_optional(manifest, args):
    if args.rollout_percent is not None:
        manifest["rollout_percent"] = args.rollout_percent
    if args.min_version:
        manifest["min_version"] = args.min_version
    if args.notes_url:
        if not is_allowed_notes_url(args.notes_url):
            sys.exit("notes_url: not accepted by kog_update.cpp IsAllowedNotesUrl (https://client.kog.tw/ or https://github.com/KoG-teeworlds/, no spaces, quotes, @ ? # or ..)")
        manifest["notes_url"] = args.notes_url
    if args.notes_file:
        manifest["notes"] = read_notes(args.notes_file)
    if args.change:
        if len(args.change) > MAX_CHANGES or not all(is_plain_text(c, CHANGE_MAX_BYTES) for c in args.change):
            sys.exit("changes: at most %d, each plain text of at most %d bytes as kog_update.cpp IsPlainText counts them" % (MAX_CHANGES, CHANGE_MAX_BYTES))
        manifest["changes"] = args.change


def cmd_draft(args):
    check_version(args.channel, args.version)
    tree, skipped = tree_hashes(args.data)
    servers = [rel for rel in tree if is_server(rel)]
    if servers:
        sys.exit("a server file is in the release data: " + ", ".join(servers))
    for rel in skipped:
        print("skipped (not updatable): " + rel, file=sys.stderr)
    hashes = {rel: sha256_file(full) for rel, full in tree.items()}
    if args.init_base:
        write_json(args.init_base, hashes)
        base = hashes
    else:
        base = json.load(open(args.base))
    known = {}
    if args.previous:
        previous = json.load(open(args.previous))
        for entry in previous.get("files", []):
            known[entry["sha256"]] = entry["url"]
    files, uploads = [], []
    for rel in sorted(hashes):
        if base.get(rel) == hashes[rel]:
            continue
        sha = hashes[rel]
        url = known.get(sha) or asset_url(args.repo, args.tag, sha)
        if sha not in known:
            uploads.append({"asset": sha, "source": tree[rel]})
        files.append({"path": rel, "sha256": sha, "size": os.path.getsize(tree[rel]), "url": url})
    remove = sorted(rel for rel in base if rel not in hashes)
    platforms = {}
    for spec in args.client:
        platform, _, path = spec.partition("=")
        name = "client-%s-%s%s" % (platform, args.version, ".exe" if platform.startswith("win") else "")
        if is_server(path):
            sys.exit("a server executable cannot be the client: " + path)
        platforms[platform] = {"client": {"sha256": sha256_file(path), "size": os.path.getsize(path), "url": asset_url(args.repo, args.tag, name)}}
        uploads.append({"asset": name, "source": path})
    packages = []
    for spec in sorted(args.package):
        name, _, path = spec.partition("=")
        if is_server(path) or is_server(name) or not re.fullmatch(r"KoG-Client-[A-Za-z0-9._-]+", name):
            sys.exit("not an allowed package: " + spec)
        packages.append({"name": name, "sha256": sha256_file(path), "size": os.path.getsize(path), "url": asset_url(args.repo, args.tag, name)})
    if len(files) > MAX_FILES or len(uploads) > MAX_UPLOADS:
        sys.exit("too many changed files for one release (%d files, %d uploads): publish a new base" % (len(files), len(uploads)))
    manifest = {
        "format": 2,
        "channel": args.channel,
        "sequence": 0,
        "issued": 0,
        "expires": 0,
        "version": args.version,
        "files": files,
        "platforms": platforms,
        "remove": remove,
    }
    if packages:
        manifest["packages"] = packages
    apply_optional(manifest, args)
    write_json(args.out, manifest)
    write_json(args.uploads, uploads)
    print("draft: %d changed files, %d removals, %d uploads" % (len(files), len(remove), len(uploads)))


def cmd_finalize(args):
    manifest = json.load(open(args.draft))
    now = args.now if args.now is not None else int(time.time())
    limit = MAX_VALIDITY_DAYS.get(manifest.get("channel"))
    if limit is None:
        sys.exit("the draft has no known channel")
    check_version(manifest["channel"], manifest["version"])
    if not 1 <= args.days <= limit:
        sys.exit("--days must be between 1 and %d for the %s channel" % (limit, manifest["channel"]))
    if args.sequence < 1:
        sys.exit("--sequence must be at least 1")
    apply_optional(manifest, args)
    manifest["sequence"] = args.sequence
    manifest["issued"] = now
    manifest["expires"] = now + args.days * 86400
    write_json(args.out, manifest)


def version_key(version):
    match = re.fullmatch(r"([0-9]+)\.([0-9]+)\.([0-9]+)(?:-[a-z]+\.([0-9]+))?", version)
    if not match:
        sys.exit("not a version: " + version)
    major, minor, patch, build = match.groups()
    return (int(major), int(minor), int(patch), int(build) if build is not None else float("inf"))


def cmd_newer(args):
    manifest = json.load(open(args.manifest))
    check_version(manifest["channel"], manifest["version"])
    if not os.path.exists(args.previous):
        return
    previous = json.load(open(args.previous))
    if previous.get("channel") != manifest["channel"]:
        sys.exit("the published manifest is of another channel")
    if version_key(manifest["version"]) <= version_key(previous["version"]):
        sys.exit("version %s is not newer than the published %s" % (manifest["version"], previous["version"]))


def cmd_halt(args):
    manifest = json.load(open(args.previous))
    now = args.now if args.now is not None else int(time.time())
    limit = MAX_VALIDITY_DAYS[manifest["channel"]]
    if not 1 <= args.days <= limit:
        sys.exit("--days must be between 1 and %d" % limit)
    manifest["halted"] = True
    manifest["sequence"] = manifest["sequence"] + 1
    manifest["issued"] = now
    manifest["expires"] = now + args.days * 86400
    write_json(args.out, manifest)


def cmd_check(args):
    manifest = json.load(open(args.manifest))
    entries = [e for e in manifest.get("files", [])]
    for platform in manifest.get("platforms", {}).values():
        if "client" in platform:
            entries.append(platform["client"])
    entries += manifest.get("packages", [])
    bad = 0
    for entry in entries:
        path = os.path.join(args.assets, entry["url"].rsplit("/", 1)[1])
        if not os.path.exists(path):
            continue
        if sha256_file(path) != entry["sha256"] or os.path.getsize(path) != entry["size"]:
            print("MISMATCH: " + path, file=sys.stderr)
            bad += 1
    sys.exit(1 if bad else 0)


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="command", required=True)
    draft = sub.add_parser("draft")
    draft.add_argument("--version", required=True)
    draft.add_argument("--channel", default="stable")
    draft.add_argument("--repo", default="KoG-teeworlds/kog-client")
    draft.add_argument("--tag", required=True)
    draft.add_argument("--data", required=True)
    draft.add_argument("--base")
    draft.add_argument("--init-base")
    draft.add_argument("--previous")
    draft.add_argument("--package", action="append", default=[], metavar="NAME=PATH")
    draft.add_argument("--rollout-percent", type=int, choices=range(0, 101), metavar="0-100")
    draft.add_argument("--min-version")
    draft.add_argument("--notes-url")
    draft.add_argument("--notes-file")
    draft.add_argument("--change", action="append", default=[])
    draft.add_argument("--client", action="append", default=[])
    draft.add_argument("--out", required=True)
    draft.add_argument("--uploads", required=True)
    final = sub.add_parser("finalize")
    final.add_argument("--draft", required=True)
    final.add_argument("--sequence", type=int, required=True)
    final.add_argument("--days", type=int, default=30)
    final.add_argument("--now", type=int)
    final.add_argument("--rollout-percent", type=int, choices=range(0, 101), metavar="0-100")
    final.add_argument("--min-version")
    final.add_argument("--notes-url")
    final.add_argument("--notes-file")
    final.add_argument("--change", action="append", default=[])
    final.add_argument("--out", required=True)
    newer = sub.add_parser("newer")
    newer.add_argument("--manifest", required=True)
    newer.add_argument("--previous", required=True)
    halt = sub.add_parser("halt")
    halt.add_argument("--previous", required=True)
    halt.add_argument("--days", type=int, default=7)
    halt.add_argument("--now", type=int)
    halt.add_argument("--out", required=True)
    check = sub.add_parser("check")
    check.add_argument("--manifest", required=True)
    check.add_argument("--assets", required=True)
    args = parser.parse_args()
    if args.command == "draft" and not (args.base or args.init_base):
        parser.error("draft needs --base or --init-base")
    {"draft": cmd_draft, "finalize": cmd_finalize, "halt": cmd_halt, "newer": cmd_newer, "check": cmd_check}[args.command](args)


if __name__ == "__main__":
    main()
