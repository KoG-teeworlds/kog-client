"""The journey as data: typed steps, actions and results."""

from __future__ import annotations

import json
import re
from dataclasses import dataclass, field
from enum import StrEnum
from pathlib import Path
from typing import Any


class ClientKind(StrEnum):
    KOG = "kog"
    DDNET = "ddnet"


class ServerKind(StrEnum):
    DDNET = "ddnet"
    KOG = "kog"


class Capability(StrEnum):
    """What a run offers; a step lists what it needs."""

    KOG_CLIENT = "kog_client"
    KOG_SERVER = "kog_server"
    JOURNEY_COMMANDS = "journey_commands"
    DEV_ACCOUNT = "dev_account"
    DEV_STACK = "dev_stack"


class ActionKind(StrEnum):
    START_SERVER = "start_server"
    START_CLIENT = "start_client"
    SERVER_CMD = "server_cmd"
    CLIENT_CMD = "client_cmd"
    KEY_DOWN = "key_down"
    KEY_UP = "key_up"
    WAIT_SERVER = "wait_server"
    WAIT_CLIENT = "wait_client"
    CHECKPOINT = "checkpoint"
    STOP_CLIENT = "stop_client"
    STOP_SERVER = "stop_server"


class Status(StrEnum):
    PASSED = "passed"
    FAILED = "failed"
    SKIPPED = "skipped"


class Reason(StrEnum):
    """Why a step did not pass; the only place a skip or failure gets its name."""

    TIMEOUT = "timeout"
    PROCESS_EXITED = "process_exited"
    VISUAL_DIFF = "visual_diff"
    NO_BASELINE = "no_baseline"
    SIZE_MISMATCH = "size_mismatch"
    NO_SCREENSHOT = "no_screenshot"
    NEEDS_KOG_CLIENT = "needs_kog_client"
    NEEDS_KOG_SERVER = "needs_kog_server"
    NEEDS_JOURNEY_COMMANDS = "needs_journey_commands"
    NEEDS_DEV_ACCOUNT = "needs_dev_account"
    NEEDS_DEV_STACK = "needs_dev_stack"
    NOT_APPLICABLE = "not_applicable"
    EARLIER_STEP_FAILED = "earlier_step_failed"


NEEDS_REASON = {
    Capability.KOG_CLIENT: Reason.NEEDS_KOG_CLIENT,
    Capability.KOG_SERVER: Reason.NEEDS_KOG_SERVER,
    Capability.JOURNEY_COMMANDS: Reason.NEEDS_JOURNEY_COMMANDS,
    Capability.DEV_ACCOUNT: Reason.NEEDS_DEV_ACCOUNT,
    Capability.DEV_STACK: Reason.NEEDS_DEV_STACK,
}


@dataclass(frozen=True)
class Rect:
    x: int
    y: int
    w: int
    h: int


@dataclass(frozen=True)
class Action:
    kind: ActionKind
    command: str = ""
    key: str = ""
    pattern: re.Pattern[str] | None = None
    timeout: float | None = None
    name: str = ""
    frames: int = 6
    ignore: tuple[Rect, ...] = ()
    max_diff_fraction: float | None = None


@dataclass(frozen=True)
class Step:
    id: str
    title: str
    timeout: float
    requires: tuple[Capability, ...]
    actions: tuple[Action, ...]
    skip_note: str = ""
    always: bool = False
    excludes: tuple[Capability, ...] = ()


@dataclass(frozen=True)
class VisualPolicy:
    pixel_tolerance: int
    max_diff_fraction: float
    blur: float


@dataclass(frozen=True)
class Journey:
    width: int
    height: int
    visual: VisualPolicy
    server_settings: tuple[str, ...]
    client_settings: dict[str, tuple[str, ...]]
    steps: tuple[Step, ...]


@dataclass(frozen=True)
class StepResult:
    step: str
    status: Status
    reason: Reason | None = None
    detail: str = ""
    started: float = 0.0
    seconds: float = 0.0
    checkpoints: tuple[str, ...] = field(default=())

    def as_json(self) -> dict[str, Any]:
        return {
            "step": self.step,
            "status": self.status.value,
            "reason": self.reason.value if self.reason else None,
            "detail": self.detail,
            "started": round(self.started, 3),
            "seconds": round(self.seconds, 3),
            "checkpoints": list(self.checkpoints),
        }


class JourneyError(Exception):
    """The journey file is wrong."""


def _only(data: dict[str, Any], allowed: set[str], where: str) -> None:
    extra = set(data) - allowed
    if extra:
        raise JourneyError(f"{where}: unknown keys {sorted(extra)}")


def _action(raw: dict[str, Any], where: str) -> Action:
    _only(raw, {"do", "cmd", "key", "pattern", "timeout", "name", "frames", "ignore", "max_diff_fraction"}, where)
    try:
        kind = ActionKind(raw["do"])
    except (KeyError, ValueError) as err:
        raise JourneyError(f"{where}: bad action {raw.get('do')!r}") from err
    pattern = re.compile(raw["pattern"]) if "pattern" in raw else None
    if kind in (ActionKind.WAIT_SERVER, ActionKind.WAIT_CLIENT) and pattern is None:
        raise JourneyError(f"{where}: {kind} needs a pattern")
    if kind in (ActionKind.SERVER_CMD, ActionKind.CLIENT_CMD) and not raw.get("cmd"):
        raise JourneyError(f"{where}: {kind} needs cmd")
    if kind in (ActionKind.KEY_DOWN, ActionKind.KEY_UP) and not raw.get("key"):
        raise JourneyError(f"{where}: {kind} needs key")
    if kind is ActionKind.CHECKPOINT and not raw.get("name"):
        raise JourneyError(f"{where}: checkpoint needs a name")
    ignore = tuple(Rect(*rect) for rect in raw.get("ignore", []))
    return Action(
        kind=kind,
        command=raw.get("cmd", ""),
        key=raw.get("key", ""),
        pattern=pattern,
        timeout=raw.get("timeout"),
        name=raw.get("name", ""),
        frames=raw.get("frames", 6),
        ignore=ignore,
        max_diff_fraction=raw.get("max_diff_fraction"),
    )


def load(path: Path) -> Journey:
    raw = json.loads(path.read_text())
    _only(raw, {"version", "display", "visual", "server_settings", "client_settings", "steps"}, "journey")
    if raw.get("version") != 1:
        raise JourneyError("journey: version must be 1")
    visual = raw["visual"]
    _only(visual, {"pixel_tolerance", "max_diff_fraction", "blur"}, "visual")
    steps: list[Step] = []
    seen: set[str] = set()
    for index, step in enumerate(raw["steps"]):
        where = f"steps[{index}]"
        _only(step, {"id", "title", "timeout", "requires", "actions", "skip_note", "always", "excludes"}, where)
        if step["id"] in seen:
            raise JourneyError(f"{where}: duplicate id {step['id']}")
        seen.add(step["id"])
        try:
            requires = tuple(Capability(c) for c in step.get("requires", []))
        except ValueError as err:
            raise JourneyError(f"{where}: {err}") from err
        try:
            excludes = tuple(Capability(c) for c in step.get("excludes", []))
        except ValueError as err:
            raise JourneyError(f"{where}: {err}") from err
        actions = tuple(_action(a, f"{where}.actions[{i}]") for i, a in enumerate(step["actions"]))
        steps.append(Step(step["id"], step["title"], float(step["timeout"]), requires, actions, step.get("skip_note", ""), step.get("always", False), excludes))
    return Journey(
        width=raw["display"]["width"],
        height=raw["display"]["height"],
        visual=VisualPolicy(visual["pixel_tolerance"], visual["max_diff_fraction"], visual["blur"]),
        server_settings=tuple(raw["server_settings"]),
        client_settings={key: tuple(value) for key, value in raw["client_settings"].items()},
        steps=tuple(steps),
    )
