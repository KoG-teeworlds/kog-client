"""What a run leaves behind: report.json, timeline.txt, summary.md and status.json for the commit status."""

from __future__ import annotations

import json
from pathlib import Path

from .model import ClientKind, ServerKind, Status, StepResult
from .runner import Checkpoint


def passed(results: list[StepResult]) -> bool:
    return not any(r.status is Status.FAILED for r in results)


def write(out: Path, client: ClientKind, server: ServerKind, results: list[StepResult], checkpoints: list[Checkpoint]) -> None:
    ok = passed(results)
    counts = {s: sum(1 for r in results if r.status is s) for s in Status}
    description = f"{client.value} client, {server.value} server: {counts[Status.PASSED]} passed, {counts[Status.FAILED]} failed, {counts[Status.SKIPPED]} skipped"
    (out / "report.json").write_text(
        json.dumps(
            {
                "client": client.value,
                "server": server.value,
                "passed": ok,
                "steps": [r.as_json() for r in results],
                "checkpoints": [c.as_json() for c in checkpoints],
            },
            indent=2,
        )
        + "\n"
    )
    (out / "status.json").write_text(json.dumps({"state": "success" if ok else "failure", "description": description[:140]}) + "\n")
    lines = [f"{r.started:7.1f}s +{r.seconds:6.1f}s  {r.status.value:7}  {r.step}" + (f"  [{r.reason.value}] {r.detail}" if r.reason else "") for r in results]
    (out / "timeline.txt").write_text("\n".join(lines) + "\n")
    rows = ["| Step | Result | Detail |", "|---|---|---|"]
    rows += [f"| {r.step} | {r.status.value}{' (' + r.reason.value + ')' if r.reason else ''} | {r.detail} |" for r in results]
    shots = ["", "| Checkpoint | Result | Detail |", "|---|---|---|"] + [f"| {c.name} | {'ok' if c.passed else 'FAILED'} | {c.detail} |" for c in checkpoints]
    (out / "summary.md").write_text(f"### Journey: {description}\n\n" + "\n".join(rows + shots) + "\n")
