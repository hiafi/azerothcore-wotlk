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
the live MySQL server (a ~85 MB gz): do not overlap it with a build or sims. A run also writes about 1 GB of ROW binlog
(3-day expiry), so mind the disk.

Safety. Every statement that touches the scratch schema (create, dump load, file applies, the existing-schema check,
the drop) runs as the restricted MySQL account of lib/trial_account.py (set up once with trial_account.py): ALL
PRIVILEGES on `trial%`.* and nothing else, so the server itself refuses anything aimed at acore_world, acore_characters,
acore_auth or any other schema, whatever its spelling. No fallback to the live admin account: without the account the
run refuses and names trial_account.py. Its password travels in the client's MYSQL_PWD environment variable, never on a
command line (lib/trial_account.py explains why `ps` and `docker inspect` do not show it). The live admin access is used
only for read-only SELECTs (the `updates` table, the schema list). `--schema` must start with `trial`; one that already
exists is refused unless `--replace`; the scratch schema is dropped at the end unless `--keep`. Every scratch call also
passes `--one-database`. On top of that the dump (streamed in one pass: each block is scanned, then written to mysql)
and each file (read once: the scanned bytes are the applied bytes) are scanned first, a pre-check that gives a clear
message before the server's refusal: it rejects `USE`, `CREATE|ALTER|DROP DATABASE|SCHEMA`, `PREPARE`, `SET GLOBAL`,
`GRANT`, `CREATE|ALTER|DROP USER` and a name qualified with any schema the server holds, after removing comments and
string literals. The mysql client command comes from `drop_guard.mysql_command()` and is never printed (nor are
credentials or the environment; client error text is printed with secrets redacted).
"""

from __future__ import annotations

import os
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import drop_guard, frozen_replay, trainer_state, trial_account, update_hash  # noqa: E402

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
    if not trial_account.SCHEMA_RE.match(schema):
        raise TrialError(f"--schema {schema}: the restricted account may only touch schemas whose name starts with "
                         f"`{trial_account.PREFIX}`")
    return schema


_SP = rb"[\s]*"  # statement start: line start or after a semicolon (comments are already blanked)
_START = rb"(?:^|;)" + _SP
_KINDS = {
    "use": "a USE statement", "ddl": "CREATE/ALTER/DROP DATABASE", "admin": "a server-wide statement (SET GLOBAL, "
    "GRANT, user DDL)", "prepare": "PREPARE", "qual": "a qualified name of another schema",
}


_ANCHORS = (b"use", b"database", b"schema", b"prepare", b"grant", b"revoke", b"global", b"persist", b"user")
_NAMES: dict[re.Pattern, tuple] = {}


def pattern_names(pattern: re.Pattern) -> tuple:
    """The lower-case schema names a compiled `forbidden_pattern` was built from (for the literal pre-filter)."""
    return _NAMES.get(pattern, ())


def forbidden_pattern(schemas, allow_prepare: bool = False) -> re.Pattern:
    """What must never reach mysql (run on text from `_normalize`): `USE`, `CREATE|ALTER|DROP DATABASE|SCHEMA`,
    `PREPARE` (unless `allow_prepare`: upstream's released migrations use it for conditional ALTERs), server-wide
    statements, and a name qualified with one of `schemas` (`information_schema` aside: it is read-only metadata that
    upstream migrations read)."""
    schemas = {n for n in schemas if n.lower() != "information_schema"}
    names = sorted({re.escape(n) for n in schemas} | {re.escape(n) for n in _live_names()}, key=len, reverse=True)
    names_re = "|".join(names).encode() or rb"(?!)"
    compiled = re.compile(
        rb"(?P<use>" + _START + rb"USE[\s`])"
        rb"|(?P<ddl>\b(?:CREATE|ALTER|DROP)\s+(?:DATABASE|SCHEMA)\b)"
        rb"|(?P<admin>" + _START + rb"(?:SET\s+(?:GLOBAL|PERSIST|PERSIST_ONLY|@@GLOBAL|@@PERSIST)\b|GRANT\s|REVOKE\s)"
        rb"|\b(?:CREATE|ALTER|DROP|RENAME)\s+USER\b)"
        + (rb"" if allow_prepare else rb"|(?P<prepare>" + _START + rb"PREPARE\s)")
        + rb"|(?P<qual>(?<![\w$])[`\"]?(?:" + names_re + rb")[`\"]?\s*\.\s*[`\"]?[\w$])",
        re.IGNORECASE | re.MULTILINE,
    )
    _NAMES[compiled] = tuple(sorted({n.lower().encode() for n in set(schemas) | _live_names()}))
    return compiled


# One left-to-right pass, so a quote inside a comment or a comment marker inside a string cannot confuse it.
_TOKEN = re.compile(
    rb"""(?P<str>'[^'\\]*(?:(?:\\.|'')[^'\\]*)*'|"[^"\\]*(?:(?:\\.|"")[^"\\]*)*")"""
    rb"""|(?P<bt>`[^`]*`)"""
    rb"""|(?P<cm>/\*(?!!).*?\*/|--(?:[ \t\r][^\n]*|(?=\n|$))|\#[^\n]*)""",
    re.DOTALL,
)


def _blank(match: re.Match) -> bytes:
    """A string literal becomes an empty one and a comment a space (newlines kept); a quoted identifier stays."""
    kind = match.lastgroup
    if kind == "bt":
        return match.group()
    lines = b"\n" * match.group().count(b"\n")
    return b"'" + lines + b"'" if kind == "str" else b" " + lines


def _normalize(data: bytes) -> bytes:
    """What mysql would execute, roughly, for the scan: string literals are emptied (prose in a value cannot look like
    a statement), `/* */`, `-- ` and `#` comments become a space (newlines kept), and the markers of versioned
    `/*! */` comments are blanked so their body runs. Line numbers stay put."""
    data = _TOKEN.sub(_blank, data)
    if b"/*!" in data:
        data = re.sub(rb"/\*!\d*", lambda m: b" " * len(m.group()), data)
    if b"*/" in data:
        data = data.replace(b"*/", b"  ")
    return data


def scan_bytes(data: bytes, label: str, first_line: int = 1, pattern: re.Pattern | None = None,
               schemas=(), allow_prepare: bool = False) -> None:
    """Raises TrialError at the first line of `data` that could leave the scratch schema (the line is not printed)."""
    data = _normalize(data)
    if pattern is None:
        pattern = forbidden_pattern(schemas, allow_prepare)
    # literal pre-filter (C speed): the regex only runs on text that holds one of the words it is about
    low = data.lower()
    if not any(word in low for word in _ANCHORS + pattern_names(pattern)):
        return
    hit = pattern.search(data)
    if hit:
        text = hit.group()
        at = hit.start() + len(text) - len(text.lstrip(b" \t\r\n;"))  # the first real character of the match
        line = first_line + data.count(b"\n", 0, at)
        raise TrialError(f"{label}: line {line}: refusing {_KINDS[hit.lastgroup]}: the trial must not be able to touch "
                         "another schema (use a single-database dump and unqualified table names)")


class StreamScanner:
    """`scan_bytes` over a stream of whole-line blocks. The last `overlap` bytes (cut at a line start) are scanned again
    with the next block, so a statement split across two blocks (`DROP` / `DATABASE`) is still seen."""

    def __init__(self, label: str, schemas, overlap: int = 4096):
        self.label, self.pattern, self.overlap = label, forbidden_pattern(schemas), overlap
        self.tail, self.line = b"", 1  # `line` is the number of the first line of `tail`

    def feed(self, data: bytes) -> None:
        buf = self.tail + data
        scan_bytes(buf, self.label, self.line, self.pattern)
        cut = buf.rfind(b"\n", 0, max(len(buf) - self.overlap, 0)) + 1
        self.line += buf.count(b"\n", 0, cut)
        self.tail = buf[cut:]


def line_blocks(stream, block: int = 1 << 24):
    """Yields the stream's bytes in blocks that end on a line end (the last one may not)."""
    carry = b""
    while True:
        chunk = stream.read(block)
        data = carry + chunk
        if not chunk:
            if data:
                yield data
            return
        cut = data.rfind(b"\n") + 1
        carry = data[cut:]
        if cut:
            yield data[:cut]


def released_files() -> list[Path]:
    """DBUpdater's pass 1: the promoted world files by bare name (frozen replay inputs were never run by it)."""
    return [p for p in update_hash.sql_files(trainer_state.PROMOTED_SQL_DIR) if not frozen_replay.is_frozen(p)]


def archive_names() -> set[str]:
    """The archived world files' names: DBUpdater's `available` holds them, so a copy of one is not a rename."""
    return {p.name for p in update_hash.sql_files(update_hash.REPO_ROOT / "data" / "sql" / "archive" / "db_world")}


def files_to_apply(pass1, pass2, applied: dict[str, str], archived=()):
    """`(files db-import would run, the hash-changed ones among them, {skipped file: old name} renames)`, in apply
    order: unapplied names (minus renames), and applied ones whose hash differs. `archived` are names of files that
    exist but are not run (DBUpdater keeps them in `available`, so they block a rename)."""
    files = [*pass1, *pass2]
    changed = {c.path: c for c in update_hash.changed(files, applied, "world")}
    on_disk = {p.name for p in files} | set(archived)
    by_hash: dict[str, str] = {}
    for name in sorted(applied):  # DBUpdater's hashToName.insert keeps the first name per hash
        if applied[name]:
            by_hash.setdefault(applied[name], name)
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


def _redact(text: str, command: list[str], extra=()) -> str:
    for word in sorted(_secrets(command) | set(extra), key=len, reverse=True):
        text = text.replace(word, "***")
    return text


@dataclass
class Client:
    """A mysql client: its argv, its environment (holds MYSQL_PWD) and the words to redact from its messages."""
    argv: list[str]
    env: dict
    secrets: set


def _run(client: Client, sql=None, database=None, data: bytes | None = None, label="", extra=()) -> str:
    """One mysql client call, fed `data` (bytes) or `sql`; returns its stdout. With a `database` it runs with
    `--one-database` (statements for any other default database are skipped by the client)."""
    args = [*client.argv, *extra, *(["--one-database", database] if database else [])]
    try:
        done = subprocess.run(args, input=data if data is not None else (sql or "").encode(), env=client.env,
                              capture_output=True, timeout=3600)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise TrialError(f"{label or 'mysql'}: could not run the mysql client: {type(error).__name__}") from None
    if done.returncode != 0:
        message = _redact(done.stderr.decode(errors="replace").strip(), [], client.secrets)
        hint = f" (is the account set up? {trial_account.SETUP_HINT})" if "denied" in message.lower() else ""
        raise TrialError(f"{label + ': ' if label else ''}FAILED: {message[:600]}{hint}")
    return done.stdout.decode(errors="replace")


def _load_dump(client: Client, schema: str, dump: Path, schemas, block: int = 1 << 24) -> None:
    """Streams the dump into the scratch schema in one pass: gzip -> scan each block -> mysql. A refusal kills the
    client before the offending block reaches it; gzip's and mysql's exit statuses are both checked."""
    scanner = StreamScanner("dump", schemas)
    with tempfile.TemporaryFile() as client_err, \
            subprocess.Popen(["gzip", "-dc", str(dump)], stdout=subprocess.PIPE, stderr=subprocess.PIPE) as unzip:
        mysql = subprocess.Popen([*client.argv, "--one-database", schema], stdin=subprocess.PIPE, env=client.env,
                                 stdout=subprocess.DEVNULL, stderr=client_err)
        try:
            try:
                for data in line_blocks(unzip.stdout, block):
                    scanner.feed(data)
                    mysql.stdin.write(data)
            except BrokenPipeError:
                pass  # the client died: its status below says why
            except TrialError:
                mysql.kill()
                raise
            finally:
                try:
                    mysql.stdin.close()
                except BrokenPipeError:
                    pass
            mysql.wait()
        finally:
            if mysql.poll() is None:
                mysql.kill()
                mysql.wait()
            unzip.stdout.close()
        client_err.seek(0)
        error = _redact(client_err.read().decode(errors="replace").strip(), [], client.secrets)
        gzip_error = unzip.stderr.read().decode(errors="replace").strip()[:200]
        if mysql.returncode != 0:
            hint = f" (is the account set up? {trial_account.SETUP_HINT})" if "denied" in error.lower() else ""
            raise TrialError(f"dump: FAILED: {error[:600]}{hint}")
        if unzip.wait() != 0:
            raise TrialError(f"dump: could not decompress it (gzip exit {unzip.returncode}): {gzip_error}")


def _server_schemas(command) -> set[str]:
    """Every schema the server holds (read-only SELECT)."""
    text = drop_guard.run_sql(command, "SELECT `SCHEMA_NAME` FROM `SCHEMATA`;", "information_schema")
    return {line.strip() for line in text.splitlines() if line.strip()}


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
        todo, changes, renames = files_to_apply(
            released_files(), trainer_state.second_pass_files(), applied, archive_names())
        out(summary(todo, changes, renames))
        if list_only:
            return 0
        if not todo:
            out("nothing to apply: the scratch schema was not created")
            return 0
        dump = Path(args[0])
        if not dump.is_file():
            raise TrialError(f"no such dump file: {dump}")
        try:
            creds = trial_account.load()
            argv, env = trial_account.client(command, creds)
        except trial_account.AccountError as error:
            raise TrialError(str(error)) from None
        scratch = Client(argv, env, trial_account.secrets(creds) | _secrets(command))
        held = _server_schemas(command)  # live admin access, read-only
        exists = schema.lower() in _run(  # as the restricted account: it sees only its own schemas
            scratch, f"SELECT `SCHEMA_NAME` FROM `SCHEMATA` WHERE `SCHEMA_NAME` = '{schema}';",
            label="exists check", extra=("-B", "-N", "information_schema")).lower().split()
        if exists and not replace:
            raise TrialError(f"schema {schema} already exists (another run's, or a --keep): pass --replace to drop it "
                             "or choose another --schema")
        others = {h for h in held if h.lower() != schema.lower()}
        # read each file once: the bytes that are scanned are the bytes that are applied
        contents = {path: path.read_bytes() for path in todo}
        upstream = set(released_files())  # upstream's own migrations may PREPARE; ours may not
        for path, data in contents.items():
            scan_bytes(data, path.name, schemas=others, allow_prepare=path in upstream)
        _run(scratch, f"DROP DATABASE IF EXISTS `{schema}`; CREATE DATABASE `{schema}`;", label="create")
        try:
            _load_dump(scratch, schema, dump, others)
            out("dump loaded")
            for path, data in contents.items():
                _run(scratch, database=schema, data=data, label=path.name, extra=FILE_ARGS)
                out(f"OK {path.name}")
            out("ALL OK")
        finally:
            if not keep:
                try:
                    _run(scratch, f"DROP DATABASE IF EXISTS `{schema}`;", label="cleanup")
                    out(f"dropped {schema}")
                except TrialError as error:
                    out(f"WARNING: trial_import: could not drop the scratch schema {schema}: {error}")
    except (TrialError, drop_guard.GuardError, trainer_state.DuplicateUpdateName) as error:
        out(f"ERROR: trial_import: {_redact(str(error), command)}")
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
