"""usage: main.py [--client kog|ddnet] [--server ddnet|kog] [--out DIR] [--update-baselines]"""

from __future__ import annotations

import argparse
import asyncio
from pathlib import Path

from . import report
from .model import ClientKind, JourneyError, ServerKind, load
from .runner import Layout, Run

HERE = Path(__file__).resolve().parent.parent


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Plays the journey with a real client and takes pictures.")
    parser.add_argument("--client", type=ClientKind, choices=list(ClientKind), default=ClientKind.KOG)
    parser.add_argument("--server", type=ServerKind, choices=list(ServerKind), default=ServerKind.DDNET)
    parser.add_argument("--out", type=Path, default=Path("/out"))
    parser.add_argument("--root", type=Path, default=Path("/opt"), help="where the image installed the clients and servers")
    parser.add_argument("--journey", type=Path, default=HERE / "journey.json")
    parser.add_argument("--baselines", type=Path, default=HERE / "baselines")
    parser.add_argument("--client-setting", action="append", default=[], metavar="SETTING", help="one more client setting, for example to make a deliberate visual change")
    parser.add_argument("--update-baselines", action="store_true", help="write the pictures of this run as the new baselines")
    args = parser.parse_args(argv)
    try:
        journey = load(args.journey)
    except JourneyError as err:
        parser.error(str(err))
    out = args.out / args.client.value
    out.mkdir(parents=True, exist_ok=True)
    run = Run(journey, Layout(args.root, out, args.baselines), args.client, args.server, args.update_baselines, tuple(args.client_setting))
    results = asyncio.run(run.play())
    report.write(out, args.client, args.server, results, run.checkpoints)
    print((out / "timeline.txt").read_text(), end="")
    return 0 if report.passed(results) else 1
