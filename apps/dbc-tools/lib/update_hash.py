"""The DBUpdater hash test, shared by check_pending.py and trial_import.py.

`UpdateFetcher::Update` hashes every SQL file it finds (`ByteArrayToHexStr(SHA1::GetDigestOf(ReadSQLUpdate(file)))`:
the sha1 of the file's bytes, upper-case hex) and compares it with the `updates.hash` row of the same bare file name.
A file whose name is applied but whose hash differs is RE-APPLIED WHOLE ("Reapplying update ... (it changed)"), which a
check that only judges names ("is this file in `updates`") never sees. 2026-12-09: `rev_crafting_c7_retire.sql` was
applied live with one hash and regenerated with another; the deploy had to cover it by hand.

Only what db-import reaches is tested: the pending (and custom) files under `data/sql/`, which the db-import container
mounts. A module's own SQL (`modules/*/data/sql`) is not mounted there, so it is never re-applied by db-import and is
left out (`is_module_file`). An applied row with an empty hash is DBUpdater's "rehash" case (it fills the hash, it does
not re-run the file), so it is not a change either.

No DB code of its own: the reads go through `drop_guard.run_sql` (the same `$DBC_TOOLS_MYSQL` / `LIVE_DB_MYSQL` client
command the other tools use). Read-only SELECTs; the command line is never printed.
"""

from __future__ import annotations

import hashlib
import os
from dataclasses import dataclass
from pathlib import Path

from . import drop_guard, trainer_state

REPO_ROOT = trainer_state.REPO_ROOT
UPDATES_DIR = REPO_ROOT / "data" / "sql" / "updates"
CUSTOM_DIR = REPO_ROOT / "data" / "sql" / "custom"

# DB label -> (pending dir, custom dir, env var naming the database, default database name)
DATABASES = {
    "world": (UPDATES_DIR / "pending_db_world", CUSTOM_DIR / "db_world", "DBC_TOOLS_WORLD_DB", "acore_world"),
    "characters": (UPDATES_DIR / "pending_db_characters", CUSTOM_DIR / "db_characters",
                   "DBC_TOOLS_CHARACTERS_DB", "acore_characters"),
    "auth": (UPDATES_DIR / "pending_db_auth", CUSTOM_DIR / "db_auth", "DBC_TOOLS_AUTH_DB", "acore_auth"),
}


@dataclass(frozen=True)
class HashChange:
    db: str
    path: Path
    live_hash: str
    file_hash: str

    def line(self) -> str:
        """The one-line report shared by the tools."""
        return (f"RE-APPLY (hash changed): {self.db}: {self.path.name} (live {self.live_hash[:7]} -> "
                f"file {self.file_hash[:7]}): DBUpdater re-runs it whole at import")


def file_hash(path: Path) -> str:
    """DBUpdater's hash of one update file: sha1 of the bytes, upper-case hex."""
    return hashlib.sha1(Path(path).read_bytes()).hexdigest().upper()


def is_module_file(path: Path) -> bool:
    """A file under `modules/`: db-import mounts only ./data, so it never re-applies one."""
    return trainer_state.MODULES_DIR in Path(path).resolve().parents or trainer_state.MODULES_DIR in Path(path).parents


def database_name(db: str) -> str:
    """The live database name of a DB label (`world`, `characters`, `auth`), env-overridable."""
    _pending, _custom, env, default = DATABASES[db]
    return os.environ.get(env, default)


def parse_updates(text: str) -> dict[str, str]:
    """`{name: HASH}` from `SELECT name, hash FROM updates` output (tab separated, no header). A row with no hash
    keeps an empty string."""
    applied: dict[str, str] = {}
    for line in text.splitlines():
        parts = line.rstrip("\r\n").split("\t")
        if parts and parts[0].strip():
            applied[parts[0].strip()] = (parts[1].strip().upper() if len(parts) > 1 else "")
    return applied


def read_applied(command: list[str], db: str = "world") -> dict[str, str]:
    """`{name: HASH}` of the live `updates` table of one database (read-only). Raises `drop_guard.GuardError`."""
    text = drop_guard.run_sql(command, "SELECT `name`, `hash` FROM `updates`;", database_name(db))
    return parse_updates(text)


def changed(files, applied: dict[str, str], db: str = "world") -> list[HashChange]:
    """The `files` whose bare name is in `applied` with a non-empty hash different from the file's own, module files
    excluded, in the order given."""
    out: list[HashChange] = []
    for path in files:
        live = applied.get(path.name)
        if not live or is_module_file(path):
            continue
        current = file_hash(path)
        if current != live:
            out.append(HashChange(db, path, live, current))
    return out


def sql_files(directory: Path) -> list[Path]:
    """Every `*.sql` under `directory` (subdirectories included, like DBUpdater), sorted by bare name."""
    return sorted(directory.rglob("*.sql"), key=lambda p: p.name) if directory.is_dir() else []


def pending_files(db: str, pending_dir: Path | None = None) -> list[Path]:
    """The files db-import reaches that a pending deploy applies, of one database: its pending dir and its custom
    dir (module SQL excluded). World's list is `trainer_state.second_pass_files` filtered, so the two tools see the
    same set."""
    pending, custom, _env, _default = DATABASES[db]
    if db == "world":
        return [p for p in trainer_state.second_pass_files(pending_dir=pending_dir) if not is_module_file(p)]
    return sorted([*sql_files(pending_dir or pending), *sql_files(custom)], key=lambda p: p.name)
