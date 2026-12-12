"""Shared "current state" loading, in two flavors — see the "Two baselines,
two purposes" note below before reaching for either one.

`load_stock_rows`: base client DBC (if extracted) overlaid by the current
base SQL dump for a table — pure vanilla, nothing this pipeline or any past
rework has ever touched. This is the client's own starting point: every
build of the client patch has to start here, because the patch is assembled
fresh from `var/extractors/dbc` every run, never from a previous patch.

`load_existing_rows`: `load_stock_rows`'s result further overlaid by every
already-promoted migration under data/sql/updates/db_world/ that touches
that table (plus the frozen replay inputs at their slot, `lib/frozen_replay.py`)
- mirroring DBCDatabaseLoader's own override-by-ID semantics.
This is "what the server's world DB actually has right now."

## Two baselines, two purposes

`generate.py` needs both, for different questions, and conflating them is a
real bug this file shipped once already:

- **"Does this SQL migration need to touch ID N?"** — compare against
  `load_existing_rows`. If a past rework already promoted N's row to
  db_world/, re-emitting identical DELETE+INSERT SQL for it is pure noise —
  see the db_world/ overlay's own motivation below.
- **"Does the client patch need to carry ID N?"** — compare against
  `load_stock_rows`, never `load_existing_rows`. The client patch is a
  from-scratch merge of `var/extractors/dbc` (vanilla) with whatever rows
  generate.py decides differ from vanilla; an ID that's "unchanged" only
  relative to *already-promoted* data still differs from what the raw client
  file has, and the client needs that difference baked in on *every* build,
  not just the first one after the change was made. Using
  `load_existing_rows` here silently drops already-promoted content from
  every subsequent client patch — confirmed live: after the db_world/ overlay
  shipped, three Frost Mage talents (73, 1736, 1740) that had already been
  promoted stopped appearing in the generated Talent.dbc's client patch,
  landing back at their stock tier/column and colliding with the new talents
  placed there.

The db_world/ overlay (used only for the first question) exists so that a
past rework's promoted changes (e.g. the Frost Mage rework) read as "already
applied" rather than "different from vanilla" for *SQL-emission* purposes —
without it, every run of generate.py permanently re-classifies every ID any
past run ever touched as freshly edited, forever, regardless of whether this
run's source data changed it (see docs/archive/dbc-build-pipeline.md's bug log). It's
a best-effort replay (`sql_dump.apply_statements`) over 776+ files of mixed
provenance - pure generator output, merged multi-rev migrations with
hand-written sections, and pure hand-written fixes - so it won't parse every
shape perfectly; see that function's docstring for why an imperfect replay
degrades safely instead of writing wrong data.

`load_existing_rows` deliberately does not read data/sql/updates/pending_db_world/: this pipeline
regenerates its own reserved ranges from source on every run rather than
diffing against its own prior output — see docs/archive/dbc-build-pipeline.md.
(`load_applied_rows` does, for one question only: is a block already in a
pending rev, so writing it again would change nothing?)
"""

from __future__ import annotations

from pathlib import Path

from collections.abc import Collection

from . import dbcfile, frozen_replay, sql_dump, sqlcorpus, trainer_state
from .dbcfmt import DbcTable

REPO_ROOT = Path(__file__).resolve().parents[3]
BASE_DBC_DIR = REPO_ROOT / "var" / "extractors" / "dbc"
BASE_SQL_DIR = REPO_ROOT / "data" / "sql" / "base" / "db_world"
PROMOTED_SQL_DIR = REPO_ROOT / "data" / "sql" / "updates" / "db_world"
# Reserved-block secondary rows (durations, ranges, radii) that the live DB has but no db_world/ file inserts;
# see the file's header.
LIVE_SECONDARY_ROWS_SQL = REPO_ROOT / "apps" / "dbc-tools" / "source" / "live_secondary_rows.sql"


_stock_cache: dict[tuple, dict[int, dict]] = {}
_dbc_cache: dict[tuple, list[dict]] = {}
sqlcorpus.register_reset(_stock_cache.clear)
sqlcorpus.register_reset(_dbc_cache.clear)


def read_dbc_cached(path: Path, table: DbcTable) -> list[dict]:
    """`dbcfile.read_dbc`, read once per run while a `sqlcorpus` is active (`generate.py` asks for the same stock file
    from several places). The list and its rows are shared: callers must not modify them."""
    if sqlcorpus.active() is None:
        return dbcfile.read_dbc(path, table)
    # Two tables can share a name and file but decode it differently (CHRCLASSES and CHRCLASSES_CLIENT both read
    # ChrClasses.dbc, one with string columns the other keeps as ints), so the key carries the decode shape too.
    key = (str(path), table.name, table.fmt, tuple(table.columns), table.read_as_string)
    if key not in _dbc_cache:
        _dbc_cache[key] = dbcfile.read_dbc(path, table)
    return _dbc_cache[key]


def _read_stock_rows(table: DbcTable) -> dict[int, dict]:
    rows: dict[int, dict] = {}
    dbc_path = BASE_DBC_DIR / table.dbc_filename
    if dbc_path.is_file():
        for row in read_dbc_cached(dbc_path, table):
            rows[row[table.index_column]] = row
    sql_path = BASE_SQL_DIR / f"{table.sql_table}.sql"
    if sql_path.is_file():
        rows.update(sql_dump.read_table_dump(sql_path, table))
    return rows


def load_stock_rows(table: DbcTable) -> dict[int, dict]:
    """Pure vanilla state: base client DBC overlaid by the base SQL dump only
    - no db_world/ promoted migrations. Use this (never `load_existing_rows`)
    for anything that decides what the *client patch* needs to contain - see
    this module's docstring for why.

    While a `sqlcorpus` is active the table is built once per run and every call gets its own copy of the rows
    (callers edit the rows they get; `generate.py` asks for Spell eleven times)."""
    if sqlcorpus.active() is None:
        return _read_stock_rows(table)
    key = (table.name, table.sql_table, table.dbc_filename)
    if key not in _stock_cache:
        _stock_cache[key] = _read_stock_rows(table)
    return {row_id: dict(row) for row_id, row in _stock_cache[key].items()}


_promoted_sql_cache: list[tuple[Path, str]] | None = None


def _promoted_paths() -> list[Path]:
    """The promoted `db_world` files (subdirectories included) in apply order, by bare file name like DBUpdater, with
    the frozen replay inputs (mod-progression's applied phase 0, `lib/frozen_replay.py`) spliced in where they ran."""
    return frozen_replay.splice(sorted(PROMOTED_SQL_DIR.rglob("*.sql"), key=lambda p: p.name))


def _promoted_sql_files() -> list[tuple[Path, str]]:
    """Every `data/sql/updates/db_world/*.sql` file's path and full text, read
    from disk exactly once per process and reused across every
    `load_existing_rows` call. `generate.py` calls `load_existing_rows` once
    per table (9 times, as of this writing) - each call used to independently
    re-glob this directory and re-`read_text()` every file in it from
    scratch, so a run paid for N tables x M files of disk I/O instead of M.
    With M past 950 and climbing (every past rework's promoted migrations
    live here forever), that 9x-redundant re-read became this tool's single
    largest cost - see docs/archive/dbc-build-pipeline.md's "generate.py looks hung
    but is CPU-bound" entry, added the same day this cache was."""
    global _promoted_sql_cache
    if _promoted_sql_cache is None:
        _promoted_sql_cache = [
            (path, sqlcorpus.read_text(path))  # a frozen input comes back normalised (lib/frozen_replay.py)
            for path in _promoted_paths()
        ]
    return _promoted_sql_cache


PENDING_SQL_DIR = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"


class AppliedRows(dict):
    """`load_applied_rows`' result: the rows, plus `sources`, `{id: [file, ...]}` for each watched id whose row a
    second-pass file changed (inserted, updated or deleted), in apply order."""

    sources: dict[int, list[Path]]


def load_applied_rows(
    table: DbcTable, existing: dict[int, dict], watch: Collection[int] | None = None,
) -> AppliedRows:
    """`existing` (`load_existing_rows`' promoted state, not modified) with DBUpdater's second pass replayed on top:
    every `pending_db_world` rev, custom file and module SQL file that mentions the table, by bare file name
    (`trainer_state.second_pass_files`, the order db-import applies them to a fresh database). What the table holds
    once db-import has run. `generate._drop_unchanged_blocks` uses it so a block whose content already sits in a
    pending rev is not written again.

    `watch` (ids, e.g. a reserved block's range plus its edited ids): `sources` names, for each of them, the files
    that changed its row, so the caller can say which pending revs the content depends on. Not cached (pending files
    change every run)."""
    rows = AppliedRows((row_id, dict(row)) for row_id, row in existing.items())
    rows.sources = {}
    for path in trainer_state.second_pass_files(pending_dir=PENDING_SQL_DIR):
        if not sqlcorpus.mentions(path, table.sql_table):
            continue
        before = None if watch is None else {i: dict(rows[i]) for i in watch if i in rows}
        sql_dump.apply_statements(rows, table, sqlcorpus.read_text(path), source=path.name)
        if before is not None:
            for row_id in watch:
                if before.get(row_id) != rows.get(row_id):
                    rows.sources.setdefault(row_id, []).append(path)
    return rows


def load_existing_rows(table: DbcTable) -> dict[int, dict]:
    """`load_stock_rows` further overlaid by every already-promoted db_world/
    migration - "what the server's world DB actually has right now". Use
    this for deciding what a *SQL migration* needs to touch, never for
    deciding what the *client patch* needs to contain - see this module's
    docstring for why those are different questions with different answers.

    `LIVE_SECONDARY_ROWS_SQL` then fills in the IDs still missing. It runs
    last because promoted migrations wipe whole reserved blocks
    (`DELETE ... BETWEEN`), and it never overrides a row they insert. Without
    it a run that mints one new duration, range or radius rewrites that block
    without the live-only rows other spells still point at."""
    needle = f"`{table.sql_table}`"
    dbc_path = BASE_DBC_DIR / table.dbc_filename
    sql_path = BASE_SQL_DIR / f"{table.sql_table}.sql"
    corpus = sqlcorpus.active()
    if corpus is None:
        texts = {path: text for path, text in _promoted_sql_files() if needle in text}
        promoted = list(texts)
        read = texts.__getitem__
    else:
        promoted = [p for p in _promoted_paths() if corpus.mentions(p, table.sql_table)]
        read = corpus.read_text

    def step(rows: dict[int, dict], path: Path) -> dict[int, dict]:
        if path == dbc_path:
            for row in read_dbc_cached(dbc_path, table):
                rows[row[table.index_column]] = dict(row)  # a copy: the replay below edits rows in place
        elif path == sql_path:
            rows.update(sql_dump.read_table_dump(sql_path, table))
        else:
            try:
                sql_dump.apply_statements(rows, table, read(path), source=path.name)
            except Exception as exc:  # pragma: no cover - defensive, see module docstring
                print(f"warning: state.py: skipping {path} for {table.sql_table}: {exc}")
        return rows

    stable = [p for p in (dbc_path, sql_path) if p.is_file()] + promoted
    rows = sqlcorpus.checkpointed("existing_rows", (table.name, table.sql_table), stable, dict, step)
    seed = LIVE_SECONDARY_ROWS_SQL.read_text(encoding="utf-8")
    if needle in seed:
        live_rows: dict[int, dict] = {}
        sql_dump.apply_statements(live_rows, table, seed, source=LIVE_SECONDARY_ROWS_SQL.name)
        for row_id, row in live_rows.items():
            rows.setdefault(row_id, row)
    return rows
