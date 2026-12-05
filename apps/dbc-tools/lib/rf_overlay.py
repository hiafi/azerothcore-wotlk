"""
Keeps the Reforged overlay (build_patch_rf.py, patch-ZZ.mpq) fresh after one of our archives is deployed.

The overlay carries merged copies of files our patch-F/I/M/W/X also ship, so a new deploy of any of them leaves it
stale. Each of those build scripts calls refresh_after_deploy() right after copying its archive into the patch root.

- It runs only when lib/local_config.py sets RF_DEPLOY_ROOT (see local_config.py.example); otherwise nothing happens.
- It runs only when the deploy went to the live DEPLOY_ROOT. A deploy into any other root (a test root, a one-client
  try) must not rebuild the live overlay from that root's Data/, which may lack archives the overlay merges.
- It rebuilds from DEPLOY_ROOT/Data (what clients are served) into RF_DEPLOY_ROOT, in about a minute.
- A failed rebuild is loud: a boxed error on stderr and SystemExit(1) from the calling script. Its own archive is
  already deployed, but the old overlay still loads last for Reforged players and shadows the new files until the
  build is fixed and rerun.

Why a hook in the scripts and not a dbc-deploy skill step: the skill deploys generate.py's patch-Z, which shares no
file with Reforged, while build_patch_{f,i,m,w,x}.py are run by hand outside it. patch-Z and patch-Y are not hooked for
the same reason; add the one-line call there if they ever share a file with Reforged.
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]


def _config() -> tuple[Path | None, Path | None]:
    try:
        from lib import local_config
    except ImportError:
        return None, None
    live = getattr(local_config, "DEPLOY_ROOT", None)
    rf_root = getattr(local_config, "RF_DEPLOY_ROOT", None)
    return (Path(live) if live else None), (Path(rf_root) if rf_root else None)


def should_refresh(deploy_root: str | Path, live_root: Path | None, rf_root: Path | None) -> str | None:
    """None when the overlay should be rebuilt, else why not."""
    if rf_root is None:
        return "RF_DEPLOY_ROOT is not set in lib/local_config.py"
    if live_root is None or Path(deploy_root).resolve() != live_root.resolve():
        return f"{deploy_root} is not the live DEPLOY_ROOT ({live_root})"
    return None


def failure_banner(code: int) -> str:
    lines = [
        f"REFORGED OVERLAY REBUILD FAILED (exit {code})",
        "",
        "Your archive is deployed, but the old patch-ZZ.mpq still loads last for",
        "Reforged players and shadows the files it carries until it is rebuilt.",
        "Fix what build_patch_rf.py reported above, then rerun:",
        "  apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/build_patch_rf.py",
    ]
    width = max(len(line) for line in lines)
    bar = "#" * (width + 4)
    return "\n".join([bar, *(f"# {line.ljust(width)} #" for line in lines), bar])


def refresh_after_deploy(deploy_root: str | Path) -> bool:
    """Rebuild and deploy the overlay. Returns True when it ran, False when skipped; exits 1 when it failed."""
    live_root, rf_root = _config()
    reason = should_refresh(deploy_root, live_root, rf_root)
    if reason:
        if rf_root is not None:  # configured, so a skip is worth saying
            print(f"Reforged overlay NOT refreshed: {reason}")
        return False
    cmd = [sys.executable, str(TOOL_ROOT / "build_patch_rf.py"), "--ours-dir", str(live_root / "Data"),
           "--rf-dir", str(rf_root / "Data"), "--deploy-root", str(rf_root)]
    print(f"refreshing the Reforged overlay: {' '.join(cmd)}")
    result = subprocess.run(cmd, cwd=TOOL_ROOT)
    if result.returncode != 0:
        print(failure_banner(result.returncode), file=sys.stderr)
        raise SystemExit(1)
    return True
