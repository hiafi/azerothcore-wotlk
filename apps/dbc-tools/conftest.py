"""
pytest-xdist sizing for the dbc-tools suite: `pytest -n auto` starts as many workers as free memory allows, not one per
CPU. Each worker keeps every replay cache and loader result it touches and grows to about WORKER_GB over a full run
(a single process reached about 11 GB, measured 2026-12-09), so 16 workers on the 16-thread host would exhaust its RAM
(the 2026-12-02 host hangs, mem:host-memory-crashes-1202). For the whole suite use run_tests.py, which runs batches of
files in fresh processes and so stays small; `-n` suits a handful of heavy files.
Workers = (MemAvailable - RESERVE_GB) / WORKER_GB, capped at MAX_WORKERS and the CPU count, at least 1. Override with
an explicit `-n N` or the DBC_TESTS_WORKER_GB / DBC_TESTS_RESERVE_GB / DBC_TESTS_MAX_WORKERS environment variables.
"""

from __future__ import annotations

import os

import pytest

WORKER_GB = float(os.environ.get("DBC_TESTS_WORKER_GB", "8"))
RESERVE_GB = float(os.environ.get("DBC_TESTS_RESERVE_GB", "6"))
MAX_WORKERS = int(os.environ.get("DBC_TESTS_MAX_WORKERS", "4"))


def _mem_available_gb() -> float:
    try:
        with open("/proc/meminfo", encoding="ascii") as meminfo:
            for line in meminfo:
                if line.startswith("MemAvailable:"):
                    return int(line.split()[1]) / 1048576
    except OSError:
        pass
    return 0.0


@pytest.hookimpl(optionalhook=True)   # optional: `-p no:xdist` runs (run_tests.py) have no such hook
def pytest_xdist_auto_num_workers(config):  # noqa: ARG001 - the hook's signature
    by_memory = int((_mem_available_gb() - RESERVE_GB) // WORKER_GB)
    return max(1, min(by_memory, MAX_WORKERS, os.cpu_count() or 1))
