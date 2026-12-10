#!/usr/bin/env python3
"""Trial import: apply every world file db-import would run to a scratch copy of the live world DB.

Usage (from anywhere; it imports the checkout it lives in):
    python3 apps/dbc-tools/trial_import.py --list
    python3 apps/dbc-tools/trial_import.py <world dump .sql.gz> [--schema trial] [--keep] [--replace]

Creates the scratch schema (default `trial`), loads the gzipped single-database world dump into it, then applies, in
DBUpdater's order, every file db-import would run, one at a time, stopping at the first error:

- pass 1, the released files (`data/sql/updates/db_world`, e.g. after an upstream sync), then pass 2, the pending,
  custom and module files (`lib.trainer_state.second_pass_files`), each pass by bare file name;
- a file whose name the live `updates` table lacks (what check_pending.py judges), unless its hash matches an applied
  row whose file is gone: DBUpdater treats that as a rename and runs nothing ("Renaming update ...");
- a file whose name IS applied but whose sha1 differs from the live `updates.hash`: DBUpdater re-applies it whole
  ("Reapplying update ... (it changed)", lib/update_hash.py). A module file counts: db-import has the modules COPYed
  into its image, so it re-runs after the next image rebuild (the trial models the import after that rebuild).

Not modeled: archived files (`Updates.ArchivedRedundancy = 0` live) and a file's own failure semantics beyond the
mysql client's exit status. In a worktree, `modules/` holds fewer module dirs than the main checkout's.

`--list` is read only (a SELECT on the live `updates` table): it prints the files and stops. The dump load runs on
the live MySQL server (a ~85 MB gz): do not overlap it with a build or sims.

Safety. The scratch schema is dropped at the end unless `--keep`; one that already exists is refused unless
`--replace`; a live or system schema name is always refused. Every mysql call that names the scratch schema passes
`--one-database`, and before anything touches the database the dump and each file are scanned line by line: a `USE`,
`CREATE/DROP DATABASE|SCHEMA` or a name qualified with a live schema (`acore_world.x`) is refused, so neither can write
to the live schemas. The mysql client command comes from `drop_guard.mysql_command()` like the other tools and is never
printed (nor are credentials or the environment; a client error message is printed with command words redacted).
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import drop_guard, frozen_replay, trainer_state, update_hash  # noqa: E402

DEFAULT_SCHEMA = "trial"
SYSTEM_SCHEMAS = {"mysql", "information_schema", "performance_schema", "sys"}
_SCHEMA_RE = re.compile(r"^[A-Za-z0-9_]{1,48}$")
# DBUpdater's per-file client options (DBUpdater.cpp): the trial must fail where db-import would
FILE_ARGS = ["--default-character-set=utf8", "--max-allowed-packet=1GB"]


class TrialError(Exception):
    """A refusal or a failed step; the message is safe to print."""


def _live_names() -> set[str]:
    return {update_hash.database_name(db).lower() for db in update_hash.DATABASES}


def check_schema(schema: str) -> str:
    """The scratch schema name, or a TrialError when it is malformed or could be a live or system schema."""
    if not _SCHEMA_RE.match(schema):
        raise TrialError(f"--schema {schema!r}: use letters, digits and underscores only")
    if schema.lower() in _live_names() | SYSTEM_SCHEMAS or schema.lower().startswith("acore_"):
        raise TrialError(f"--schema {schema}: refusing a live or system schema (it is dropped at the end)")
    return schema


def forbidden_pattern() -> re.Pattern:
    """What must never reach mysql: `USE`, `CREATE|DROP DATABASE|SCHEMA`, a name qualified with a live schema.
    (Only the live schemas, not every `acore_*`: table comments in a dump say `acore_string.entry`.)"""
    names = "|".join(sorted({re.escape(n) for n in _live_names()} | {r"acore_(?:world|characters|auth)\w*"}))
    return re.compile(
        rb"(?P<use>^\s*(?:/\*!\d*\s*)?USE\s)|(?P<ddl>\b(?:CREATE|DROP)\s+(?:DATABASE|SCHEMA)\b)|"
        + rb"(?P<qual>`?(?:" + names.encode() + rb")`?\s*\.\s*`?\w)",
        re.IGNORECASE | re.MULTILINE,
    )


def scan_bytes(data: bytes, label: str, first_line: int = 1, pattern: re.Pattern | None = None) -> None:
    """Raises TrialError at the first line of `data` that could leave the scratch schema (the line is not printed)."""
    hit = (pattern or forbidden_pattern()).search(data)
    if hit:
        kind = {"use": "a USE statement", "ddl": "CREATE/DROP DATABASE", "qual": "a live-schema qualified name"}
        line = first_line + data.count(b"\n", 0, hit.end(hit.lastgroup))
        if hit.lastgroup == "use" and data[hit.end() - 1:hit.end()] == b"\n":
            line -= 1
        raise TrialError(f"{label}: line {line}: refusing {kind[hit.lastgroup]}: the trial must not be able to touch a "
                         "live schema (use a single-database dump and unqualified table names)")


def scan_dump(dump: Path, label: str = "dump", block: int = 1 << 24) -> None:
    """`scan_bytes` over the decompressed dump in whole-line blocks; raises when gzip fails (not gzip, truncated)."""
    pattern = forbidden_pattern()
    with subprocess.Popen(["gzip", "-dc", str(dump)], stdout=subprocess.PIPE, stderr=subprocess.PIPE) as unzip:
        carry, line = b"", 1
        while True:
            chunk = unzip.stdout.read(block)
            data = carry + chunk
            if chunk:  # keep the unfinished last line for the next block
                cut = data.rfind(b"\n") + 1
                data, carry = data[:cut], data[cut:]
            if data:
                scan_bytes(data, label, line, pattern)
                line += data.count(b"\n")
            if not chunk:
                break
        unzip.stdout.close()
        error = unzip.stderr.read().decode(errors="replace").strip()[:200]
        if unzip.wait() != 0:
            raise TrialError(f"{label}: could not decompress it (gzip exit {unzip.returncode}): {error}")


def released_files() -> list[Path]:
    """DBUpdater's pass 1: the promoted world files by bare name (frozen replay inputs were never run by it)."""
    return [p for p in update_hash.sql_files(trainer_state.PROMOTED_SQL_DIR) if not frozen_replay.is_frozen(p)]


def files_to_apply(pass1, pass2, applied: dict[str, str]):
    """`(files db-import would run, the hash-changed ones among them, {skipped file: old name} renames)`, in apply
    order: unapplied names (minus renames), and applied ones whose hash differs."""
    files = [*pass1, *pass2]
    changed = {c.path: c for c in update_hash.changed(files, applied, "world")}
    on_disk = {p.name for p in files}
    by_hash = {h: n for n, h in applied.items() if h}
    todo: list[Path] = []
    renames: dict[Path, str] = {}
    for path in files:
        if path.name in applied:
            if path in changed:
                todo.append(path)
            continue
        old = by_hash.get(update_hash.file_hash(path))
        if old is not None and old not in on_disk:
            renames[path] = old
        else:
            todo.append(path)
    return todo, [changed[p] for p in todo if p in changed], renames


def summary(todo, changes, renames=None) -> str:
    names = ", ".join(f"{c.path.name}{' [module]' if c.module else ''}" for c in changes) or "none"
    text = f"{len(todo)} file(s) to apply ({len(changes)} re-applied, hash changed: {names}): " + \
        (", ".join(p.name for p in todo) or "none")
    if renames:
        text += f"; {len(renames)} renamed, not run: " + ", ".join(f"{p.name} (was {o})" for p, o in renames.items())
    return text


def _secrets(command: list[str]) -> set[str]:
    """Words of the client command that must never be echoed: every word of 4+ characters and, by pattern, a password
    given as `-pX`, `--password=X` or the word after `--password` / `-p`."""
    words = {w for w in command if len(w) >= 4}
    for i, word in enumerate(command):
        if word.startswith("--password="):
            words.add(word.split("=", 1)[1])
        elif word.startswith("-p") and not word.startswith("--") and len(word) > 2:
            words.add(word[2:])
        elif word in ("--password", "-p") and i + 1 < len(command):
            words.add(command[i + 1])
    return {w for w in words if w}


def _redact(text: str, command: list[str]) -> str:
    for word in sorted(_secrets(command), key=len, reverse=True):
        text = text.replace(word, "***")
    return text


def _run(command, sql=None, database=None, stdin=None, label="", extra=()) -> None:
    """One mysql client call. With a `database` it runs with `--one-database` (statements for any other default
    database are skipped by the client)."""
    args = [*command, *extra, *(["--one-database", database] if database else [])]
    try:
        done = subprocess.run(args, input=None if stdin is not None else (sql or "").encode(), stdin=stdin,
                              capture_output=True, timeout=3600)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise TrialError(f"{label or 'mysql'}: could not run the mysql client: {type(error).__name__}") from None
    if done.returncode != 0:
        message = _redact(done.stderr.decode(errors="replace").strip(), command)
        raise TrialError(f"{label + ': ' if label else ''}FAILED: {message[:600]}")


def _load_dump(command, schema: str, dump: Path) -> None:
    with subprocess.Popen(["gzip", "-dc", str(dump)], stdout=subprocess.PIPE, stderr=subprocess.PIPE) as unzip:
        try:
            _run(command, database=schema, stdin=unzip.stdout, label="dump")
        finally:
            unzip.stdout.close()
        if unzip.wait() != 0:
            raise TrialError(f"dump: gzip failed while loading it (exit {unzip.returncode}); the load is partial")


def main(argv: list[str], out=print) -> int:
    schema, keep, list_only, replace = DEFAULT_SCHEMA, "--keep" in argv, "--list" in argv, "--replace" in argv
    args = [a for a in argv if a not in ("--keep", "--list", "--replace")]
    if "--schema" in args:
        i = args.index("--schema")
        if i + 1 >= len(args):
            out("ERROR: --schema needs a name")
            return 2
        schema = args[i + 1]
        del args[i:i + 2]
    unknown = [a for a in args if a.startswith("-")]
    if unknown or len(args) > (0 if list_only else 1) or (not list_only and not args):
        out(__doc__.split("\n\n")[0])
        out("Usage: trial_import.py --list | <world dump .sql.gz> [--schema NAME] [--keep] [--replace]")
        return 2
    command = drop_guard.mysql_command()
    if command is None:
        out("ERROR: trial_import: no live DB command (set $DBC_TOOLS_MYSQL or LIVE_DB_MYSQL in lib/local_config.py)")
        return 2
    try:
        check_schema(schema)
        applied = update_hash.read_applied(command, "world")
        todo, changes, renames = files_to_apply(released_files(), trainer_state.second_pass_files(), applied)
        out(summary(todo, changes, renames))
        if list_only:
            return 0
        if not todo:
            out("nothing to apply: the scratch schema was not created")
            return 0
        dump = Path(args[0])
        if not dump.is_file():
            raise TrialError(f"no such dump file: {dump}")
        # refuse anything that could leave the scratch schema BEFORE a single statement reaches mysql
        scan_dump(dump)
        for path in todo:
            scan_bytes(path.read_bytes(), path.name)
        exists = drop_guard.run_sql(
            command, f"SELECT `SCHEMA_NAME` FROM `SCHEMATA` WHERE `SCHEMA_NAME` = '{schema}';", "information_schema")
        if exists.strip() and not replace:
            raise TrialError(f"schema {schema} already exists (another run's, or a --keep): pass --replace to drop it "
                             "or choose another --schema")
        _run(command, f"DROP DATABASE IF EXISTS `{schema}`; CREATE DATABASE `{schema}`;", label="create")
        try:
            _load_dump(command, schema, dump)
            out("dump loaded")
            for path in todo:
                with path.open("rb") as handle:
                    _run(command, database=schema, stdin=handle, label=path.name, extra=FILE_ARGS)
                out(f"OK {path.name}")
            out("ALL OK")
        finally:
            if not keep:
                try:
                    _run(command, f"DROP DATABASE IF EXISTS `{schema}`;", label="cleanup")
                    out(f"dropped {schema}")
                except TrialError as error:
                    out(f"WARNING: trial_import: could not drop the scratch schema {schema}: {error}")
    except (TrialError, drop_guard.GuardError, trainer_state.DuplicateUpdateName) as error:
        out(f"ERROR: trial_import: {_redact(str(error), command)}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
