"""The DBUpdater hash test, shared by check_pending.py and trial_import.py.

`UpdateFetcher::Update` hashes every SQL file it finds (`ByteArrayToHexStr(SHA1::GetDigestOf(ReadSQLUpdate(file)))`:
the sha1 of the file's bytes, upper-case hex) and compares it with the `updates.hash` row of the same bare file name.
A file whose name is applied but whose hash differs is RE-APPLIED WHOLE ("Reapplying update ... (it changed)"), which a
check that only judges names ("is this file in `updates`") never sees. 2026-12-09: `rev_crafting_c7_retire.sql` was
applied live with one hash and regenerated with another; the deploy had to cover it by hand.

The comparison is exact, like DBUpdater's `std::string !=`: the live hash is used as stored (a lowercase row from a
hand-inserted `sha1sum` is a change, DBUpdater re-applies it), against the file's upper-case hash.

Tested: the pending and custom files under `data/sql/` and every module's own SQL (`modules/*/data/sql/*db-<db>*`).
db-import COPYs `modules/` into its image and runs with `Updates.AllowedModules = "all"`, so a module file edited after
it was applied is re-run whole at the first db-import after the next image rebuild (`HashChange.module`, labeled so).
An applied row with an empty hash is DBUpdater's "rehash" case (with `Updates.AllowRehash = 1`, the live value: it fills
the hash, it does not re-run the file), so it is not a change.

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
    module: bool = False

    def line(self) -> str:
        """The one-line report shared by the tools."""
        label = "RE-APPLY (hash changed, module: re-applies after the next image rebuild)" if self.module \
            else "RE-APPLY (hash changed)"
        tail = "" if self.module else ": DBUpdater re-runs it whole at import"
        return f"{label}: {self.db}: {self.path.name} (live {self.live_hash[:7]} -> file {self.file_hash[:7]}){tail}"


def file_hash(path: Path) -> str:
    """DBUpdater's hash of one update file: sha1 of the bytes, upper-case hex."""
    return hashlib.sha1(Path(path).read_bytes()).hexdigest().upper()


def is_module_file(path: Path) -> bool:
    """A file under `modules/`."""
    return trainer_state.MODULES_DIR in Path(path).resolve().parents or trainer_state.MODULES_DIR in Path(path).parents


def database_name(db: str) -> str:
    """The live database name of a DB label (`world`, `characters`, `auth`), env-overridable."""
    _pending, _custom, env, default = DATABASES[db]
    return os.environ.get(env, default)


def parse_updates(text: str) -> dict[str, str]:
    """`{name: hash}` from `SELECT name, hash FROM updates` output (tab separated, no header), the hash as stored
    (DBUpdater compares it exactly). A row with no hash keeps an empty string."""
    applied: dict[str, str] = {}
    for line in text.splitlines():
        parts = line.rstrip("\r\n").split("\t")
        if parts and parts[0].strip():
            applied[parts[0].strip()] = parts[1].strip() if len(parts) > 1 else ""
    return applied


def read_applied(command: list[str], db: str = "world") -> dict[str, str]:
    """`{name: HASH}` of the live `updates` table of one database (read-only). Raises `drop_guard.GuardError`."""
    text = drop_guard.run_sql(command, "SELECT `name`, `hash` FROM `updates`;", database_name(db))
    return parse_updates(text)


def changed(files, applied: dict[str, str], db: str = "world") -> list[HashChange]:
    """The `files` whose bare name is in `applied` with a non-empty hash different from the file's own (exact string
    compare, as DBUpdater does), in the order given. Module files are included and flagged."""
    out: list[HashChange] = []
    for path in files:
        live = applied.get(path.name)
        if not live:
            continue
        current = file_hash(path)
        if current != live:
            out.append(HashChange(db, path, live, current, is_module_file(path)))
    return out


def sql_files(directory: Path) -> list[Path]:
    """Every `*.sql` under `directory` (subdirectories included, like DBUpdater), sorted by bare name."""
    return sorted(directory.rglob("*.sql"), key=lambda p: p.name) if directory.is_dir() else []


def module_files(db: str) -> list[Path]:
    """Every module SQL file DBUpdater would apply to `db`: each module's `data/sql/<dir>/` whose name contains
    `db-<db>` (`UpdateFetcher::ReceiveIncludedDirectories`), recursively. (World's own list is
    `trainer_state.module_sql_files`.)"""
    if db == "world":
        return trainer_state.module_sql_files()
    root = trainer_state.MODULES_DIR
    files: list[Path] = []
    if root.is_dir():
        for module_dir in sorted(root.iterdir()):
            sql_dir = module_dir / "data" / "sql"
            if sql_dir.is_dir():
                for sub in sorted(d for d in sql_dir.iterdir() if d.is_dir() and f"db-{db}" in d.name):
                    files.extend(sql_files(sub))
    return sorted(files, key=lambda p: p.name)


def pending_files(db: str, pending_dir: Path | None = None) -> list[Path]:
    """The files a pending import applies on top of the released state, of one database: its pending dir, its custom
    dir and its modules' SQL. World's list is `trainer_state.second_pass_files`, so the tools see the same set."""
    pending, custom, _env, _default = DATABASES[db]
    if db == "world":
        return trainer_state.second_pass_files(pending_dir=pending_dir)
    return sorted([*sql_files(pending_dir or pending), *sql_files(custom), *module_files(db)], key=lambda p: p.name)
