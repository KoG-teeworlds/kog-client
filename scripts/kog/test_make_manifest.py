#!/usr/bin/env python3
"""Tests of the text rules of make_manifest.py against src/test/kog_update_notes_vector.h, the copy of protocol test_vectors/update-manifest.json
that src/test/kog_update_test.cpp checks too: the producer must reject exactly what kog_update.cpp rejects. Run by kog-checks.yml."""
import json
import os
import re
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import make_manifest

VECTOR = os.path.join(ROOT, "src", "test", "kog_update_notes_vector.h")
failures = []


def check(condition, what):
    print(("ok    " if condition else "FAIL  ") + what)
    if not condition:
        failures.append(what)


def load_vector():
    with open(VECTOR, encoding="utf-8") as f:
        text = f.read()
    match = re.search(r'R"JSON\((.*?)\)JSON"', text, re.S)
    return json.loads(match.group(1))


def refused(call):
    try:
        call()
    except SystemExit as exit_:
        return bool(exit_.code)
    return False


def notes_accepted(notes):
    with tempfile.TemporaryDirectory() as work:
        path = os.path.join(work, "notes.txt")
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write(notes)
        return not refused(lambda: make_manifest.read_notes(path))


def notes_bytes_accepted(data):
    with tempfile.TemporaryDirectory() as work:
        path = os.path.join(work, "notes.txt")
        with open(path, "wb") as f:
            f.write(data)
        return not refused(lambda: make_manifest.read_notes(path))


class Args:
    rollout_percent = None
    min_version = None
    notes_url = None
    notes_file = None
    change = []


def options_accepted(**fields):
    args = Args()
    for name, value in fields.items():
        setattr(args, name, value)
    return not refused(lambda: make_manifest.apply_optional({}, args))


def main():
    vector = load_vector()
    limits = vector["limits"]
    check(limits["max_bytes"] == make_manifest.NOTES_MAX_BYTES, "vector max_bytes is what make_manifest.py uses (kog_update.cpp MAX_NOTES_BYTES)")
    check(limits["max_lines"] == make_manifest.NOTES_MAX_LINES, "vector max_lines is what make_manifest.py uses (kog_update.cpp MAX_NOTES_LINES)")
    check(limits["max_line"] == make_manifest.NOTES_MAX_LINE, "vector max_line is what make_manifest.py uses (kog_update.cpp MAX_NOTES_LINE_LENGTH)")
    check(len(vector["cases"]) >= 10, "the vector has its cases")
    for case in vector["cases"]:
        check(notes_accepted(case["notes"]) == case["valid"], "make_manifest.py and kog_update.cpp agree: " + case["name"])

    two = "ä"
    cjk = "日"
    check(notes_accepted(two * 100), "notes: 100 two-byte characters (200 bytes) are valid")
    check(not notes_accepted(two * 101), "notes: 101 two-byte characters (202 bytes) are invalid")
    check(options_accepted(change=[two * 60]), "change: 60 two-byte characters (120 bytes) are valid")
    check(not options_accepted(change=[two * 61]), "change: 61 two-byte characters are invalid")
    check(options_accepted(change=[cjk * 40]), "change: 40 CJK characters (120 bytes) are valid")
    check(not options_accepted(change=[cjk * 70]), "change: 70 CJK characters (210 bytes) are invalid")
    check(not options_accepted(change=["a <b> change"]), "change: '<' is invalid")
    check(not options_accepted(change=["a > change"]), "change: '>' is invalid")
    check(not options_accepted(change=["a ‮ change"]), "change: a direction override is invalid")
    check(not options_accepted(change=["a\tb"]), "change: a control character is invalid")
    check(not options_accepted(change=["a\x00b"]), "change: a NUL is invalid")
    check(not options_accepted(change=[os.fsdecode(b"a\xffb")]), "change: invalid UTF-8 is invalid")
    check(not options_accepted(notes_url="https://client.kog.tw/" + os.fsdecode(b"a\xffb")), "notes_url: invalid UTF-8 is invalid")
    check(not notes_bytes_accepted(b"a\xffb\n"), "notes: invalid UTF-8 in the file is invalid")
    check(not options_accepted(change=[""]), "change: empty is invalid")
    check(not options_accepted(change=["a", "b", "c", "d"]), "change: four entries are invalid")
    check(options_accepted(change=["Faster start", "Fixes a crash", two]), "change: three plain entries are valid")

    for url, valid in (
        ("https://client.kog.tw/notes/0.2.0", True),
        ("https://github.com/KoG-teeworlds/kog-client/releases/tag/v0.2.0", True),
        ("https://evil.example/notes", False),
        ("https://github.com/other-org/repo", False),
        ("http://client.kog.tw/notes", False),
        ("https://client.kog.tw/", False),
        ("https://client.kog.tw/a/../b", False),
        ("https://client.kog.tw/a b", False),
        ("https://client.kog.tw/a@b", False),
        ("https://client.kog.tw/a?b=c", False),
        ("https://client.kog.tw/a#b", False),
        ("https://client.kog.tw/a\\b", False),
        ("https://client.kog.tw/" + "a" * 400, False),
    ):
        check(options_accepted(notes_url=url) == valid, "notes_url %s: %s" % ("valid" if valid else "invalid", url[:60]))
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
