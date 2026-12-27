"""Plays the journey: processes, steps, checkpoints, results."""

from __future__ import annotations

import asyncio
import os
import re
import shutil
import signal
import time
from dataclasses import dataclass, field
from pathlib import Path

from . import visual
from .model import (
    NEEDS_REASON,
    Action,
    ActionKind,
    Capability,
    ClientKind,
    Journey,
    Reason,
    ServerKind,
    Status,
    Step,
    StepResult,
)
from .proc import Fifo, Proc, ProcessExited, WaitTimeout, start_display

SHOT_SAVED = re.compile(r"Saved screenshot to '(?P<path>[^']+)'")
FIFO_OPEN = re.compile(r"Opened fifo")
SERVER_PORT = 8303


@dataclass(frozen=True)
class Layout:
    """Where the pieces are: the image installs them under one root."""

    root: Path
    out: Path
    baselines: Path

    def client_dir(self, kind: ClientKind) -> Path:
        return self.root / ("kog-client" if kind is ClientKind.KOG else "ddnet")

    def server_dir(self, kind: ServerKind) -> Path:
        return self.root / ("kog-server" if kind is ServerKind.KOG else "ddnet")


@dataclass(frozen=True)
class Checkpoint:
    name: str
    passed: bool
    detail: str
    baseline_written: bool = False

    def as_json(self) -> dict[str, object]:
        return {"name": self.name, "passed": self.passed, "detail": self.detail, "baseline_written": self.baseline_written}


class StepFailed(Exception):
    def __init__(self, reason: Reason, detail: str) -> None:
        super().__init__(detail)
        self.reason = reason
        self.detail = detail


def _executable(directory: Path, name: str | None = None) -> Path:
    if name is not None:
        return directory / name
    found = sorted(p for p in directory.iterdir() if p.is_file() and not p.suffix and os.access(p, os.X_OK))
    if len(found) != 1:
        raise FileNotFoundError(f"expected one executable in {directory}, found {[p.name for p in found]}")
    return found[0]


def capabilities(client: ClientKind, server: ServerKind) -> frozenset[Capability]:
    caps: set[Capability] = set()
    if client is ClientKind.KOG:
        caps |= {Capability.KOG_CLIENT, Capability.JOURNEY_COMMANDS}
    if server is ServerKind.KOG:
        caps.add(Capability.KOG_SERVER)
    return frozenset(caps)


@dataclass
class Run:
    journey: Journey
    layout: Layout
    client_kind: ClientKind
    server_kind: ServerKind
    update_baselines: bool
    extra_settings: tuple[str, ...] = ()
    caps: frozenset[Capability] = field(init=False)
    results: list[StepResult] = field(default_factory=list)
    checkpoints: list[Checkpoint] = field(default_factory=list)

    def __post_init__(self) -> None:
        self.caps = capabilities(self.client_kind, self.server_kind)
        self.out = self.layout.out
        for sub in ("logs", "shots", "diffs"):
            (self.out / sub).mkdir(parents=True, exist_ok=True)
        self.work = Path(os.environ.get("TMPDIR", "/tmp")) / f"journey-{os.getpid()}"
        self.work.mkdir(parents=True, exist_ok=True)
        self.env = {
            "PATH": os.environ.get("PATH", "/usr/bin:/bin"),
            "HOME": str(self.work / "home"),
            "XDG_DATA_HOME": str(self.work / "home" / ".local" / "share"),
            "LANG": "C.UTF-8",
            "LIBGL_ALWAYS_SOFTWARE": "1",
            "SDL_AUDIODRIVER": "dummy",
        }
        (self.work / "home").mkdir(exist_ok=True)
        self.xvfb: Proc | None = None
        self.recorder: Proc | None = None
        self.server: Proc | None = None
        self.client: Proc | None = None
        self.server_fifo = Fifo(self.work / "server.fifo")
        self.client_fifo = Fifo(self.work / "client.fifo")
        self.display = ""
        self.t0 = time.monotonic()
        self.failure_frame_taken = False

    # processes

    async def _display_and_video(self) -> None:
        j = self.journey
        self.xvfb, self.display = await start_display(j.width, j.height, self.out / "logs" / "xvfb.log", self.env)
        self.env["DISPLAY"] = self.display
        self.recorder = Proc("ffmpeg", self.out / "logs" / "ffmpeg.log")
        await self.recorder.start(
            [
                "ffmpeg", "-nostdin", "-y", "-loglevel", "warning", "-f", "x11grab", "-framerate", "15",
                "-video_size", f"{j.width}x{j.height}", "-i", self.display, "-c:v", "libx264", "-preset", "ultrafast",
                "-crf", "30", "-pix_fmt", "yuv420p", str(self.out / "video.mp4"),
            ],
            self.env,
        )  # fmt: skip

    async def _grab_last_frame(self) -> None:
        if self.failure_frame_taken or not self.display:
            return
        self.failure_frame_taken = True
        grab = Proc("ffmpeg-last", self.out / "logs" / "ffmpeg-last.log")
        await grab.start(
            [
                "ffmpeg", "-nostdin", "-y", "-loglevel", "error", "-f", "x11grab", "-video_size",
                f"{self.journey.width}x{self.journey.height}", "-i", self.display, "-frames:v", "1", str(self.out / "last_frame.png"),
            ],
            self.env,
        )  # fmt: skip
        await grab.wait_exit(30)
        await grab.stop()

    async def _start_server(self) -> None:
        directory = self.layout.server_dir(self.server_kind)
        env = dict(self.env)
        if self.server_kind is ServerKind.KOG:
            env["LD_LIBRARY_PATH"] = str(directory / "lib")
        self.server = Proc("server", self.out / "logs" / "server.log")
        await self.server.start(
            [str(_executable(directory, "DDNet-Server")), *self.journey.server_settings, f"sv_port {SERVER_PORT}", f"sv_input_fifo {self.server_fifo.path}"],
            env,
            cwd=directory,
        )
        await self.server.log.wait(FIFO_OPEN, 60)

    async def _start_client(self) -> None:
        directory = self.layout.client_dir(self.client_kind)
        j = self.journey
        settings = [
            *j.client_settings.get("all", ()),
            *j.client_settings.get(self.client_kind.value, ()),
            f"gfx_screen_width {j.width}",
            f"gfx_screen_height {j.height}",
            f"cl_input_fifo {self.client_fifo.path}",
            *self.extra_settings,
        ]
        self.client = Proc("client", self.out / "logs" / "client.log")
        await self.client.start([str(_executable(directory, "DDNet" if self.client_kind is ClientKind.DDNET else None)), *settings], self.env, cwd=directory)
        await self.client.log.wait(FIFO_OPEN, 120)
        await self._pointer(j.width // 2, j.height // 2)

    # actions

    def _need(self, proc: Proc | None, what: str) -> Proc:
        if proc is None:
            raise StepFailed(Reason.PROCESS_EXITED, f"{what} is not running")
        return proc

    async def _checkpoint(self, action: Action, budget: float) -> None:
        client = self._need(self.client, "client")
        if Capability.JOURNEY_COMMANDS in self.caps:
            self.client_fifo.send(f"journey_shot {action.name} {action.frames}")
        else:
            self.client_fifo.send("screenshot")
        match = await client.log.wait(SHOT_SAVED, budget)
        saved = Path(match["path"])
        if not saved.is_file():
            raise StepFailed(Reason.NO_SCREENSHOT, f"{action.name}: the client logged {saved.name} but the file is missing")
        shot = self.out / "shots" / f"{action.name}.png"
        shutil.copyfile(saved, shot)
        baseline = self.layout.baselines / self.client_kind.value / f"{action.name}.png"
        if self.update_baselines:
            visual.adopt(shot, baseline)
            self.checkpoints.append(Checkpoint(action.name, True, "baseline written", True))
            return
        if not baseline.is_file():
            self.checkpoints.append(Checkpoint(action.name, False, "no baseline"))
            raise StepFailed(Reason.NO_BASELINE, f"{action.name}: no baseline at {baseline}")
        verdict = visual.compare(shot, baseline, self.out / "diffs" / f"{action.name}.png", self.journey.visual, action.ignore, action.max_diff_fraction)
        self.checkpoints.append(Checkpoint(action.name, verdict.passed, verdict.describe()))
        if not verdict.passed:
            assert verdict.reason is not None
            raise StepFailed(verdict.reason, f"{action.name}: {verdict.describe()}")

    async def _pointer(self, x: int, y: int) -> None:
        """Without a window manager the window under the pointer gets the keys."""
        await self._xdotool("mousemove", str(x), str(y))

    async def _xdotool(self, *args: str) -> None:
        tool = Proc("xdotool", self.out / "logs" / "xdotool.log")
        await tool.start(["xdotool", *args], self.env)
        code = await tool.wait_exit(10)
        await tool.stop()
        if code != 0:
            raise StepFailed(Reason.PROCESS_EXITED, f"xdotool {' '.join(args)} exited with {code}")

    async def _key(self, verb: str, key: str) -> None:
        """A key through the X server, as a player's keyboard would: the client sees a real key event."""
        await self._xdotool(verb, key)

    async def _action(self, action: Action, budget: float) -> None:
        timeout = action.timeout if action.timeout is not None else budget
        match action.kind:
            case ActionKind.START_SERVER:
                await self._start_server()
            case ActionKind.START_CLIENT:
                await self._start_client()
            case ActionKind.SERVER_CMD:
                self._need(self.server, "server")
                self.server_fifo.send(action.command)
            case ActionKind.CLIENT_CMD:
                self._need(self.client, "client")
                self.client_fifo.send(action.command)
            case ActionKind.KEY_DOWN:
                await self._key("keydown", action.key)
            case ActionKind.KEY_UP:
                await self._key("keyup", action.key)
            case ActionKind.WAIT_SERVER:
                assert action.pattern is not None
                await self._need(self.server, "server").log.wait(action.pattern, timeout)
            case ActionKind.WAIT_CLIENT:
                assert action.pattern is not None
                await self._need(self.client, "client").log.wait(action.pattern, timeout)
            case ActionKind.CHECKPOINT:
                await self._checkpoint(action, timeout)
            case ActionKind.STOP_CLIENT:
                if self.client is not None:
                    self.client_fifo.send("quit")
                    await self.client.wait_exit(timeout)
                    await self.client.stop()
            case ActionKind.STOP_SERVER:
                if self.server is not None:
                    await self.server.stop(signal.SIGTERM)

    # steps

    def _skip(self, step: Step, earlier_failed: bool) -> StepResult | None:
        if earlier_failed and not step.always:
            return StepResult(step.id, Status.SKIPPED, Reason.EARLIER_STEP_FAILED)
        for cap in step.requires:
            if cap not in self.caps:
                return StepResult(step.id, Status.SKIPPED, NEEDS_REASON[cap], step.skip_note)
        if any(cap in self.caps for cap in step.excludes):
            return StepResult(step.id, Status.SKIPPED, Reason.NOT_APPLICABLE, step.skip_note)
        return None

    async def _run_step(self, step: Step) -> StepResult:
        started = time.monotonic() - self.t0
        before = len(self.checkpoints)

        async def body() -> None:
            deadline = time.monotonic() + step.timeout
            for action in step.actions:
                await self._action(action, max(deadline - time.monotonic(), 0.1))

        reason: Reason | None = None
        detail = ""
        try:
            await asyncio.wait_for(body(), step.timeout)
        except StepFailed as err:
            reason, detail = err.reason, err.detail
        except (WaitTimeout, TimeoutError) as err:
            reason, detail = Reason.TIMEOUT, str(err) or f"step took longer than {step.timeout:g}s"
        except (ProcessExited, OSError) as err:
            reason, detail = Reason.PROCESS_EXITED, str(err)
        names = tuple(c.name for c in self.checkpoints[before:])
        seconds = time.monotonic() - self.t0 - started
        if reason is not None:
            await self._grab_last_frame()
            return StepResult(step.id, Status.FAILED, reason, detail, started, seconds, names)
        return StepResult(step.id, Status.PASSED, None, "", started, seconds, names)

    async def play(self) -> list[StepResult]:
        try:
            await self._display_and_video()
            failed = False
            for step in self.journey.steps:
                skipped = self._skip(step, failed)
                if skipped is not None:
                    self.results.append(skipped)
                    continue
                result = await self._run_step(step)
                self.results.append(result)
                failed = failed or result.status is Status.FAILED
        finally:
            await self._shutdown()
        return self.results

    async def _shutdown(self) -> None:
        for proc in (self.client, self.server):
            if proc is not None:
                await proc.stop()
        if self.recorder is not None:
            await self.recorder.stop(signal.SIGINT)
        if self.xvfb is not None:
            await self.xvfb.stop()
        shutil.rmtree(self.work, ignore_errors=True)
