"""Processes of a run. Everything waits on events: a line in a log, a file descriptor, the exit of a process."""

from __future__ import annotations

import asyncio
import contextlib
import os
import re
import signal
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import IO


class WaitTimeout(Exception):
    pass


class ProcessExited(Exception):
    pass


class Log:
    """The lines of one process, written to a file as they come. A wait scans from where the last match ended."""

    def __init__(self, name: str, path: Path) -> None:
        self.name = name
        self.lines: list[str] = []
        self.cursor = 0
        self.closed = False
        self._changed = asyncio.Condition()
        self._file: IO[str] = path.open("w", buffering=1)

    async def add(self, line: str) -> None:
        self._file.write(line + "\n")
        async with self._changed:
            self.lines.append(line)
            self._changed.notify_all()

    async def close(self) -> None:
        async with self._changed:
            self.closed = True
            self._changed.notify_all()
        self._file.close()

    def _scan(self, pattern: re.Pattern[str]) -> re.Match[str] | None:
        while self.cursor < len(self.lines):
            line = self.lines[self.cursor]
            self.cursor += 1
            if match := pattern.search(line):
                return match
        return None

    async def wait(self, pattern: re.Pattern[str], timeout: float) -> re.Match[str]:
        async def scan() -> re.Match[str]:
            async with self._changed:
                while True:
                    if match := self._scan(pattern):
                        return match
                    if self.closed:
                        raise ProcessExited(f"{self.name} ended before a line matched {pattern.pattern!r}")
                    await self._changed.wait()

        try:
            return await asyncio.wait_for(scan(), timeout)
        except TimeoutError as err:
            raise WaitTimeout(f"no line of {self.name} matched {pattern.pattern!r} within {timeout:g}s") from err


class Proc:
    def __init__(self, name: str, log_path: Path) -> None:
        self.name = name
        self.log = Log(name, log_path)
        self.process: asyncio.subprocess.Process | None = None
        self._pump: asyncio.Task[None] | None = None

    async def start(
        self,
        argv: Sequence[str],
        env: Mapping[str, str],
        cwd: Path | None = None,
        pass_fds: Sequence[int] = (),
    ) -> None:
        self.process = await asyncio.create_subprocess_exec(
            *argv,
            env=dict(env),
            cwd=cwd,
            stdin=asyncio.subprocess.DEVNULL,
            stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT,
            pass_fds=tuple(pass_fds),
            start_new_session=True,
        )
        self._pump = asyncio.create_task(self._read())

    async def _read(self) -> None:
        assert self.process is not None and self.process.stdout is not None
        async for raw in self.process.stdout:
            await self.log.add(raw.decode(errors="replace").rstrip("\n"))
        await self.process.wait()
        await self.log.close()

    async def wait_exit(self, timeout: float) -> int:
        assert self.process is not None
        try:
            return await asyncio.wait_for(self.process.wait(), timeout)
        except TimeoutError as err:
            raise WaitTimeout(f"{self.name} did not exit within {timeout:g}s") from err

    async def stop(self, sig: signal.Signals = signal.SIGTERM, grace: float = 10.0) -> int | None:
        if self.process is None:
            return None
        if self.process.returncode is None:
            with contextlib.suppress(ProcessLookupError):
                os.killpg(self.process.pid, sig)
            try:
                await asyncio.wait_for(self.process.wait(), grace)
            except TimeoutError:
                with contextlib.suppress(ProcessLookupError):
                    os.killpg(self.process.pid, signal.SIGKILL)
                await self.process.wait()
        if self._pump is not None:
            await self._pump
        return self.process.returncode


class Fifo:
    """The console of a game process: the process creates the fifo and says so in its log."""

    def __init__(self, path: Path) -> None:
        self.path = path

    def send(self, command: str) -> None:
        fd = os.open(self.path, os.O_RDWR | os.O_NONBLOCK)
        try:
            os.write(fd, (command + "\n").encode())
        finally:
            os.close(fd)


async def start_display(width: int, height: int, log_path: Path, env: Mapping[str, str]) -> tuple[Proc, str]:
    """Xvfb tells the number of its display on a pipe when it is ready."""
    read_fd, write_fd = os.pipe()
    proc = Proc("xvfb", log_path)
    try:
        await proc.start(
            ["Xvfb", "-displayfd", str(write_fd), "-screen", "0", f"{width}x{height}x24", "-nolisten", "tcp", "-noreset"],
            env,
            pass_fds=[write_fd],
        )
    finally:
        os.close(write_fd)
    loop = asyncio.get_running_loop()
    reader = asyncio.StreamReader()
    transport, _ = await loop.connect_read_pipe(lambda: asyncio.StreamReaderProtocol(reader), os.fdopen(read_fd, "rb", buffering=0))
    try:
        line = await asyncio.wait_for(reader.readline(), 30)
    except TimeoutError as err:
        await proc.stop()
        raise WaitTimeout("Xvfb did not report a display within 30s") from err
    finally:
        transport.close()
    if not line.strip():
        await proc.stop()
        raise ProcessExited("Xvfb ended without a display")
    return proc, f":{line.decode().strip()}"
