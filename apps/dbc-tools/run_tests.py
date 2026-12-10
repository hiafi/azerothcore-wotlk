#!/usr/bin/env python3
"""
Runs the dbc-tools pytest suite as batches of test files in fresh pytest processes, a few at a time under a memory
budget. Use it for the whole suite; one file or `-k` stays plain pytest.

Why not `pytest -n`: a pytest process keeps every replay cache and loader result it touches, so one process grows to
about 11 GB over the whole suite (measured 2026-12-09), and each xdist worker grows the same way: `-n 6` took the
host's free memory from 20 GB to 5 GB within the first fifth of the run (the 2026-12-02 RAM hangs,
mem:host-memory-crashes-1202). A batch process lives for a few files only, so its memory stays small, and the runner
starts a batch only while MemAvailable stays above RESERVE_GB + PROC_GB (a batch of 8 files peaked at 3 GB). Should
memory still fall under FLOOR_GB, it stops the newest batch and runs it again later. Whole suite: 82 min in one
process, 32 min here with 4 batches at a time (2026-12-09).

usage: .venv/bin/python run_tests.py [-j N] [--batch K] [files...] [-- pytest args...]
  files      test files (default: lib/test_*.py and test_generate.py)
  -j N       batch processes at once (default: (MemAvailable - RESERVE_GB) / PROC_GB, capped at 6 and the CPU count)
  --batch K  test files per batch (default 8)
Environment: DBC_TESTS_PROC_GB (4), DBC_TESTS_RESERVE_GB (6), DBC_TESTS_FLOOR_GB (2).
Output: one line per batch in batch order, the full pytest output of every failing batch, then a total line.
Exit: 0 every batch passed, 1 any test failed or errored, 2 usage error.
"""

from __future__ import annotations

import argparse
import os
import re
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROC_GB = float(os.environ.get("DBC_TESTS_PROC_GB", "4"))
RESERVE_GB = float(os.environ.get("DBC_TESTS_RESERVE_GB", "6"))
FLOOR_GB = float(os.environ.get("DBC_TESTS_FLOOR_GB", "2"))
MAX_JOBS = 6


def mem_available_gb() -> float:
    with open("/proc/meminfo", encoding="ascii") as meminfo:
        for line in meminfo:
            if line.startswith("MemAvailable:"):
                return int(line.split()[1]) / 1048576
    return 0.0


def parse_args(argv: list[str]) -> tuple[argparse.Namespace, list[str]]:
    extra: list[str] = []
    if "--" in argv:
        cut = argv.index("--")
        argv, extra = argv[:cut], argv[cut + 1:]
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("-j", type=int, default=0)
    parser.add_argument("--batch", type=int, default=8)
    parser.add_argument("files", nargs="*")
    args = parser.parse_args(argv)
    if args.j < 0 or args.batch < 1:
        parser.error("-j and --batch must be positive")
    return args, extra


COUNT_RE = re.compile(r"(\d+) (passed|failed|errors?|skipped|xfailed|xpassed|deselected)")


def summary_counts(output: str) -> dict[str, int]:
    """The counts of pytest's last summary line ("12 passed, 1 failed in 3.2s")."""
    counts: dict[str, int] = {}
    for line in reversed(output.splitlines()):
        found = COUNT_RE.findall(line)
        if found and " in " in line:
            for number, kind in found:
                counts["error" if kind.startswith("error") else kind] = int(number)
            break
    return counts


def main(argv: list[str]) -> int:
    args, extra = parse_args(argv)
    os.chdir(HERE)
    if args.files:
        files = args.files
    else:
        files = sorted(str(p.relative_to(HERE)) for p in (HERE / "lib").glob("test_*.py"))
        files.append("test_generate.py")
    batches = [files[i:i + args.batch] for i in range(0, len(files), args.batch)]
    jobs = args.j
    if not jobs:
        jobs = int((mem_available_gb() - RESERVE_GB) // PROC_GB)
        jobs = min(jobs, MAX_JOBS, os.cpu_count() or 1)
    jobs = max(1, jobs)

    tmp = Path(tempfile.mkdtemp(prefix="dbc-tests-"))
    pending = list(range(len(batches)))
    running: dict[int, tuple[subprocess.Popen, float]] = {}
    results: dict[int, tuple[int, str]] = {}
    started = time.time()
    retries = 0

    def launch(index: int) -> None:
        log = (tmp / f"batch{index}.log").open("w")
        cmd = [sys.executable, "-m", "pytest", "-q", "-p", "no:xdist", "-p", "no:cacheprovider", *extra,
               *batches[index]]
        proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        log.close()
        running[index] = (proc, time.time())

    try:
        while pending or running:
            for index, (proc, _) in list(running.items()):
                if proc.poll() is not None:
                    results[index] = (proc.returncode, (tmp / f"batch{index}.log").read_text(errors="replace"))
                    del running[index]
            avail = mem_available_gb()
            if avail < FLOOR_GB and len(running) > 1:
                # Out of headroom: stop the newest batch and queue it again.
                newest = max(running, key=lambda i: running[i][1])
                os.killpg(running[newest][0].pid, signal.SIGTERM)
                running[newest][0].wait()
                del running[newest]
                pending.insert(0, newest)
                retries += 1
                print(f"run_tests: only {avail:.1f} GB available, batch {newest + 1} stopped and queued again",
                      flush=True)
            elif pending and len(running) < jobs and (not running or avail >= RESERVE_GB + PROC_GB):
                launch(pending.pop(0))
                continue
            time.sleep(1)
    except KeyboardInterrupt:
        for proc, _ in running.values():
            os.killpg(proc.pid, signal.SIGTERM)
        raise

    totals: dict[str, int] = {}
    failed_batches = []
    for index, batch in enumerate(batches):
        code, output = results[index]
        counts = summary_counts(output)
        for kind, number in counts.items():
            totals[kind] = totals.get(kind, 0) + number
        status = "ok" if code in (0, 5) else f"FAILED (exit {code})"
        shown = ", ".join(f"{n} {k}" for k, n in counts.items()) or "no summary"
        print(f"== batch {index + 1}/{len(batches)} {batch[0]} .. {batch[-1]}: {shown}: {status}")
        if code not in (0, 5):
            failed_batches.append((index, output))
    for index, output in failed_batches:
        print(f"\n==== batch {index + 1} output ====\n{output}")
    shown = ", ".join(f"{n} {k}" for k, n in sorted(totals.items()))
    print(f"run_tests: {shown}; {len(failed_batches)} of {len(batches)} batches failed; jobs={jobs}, "
          f"{len(files)} files, {retries} batch restarts, {time.time() - started:.0f} s")
    for path in tmp.iterdir():
        path.unlink()
    tmp.rmdir()
    return 1 if failed_batches else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
