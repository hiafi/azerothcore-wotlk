#!/usr/bin/env python3
"""Trial import: apply every pending world file db-import would run to a scratch copy of the live world DB.

Usage (from anywhere; it imports the checkout it lives in):
    python3 apps/dbc-tools/trial_import.py --list
    python3 apps/dbc-tools/trial_import.py <world dump .sql.gz> [--schema trial] [--keep]

Creates the scratch schema (default `trial`), loads the gzipped world dump into it, then applies, in DBUpdater order
(`lib.trainer_state.second_pass_files`: pending, custom and module world files by bare name), every file db-import
would run, one file at a time, stopping at the first error:

- a file whose name the live `updates` table lacks (what check_pending.py judges), and
- a file whose name IS applied but whose sha1 differs from the live `updates.hash`: DBUpdater re-applies it whole
  ("Reapplying update ... (it changed)", lib/update_hash.py). Module SQL is excluded from the hash test (db-import
  mounts only ./data) but a module file not yet applied still counts as unapplied, like the first rule.

`--list` is read only (a SELECT on the live `updates` table): it prints the files and stops. The scratch schema is
dropped at the end unless `--keep`. It must not be a live schema name: the live world, characters and auth databases
and the MySQL system schemas are refused. The mysql client command comes from `drop_guard.mysql_command()` like the
other tools and is never printed (nor are credentials or the environment; a client error message is printed with any
word of the command redacted).
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import drop_guard, trainer_state, update_hash  # noqa: E402

DEFAULT_SCHEMA = "trial"
SYSTEM_SCHEMAS = {"mysql", "information_schema", "performance_schema", "sys"}
_SCHEMA_RE = re.compile(r"^[A-Za-z0-9_]{1,48}$")


class TrialError(Exception):
    """A refusal or a failed step; the message is safe to print."""


def check_schema(schema: str) -> str:
    """The scratch schema name, or a TrialError when it is malformed or could be a live or system schema."""
    live = {update_hash.database_name(db).lower() for db in update_hash.DATABASES}
    if not _SCHEMA_RE.match(schema):
        raise TrialError(f"--schema {schema!r}: use letters, digits and underscores only")
    if schema.lower() in live | SYSTEM_SCHEMAS or schema.lower().startswith("acore_"):
        raise TrialError(f"--schema {schema}: refusing a live or system schema (it is dropped at the end)")
    return schema


def files_to_apply(files, applied: dict[str, str]) -> tuple[list[Path], list[update_hash.HashChange]]:
    """`(files db-import would run, the hash-changed ones among them)`, in apply order: files not in `applied` by
    name, and applied ones whose hash differs (module files never count as changed)."""
    changed = {c.path: c for c in update_hash.changed(files, applied, "world")}
    todo = [p for p in files if p.name not in applied or p in changed]
    return todo, [changed[p] for p in todo if p in changed]


def summary(todo, changes) -> str:
    names = ", ".join(c.path.name for c in changes) or "none"
    return f"{len(todo)} file(s) to apply ({len(changes)} re-applied, hash changed: {names}): " + \
        ", ".join(p.name for p in todo)


def _redact(text: str, command: list[str]) -> str:
    for word in command:
        if len(word) >= 4:
            text = text.replace(word, "***")
    return text


def _run(command, sql=None, database=None, stdin=None) -> None:
    args = [*command, *([database] if database else [])]
    try:
        done = subprocess.run(args, input=None if stdin is not None else (sql or "").encode(), stdin=stdin,
                              capture_output=True, timeout=3600)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise TrialError(f"could not run the mysql client: {type(error).__name__}") from None
    if done.returncode != 0:
        message = _redact(done.stderr.decode(errors="replace").strip(), command)
        raise TrialError(f"FAILED: {message[:600]}")


def main(argv: list[str], out=print) -> int:
    schema, keep, list_only = DEFAULT_SCHEMA, "--keep" in argv, "--list" in argv
    args = [a for a in argv if a not in ("--keep", "--list")]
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
        out("Usage: trial_import.py --list | <world dump .sql.gz> [--schema NAME] [--keep]")
        return 2
    command = drop_guard.mysql_command()
    if command is None:
        out("ERROR: trial_import: no live DB command (set $DBC_TOOLS_MYSQL or LIVE_DB_MYSQL in lib/local_config.py)")
        return 2
    try:
        check_schema(schema)
        applied = update_hash.read_applied(command, "world")
        todo, changes = files_to_apply(trainer_state.second_pass_files(), applied)
        out(summary(todo, changes))
        if list_only:
            return 0
        dump = Path(args[0])
        if not dump.is_file():
            raise TrialError(f"no such dump file: {dump}")
        _run(command, f"DROP DATABASE IF EXISTS `{schema}`; CREATE DATABASE `{schema}`;")
        try:
            with subprocess.Popen(["gzip", "-dc", str(dump)], stdout=subprocess.PIPE) as unzip:
                _run(command, database=schema, stdin=unzip.stdout)
            out("dump loaded")
            for path in todo:
                with path.open("rb") as handle:
                    _run(command, database=schema, stdin=handle)
                out(f"OK {path.name}")
            out("ALL OK")
        finally:
            if not keep:
                _run(command, f"DROP DATABASE IF EXISTS `{schema}`;")
                out(f"dropped {schema}")
    except (TrialError, drop_guard.GuardError, trainer_state.DuplicateUpdateName) as error:
        out(f"ERROR: trial_import: {_redact(str(error), command)}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
