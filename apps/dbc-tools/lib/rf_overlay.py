"""
Keeps the Reforged overlay (build_patch_rf.py, patch-ZZ.mpq) fresh after one of our archives is deployed.

The overlay carries merged copies of files our patch-F/I/M/W/X also ship, so a new deploy of any of them leaves it
stale. Each of those build scripts calls refresh_after_deploy() right after copying its archive into the patch root.
It rebuilds the overlay from the patch root's Data/ (what clients actually get) into the Reforged root, but only when
lib/local_config.py sets RF_DEPLOY_ROOT (see local_config.py.example); without it, nothing happens. A failed rebuild
is reported and does not fail the caller: its own archive is already deployed.

Why a hook in the scripts and not a dbc-deploy skill step: the skill deploys generate.py's patch-Z, which shares no
file with Reforged, while build_patch_{f,i,m,w,x}.py are run by hand outside it. A rebuild takes about 20 s.
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]


def rf_deploy_root() -> Path | None:
    try:
        from lib.local_config import RF_DEPLOY_ROOT
    except ImportError:
        return None
    return Path(RF_DEPLOY_ROOT) if RF_DEPLOY_ROOT else None


def refresh_after_deploy(deploy_root: str | Path) -> bool:
    """Rebuild and deploy the overlay against `deploy_root`/Data. Returns True when it ran and succeeded."""
    rf_root = rf_deploy_root()
    if rf_root is None:
        return False
    cmd = [sys.executable, str(TOOL_ROOT / "build_patch_rf.py"), "--ours-dir", str(Path(deploy_root) / "Data"),
           "--rf-dir", str(rf_root / "Data"), "--deploy-root", str(rf_root)]
    print(f"refreshing the Reforged overlay: {' '.join(cmd)}")
    result = subprocess.run(cmd, cwd=TOOL_ROOT)
    if result.returncode != 0:
        print(f"WARNING: the Reforged overlay rebuild failed (exit {result.returncode}); it is now stale. Rerun "
              f"build_patch_rf.py by hand.")
        return False
    return True
