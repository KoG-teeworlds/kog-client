#!/usr/bin/env python3
"""Ratchet: URLs are parsed by engine/shared/kog_uri (RFC 3986), not by prefix checks.

Counts the remaining hand-rolled scheme prefix checks and libcurl URL parsing in src/.
The count may only fall: a rise fails, and a fall fails until CEILING is lowered to match.
"""
import re
import sys
from pathlib import Path

CEILING = 5

PATTERN = re.compile(r'str_startswith(?:_nocase)?\([^;]*"[A-Za-z0-9+.-]*://|\bcurl_url\w*\(|\bCURLU\b')
SKIP = ("src/test/", "src/engine/external/", "src/engine/shared/kog_uri.")


def hits(root: Path) -> list[str]:
    found = []
    for path in sorted((root / "src").rglob("*")):
        rel = path.relative_to(root).as_posix()
        if path.suffix not in (".cpp", ".h") or rel.startswith(SKIP):
            continue
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            if PATTERN.search(line):
                found.append(f"{rel}:{number}: {line.strip()}")
    return found


def main() -> int:
    found = hits(Path(__file__).resolve().parents[2])
    if len(found) == CEILING:
        return 0
    verdict = "rose above" if len(found) > CEILING else "fell below"
    print(f"hand-rolled URL parsing {verdict} the ceiling {CEILING}: now {len(found)}", file=sys.stderr)
    print("Parse URLs with KogUri (src/engine/shared/kog_uri.h); when sites are removed, lower CEILING.", file=sys.stderr)
    print("\n".join(found), file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
