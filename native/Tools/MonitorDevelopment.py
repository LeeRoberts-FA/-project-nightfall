#!/usr/bin/env python3
"""Read-only development evidence for an authenticated Nightfall SSH session."""

import argparse
from collections import deque
from dataclasses import dataclass
import heapq
from pathlib import Path
import os
import re
import shutil
import stat
import subprocess
import time
import unicodedata

LXRION = Path("/var/lib/lxrion")
PROJECT = LXRION / "projects/nightfall"
EVIDENCE = LXRION / "models/development/nightfall"
ARTIFACTS = EVIDENCE / "artifacts"
VERIFICATION = EVIDENCE / "verification"
HISTORY = (
    LXRION / "nightfall-animation-fix.log",
    LXRION / "nightfall-recovery-sprint.log",
)
PROC = Path("/proc")
CLOCK_TICKS = os.sysconf("SC_CLK_TCK")
PAGE_SIZE = os.sysconf("SC_PAGE_SIZE")
MIB = 1024 * 1024
EXCERPT_BYTES = 2048
MAX_ENTRIES = 300
SAFE_NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,159}\Z")
SAFE_MODEL = re.compile(rb"[a-zA-Z0-9_.:/-]{1,120}\Z")
SENSITIVE = re.compile(
    r"(?i)\b(authorization|bearer|cookie|credentials?|pass(?:word|phrase)|"
    r"secret|(?:api|access|private)[-_ ]?key|(?:access|refresh)[-_ ]?token)\b"
    r"|-----BEGIN|(?:gh[pousr]_|github_pat_|sk-)[A-Za-z0-9_-]{8,}"
)
DIAGNOSTIC = re.compile(r"(?i)\b(?:error|failed|failure|missing|blocked|traceback)\b")


def display(value: str, width: int = 180) -> str:
    """Keep evidence inert when printed on a terminal."""
    if SENSITIVE.search(value):
        return "[sensitive-looking line omitted]"
    return "".join(
        char if not unicodedata.category(char).startswith("C") else " "
        for char in value
    )[:width]


def latest_files(folder: Path, extensions: set[str], count: int):
    """List recent regular files while bounding scan work and retained entries."""
    if folder.is_symlink():
        return []
    try:
        with os.scandir(folder) as entries:
            newest = []
            for index, entry in enumerate(entries):
                if index >= MAX_ENTRIES:
                    break
                if not SAFE_NAME.fullmatch(entry.name):
                    continue
                path = folder / entry.name
                if path.suffix not in extensions:
                    continue
                try:
                    info = entry.stat(follow_symlinks=False)
                except OSError:
                    continue
                if stat.S_ISREG(info.st_mode):
                    newest.append((info.st_mtime_ns, path))
            return [path for _, path in heapq.nlargest(count, newest)]
    except OSError:
        return []


def excerpt(path: Path, diagnostic_only: bool = False) -> tuple[int, list[str]] | None:
    """Read a small tail. O_NOFOLLOW and O_NONBLOCK protect against swaps."""
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
        with os.fdopen(fd, "rb") as reader:
            info = os.fstat(reader.fileno())
            if not stat.S_ISREG(info.st_mode):
                return None
            if info.st_size > EXCERPT_BYTES:
                reader.seek(info.st_size - EXCERPT_BYTES)
            lines = reader.read(EXCERPT_BYTES).decode("utf-8", "replace").splitlines()
    except OSError:
        return None
    if info.st_size > EXCERPT_BYTES:
        lines = lines[1:]
    if diagnostic_only:
        lines = [line for line in lines if DIAGNOSTIC.search(line)]
    return info.st_size, [display(line) for line in lines[-6:]]


@dataclass(frozen=True)
class Process:
    pid: int
    start_ticks: int
    cpu_ticks: int
    rss_pages: int
    state: str
    role: str
    model: str = ""
    artifact: str = ""
    stderr_attached: bool = False


def bounded_read(path: Path, size: int) -> bytes:
    with path.open("rb") as reader:
        return reader.read(size)


def ollama_process(directory: Path, artifacts: Path = ARTIFACTS) -> Process | None:
    """Link a worker to an assignment only through its actual stdout file."""
    try:
        if bounded_read(directory / "comm", 32).strip() != b"ollama":
            return None
        args = bounded_read(directory / "cmdline", 1024).split(b"\0", 3)
        if len(args) < 2:
            return None
        model = artifact = ""
        stderr_attached = False
        match args[1]:
            case b"run":
                if len(args) < 3 or not SAFE_MODEL.fullmatch(args[2]):
                    return None
                output = (directory / "fd/1").readlink()
                if (
                    output.parent != artifacts
                    or output.suffix not in {".md", ".txt"}
                    or not SAFE_NAME.fullmatch(output.name)
                ):
                    return None
                role, model, artifact = "proposal worker", args[2].decode(), output.name
                try:
                    stderr_attached = (directory / "fd/2").readlink().parent == Path("/dev/pts")
                except OSError:
                    pass
            case b"runner":
                role = "shared model runner"
            case b"serve":
                role = "shared model service"
            case _:
                return None
        fields = bounded_read(directory / "stat", 4096).rsplit(b") ", 1)[1].split()
        return Process(
            int(directory.name), int(fields[19]), int(fields[11]) + int(fields[12]),
            int(fields[21]), fields[0].decode(), role, model, artifact, stderr_attached,
        )
    except (OSError, IndexError, ValueError):
        return None


def git_lines(*arguments: str) -> list[str]:
    try:
        result = subprocess.run(
            ["git", "--no-optional-locks", "-C", str(PROJECT), *arguments],
            capture_output=True, text=True, errors="replace", timeout=2, check=True,
        )
        return [display(line) for line in result.stdout.splitlines() if line]
    except (OSError, subprocess.SubprocessError):
        return ["git read unavailable"]


def print_file(path: Path, diagnostic_only: bool = False) -> None:
    record = excerpt(path, diagnostic_only)
    if record is None:
        print(f"  {display(path.name)} [unavailable]")
        return
    byte_count, lines = record
    print(f"  {display(path.name)} ({byte_count:,} bytes)")
    if not byte_count:
        print("    No output written yet")
    elif not lines and diagnostic_only:
        print("    No diagnostic lines in the bounded tail")
    for line in lines:
        print(f"    {line}")


def print_snapshot(
    previous: dict[tuple[int, int], tuple[float, int]],
) -> dict[tuple[int, int], tuple[float, int]]:
    print(time.strftime("Nightfall development • %Y-%m-%d %H:%M:%S %Z"))
    print("Workers")
    current = {}
    linked = False
    observed = time.monotonic()
    for directory in PROC.glob("[0-9]*"):
        process = ollama_process(directory)
        if process is None:
            continue
        key = process.pid, process.start_ticks
        current[key] = observed, process.cpu_ticks
        cpu = f"{process.cpu_ticks / CLOCK_TICKS:.1f}s total CPU"
        if key in previous:
            last_time, last_ticks = previous[key]
            elapsed = observed - last_time
            if elapsed > 0:
                cpu += f", {(process.cpu_ticks - last_ticks) / CLOCK_TICKS / elapsed:.1%} since sample"
        print(
            f"  pid {process.pid}: {process.role} state={process.state} "
            f"RSS={max(0, process.rss_pages) * PAGE_SIZE / MIB:,.0f} MiB, {cpu}"
        )
        if process.artifact:
            linked = True
            print(f"    Model {process.model} • assignment output {process.artifact}")
            if process.stderr_attached:
                print("    Worker stderr stays in its originating SSH terminal")
    if not linked:
        print("  No running Ollama client is linked to a Nightfall proposal file")
    print("  Core worker assignments are shown only when an explicit receipt exists")
    request = VERIFICATION / "nightfall-30-controller-review.txt"
    if request.is_file() and not request.is_symlink():
        print_file(request)

    print("Worker outputs (latest scoped excerpts)")
    outputs = latest_files(ARTIFACTS, {".md", ".txt"}, 3)
    if not outputs:
        print("  No readable proposal artifacts")
    for path in outputs:
        print_file(path)

    print("Regression and integration evidence")
    primary = VERIFICATION / "nightfall-30-validation.log"
    if primary.is_file() and not primary.is_symlink():
        print_file(primary)
    receipts = [path for path in latest_files(VERIFICATION, {".txt", ".log"}, 4)
                if path != primary][:3]
    if not receipts:
        print("  No readable regression receipts")
    for path in receipts:
        print_file(path)

    print("Development commits")
    for line in git_lines("log", "-1", "--format=canonical %h %s", "HEAD"):
        print(f"  {line}")
    for line in git_lines(
        "for-each-ref", "--count=8", "--sort=-committerdate",
        "--format=%(refname:short) %(objectname:short) %(subject)",
        "refs/heads/feature/nightfall-*",
    ):
        print(f"  {line}")

    print("Historical diagnostics (bounded tails)")
    for path in HISTORY:
        print_file(path, diagnostic_only=True)

    try:
        load = " ".join(f"{value:.2f}" for value in os.getloadavg())
        free = shutil.disk_usage(EVIDENCE).free / 1024**3
        print(f"Host load (1/5/15 min) {load} • model partition free {free:.1f} GiB")
    except OSError:
        print("Host load or model partition free space unavailable")
    return current


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--follow", action="store_true", help="refresh until interrupted")
    parser.add_argument("--interval", type=int, default=5, choices=range(2, 31),
                        metavar="SECONDS", help="refresh interval, 2–30 seconds")
    parser.add_argument("--samples", type=int, default=0, metavar="COUNT",
                        help="stop after COUNT samples in follow mode (maximum 1200)")
    options = parser.parse_args()
    if not 0 <= options.samples <= 1200 or (options.samples and not options.follow):
        parser.error("--samples requires --follow and must be between 1 and 1200")
    previous = {}
    count = 0
    try:
        while True:
            if count:
                print()
            previous = print_snapshot(previous)
            count += 1
            if not options.follow or count == options.samples:
                break
            # A disconnected reader exits on its next write.
            print(flush=True)
            time.sleep(options.interval)
    except KeyboardInterrupt:
        return


if __name__ == "__main__":
    main()
