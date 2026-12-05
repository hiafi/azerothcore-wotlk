#!/usr/bin/env python3
"""
Builds the Reforged overlay MPQ (default patch-ZZ.mpq): one merged copy of every file that both one of our client
patches (patch-F/I/M/W/X/Y/Z) and one of Project Reforged's archives (patch-RF-*.mpq) ship. Only players who opt in
to Reforged get it, from the second patch root, and it must load above both sides.

Rule (user ruling, 2026-12-05): every file or row we add or change wins over Reforged; Reforged wins everywhere else.
A client loads only whole files, so:

1. Non-DBC files (textures, models, Lua): our copy. A copy byte-identical to Reforged's winning copy is left out.
2. DBCs: Reforged's winning copy (the highest archive in --rf-order) plus only our diff against stock: rows we added,
   stock rows we changed and stock rows we deleted. Our untouched stock rows never overwrite Reforged's, or every
   Reforged HD swap would be lost. Rows compare by value (strings as text, floats bit for bit), and every merged file
   is written with a fresh string block.
3. Id collisions (a Reforged-added id that is also one of our ids, with different content): ours keep the id. The
   Reforged row moves to a free id in REMAP_RANGES and every Reforged reference to it (REFERENCES) is rewritten; a
   referencing table that no merged file carries is added to the overlay as Reforged's copy with the rewrite. A
   collision in a table without a remap rule stops the build.
4. Dungeon maps (WorldMapArea, DungeonMap, DungeonMapChunk): ours win for every map we cover. Reforged's floors and
   chunks for those maps are dropped (two sets would show duplicate floors), and so are its WorldMapArea rows for the
   same (MapID, AreaID). Its maps for anything else (TBC) stay.

Inputs:
- Reforged: every patch-RF-*.mpq in --rf-dir except the overlay itself (--out-name).
- Ours: every patch-<letter>.mpq in --ours-dir; a later letter wins between two of ours, like the client.
- Stock: each DBC's highest-priority copy in a stock 3.3.5a client (--stock-data, STOCK_MPQS), or loose files in
  --stock-dbc-dir. The stock client was chosen over the server's /azerothcore/env/dist/data/dbc/ (container
  ac-worldserver): the two are byte-identical for every table merged here (checked 2026-12-05), the client is what the
  patches stack on, and reading it needs no running container.

Usage:
    python3 apps/dbc-tools/build_patch_rf.py [--rf-dir DIR] [--rf-order A,B,...] [--ours-dir DIR]
                                             [--stock-data DIR | --stock-dbc-dir DIR] [--out-name NAME]
                                             [--deploy-root PATH]

    --rf-order     Reforged archive priority, lowest first, as letters (A,B,C) or file names. Default: alphabetical,
                   so a later letter wins, like stock lettered patches. Every archive found must be listed.
    --out-name     Overlay archive name (default patch-ZZ.mpq). Load order: under the St0ny #21 exe patch the client
                   loads Data/patch-*.mpq in alphabetical order of file name and a later name wins (user's in-game
                   test, 2026-12-05). So patch-RF-* loads after our patch-F/I/M but before patch-W/X/Y/Z, and the
                   overlay has to load after all of them: otherwise patch-W's whole-file DungeonMap/DungeonMapChunk/
                   WorldMapArea shadow the merged ones (and drop Reforged's TBC maps). "patch-ZZ.mpq" sorts after
                   "patch-Z.mpq" because 'Z' > '.'. Nothing in it overlaps patch-Z, so loading after Z is harmless.
                   The default --rf-order (alphabetical) matches the same rule among the Reforged archives.
    --deploy-root  The Reforged patch root whose Data/ receives the overlay (default: RF_DEPLOY_ROOT from
                   lib/local_config.py; '' only builds apps/dbc-tools/var/dbc-patch/<out-name>).

The build_patch_{f,i,m,w,x}.py scripts call refresh_after_deploy() (lib/rf_overlay.py) after their own deploy, which
reruns this build when RF_DEPLOY_ROOT is configured.
"""

from __future__ import annotations

import argparse
import shutil
import struct
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

from lib import dbcfile, dbcfmt
from lib.mpq_writer import _find_smpq, write_mpq

TOOL_ROOT = Path(__file__).resolve().parent
DEFAULT_RF_DIR = Path.home() / "wow_server" / "reforged-staging"
DEFAULT_OURS_DIR = Path.home() / "wow_server" / "patch-root" / "Data"
STOCK_DATA = Path("/mnt/drive6/Permaseeds/World of Warcraft 3.3.5a/Data")
DEFAULT_OUT_NAME = "patch-ZZ.mpq"  # must sort after every patch-<letter>.mpq and patch-RF-*.mpq
LOCAL_OUT_DIR = TOOL_ROOT / "var" / "dbc-patch"

try:
    from lib.local_config import DEPLOY_ROOT as _DEPLOY_ROOT
except ImportError:
    _DEPLOY_ROOT = None
try:
    from lib.local_config import RF_DEPLOY_ROOT as _RF_DEPLOY_ROOT
except ImportError:
    _RF_DEPLOY_ROOT = None

# Stock 3.3.5a client archives, highest priority first: locale patches over general patches over locale bases over
# the base archives. The DBCs live in the locale ones; the rest are listed so a table found nowhere else still resolves.
STOCK_MPQS = (
    "enUS/patch-enUS-3.MPQ", "enUS/patch-enUS-2.MPQ", "enUS/patch-enUS.MPQ",
    "patch-3.MPQ", "patch-2.MPQ", "patch.MPQ",
    "enUS/lichking-locale-enUS.MPQ", "enUS/expansion-locale-enUS.MPQ", "enUS/locale-enUS.MPQ",
    "lichking.MPQ", "expansion.MPQ", "common-2.MPQ", "common.MPQ",
)

# Every DBC the merge knows the layout of, by lower-case file name. A DBC both sides ship that is not here stops the
# build: without its layout, rows cannot be compared by value.
TABLES = {t.dbc_filename.lower(): t for t in (
    dbcfmt.CREATUREMODELDATA, dbcfmt.CREATUREDISPLAYINFO, dbcfmt.SOUNDENTRIES, dbcfmt.SPELLVISUAL,
    dbcfmt.SPELLVISUALKIT, dbcfmt.SPELLVISUALEFFECTNAME, dbcfmt.SPELLVISUALKITMODELATTACH, dbcfmt.WORLDMAPAREA,
    dbcfmt.DUNGEONMAP, dbcfmt.DUNGEONMAPCHUNK, dbcfmt.GAMEOBJECTDISPLAYINFO, dbcfmt.SPELLICON,
)}
TABLES_BY_NAME = {t.name: t for t in TABLES.values()}

# Where a colliding Reforged row moves. Outside every id block our pipeline mints from (source/ids.yaml
# `creaturemodeldata` is 90001-93999, lib/test_build_patch_rf.py checks it), above stock (max 3440) and above every id
# Reforged itself uses in the table (max 90109). Ids are also skipped when stock, ours or Reforged already holds them.
REMAP_RANGES = {
    "CreatureModelData": (190000, 190999),
}
# Which Reforged columns point at a table's ID: the rows rewritten when that table's Reforged row moves.
REFERENCES = {
    "CreatureModelData": (("CreatureDisplayInfo", "ModelID"),),
}

MAP_TABLES = ("WorldMapArea", "DungeonMap", "DungeonMapChunk")
# Continents carry many zone maps each: our row for one zone must not claim the whole continent's floors.
CONTINENT_MAPS = frozenset({0, 1, 530, 571, 609})


def norm(path: str) -> str:
    """Archive path as the client looks it up: backslashes, case-insensitive."""
    return path.replace("/", "\\").lower()


def row_key(row: dict) -> tuple:
    """A row's value for comparison: strings as text, floats by their 32-bit pattern (NaN-safe)."""
    return tuple(struct.pack("<f", v) if isinstance(v, float) else v for v in row.values())


# --------------------------------------------------------------------------------------------------------------------
# Archive selection
# --------------------------------------------------------------------------------------------------------------------

def rf_archives(rf_dir: Path, out_name: str, order: list[str] | None = None) -> list[Path]:
    """The Reforged archives in priority order, lowest first. The overlay itself is never an input."""
    found = sorted((p for p in rf_dir.glob("patch-RF-*.mpq") if p.name.lower() != out_name.lower()),
                   key=lambda p: p.name.lower())
    if not found:
        raise SystemExit(f"no patch-RF-*.mpq in {rf_dir}")
    if not order:
        return found
    by_key = {}
    for p in found:
        by_key[p.name.lower()] = p
        by_key[p.stem[len("patch-RF-"):].lower()] = p
    picked = []
    for item in order:
        p = by_key.get(item.strip().lower())
        if p is None:
            raise SystemExit(f"--rf-order names {item!r}, which is not a Reforged archive in {rf_dir}")
        if p in picked:
            raise SystemExit(f"--rf-order names {p.name} twice")
        picked.append(p)
    missing = [p.name for p in found if p not in picked]
    if missing:
        raise SystemExit(f"--rf-order leaves out {missing}: list every archive")
    return picked


def ours_archives(ours_dir: Path) -> list[Path]:
    """Our lettered patches, lowest priority first (alphabetical, like the client)."""
    found = sorted((p for p in ours_dir.glob("patch-?.mpq")), key=lambda p: p.name.lower())
    if not found:
        raise SystemExit(f"no patch-<letter>.mpq in {ours_dir}")
    return found


def winners(listings: dict[Path, list[str]], order: list[Path]) -> dict[str, tuple[Path, str, list[Path]]]:
    """{normalized path -> (winning archive, stored path, shadowed archives)}: the last archive in `order` wins."""
    out: dict[str, tuple[Path, str, list[Path]]] = {}
    for mpq in order:
        for stored in listings[mpq]:
            key = norm(stored)
            shadowed = []
            if key in out:
                prev = out[key]
                shadowed = prev[2] + [prev[0]]
            out[key] = (mpq, stored, shadowed)
    return out


# --------------------------------------------------------------------------------------------------------------------
# Row merge (pure functions on {column: value} rows; lib/test_build_patch_rf.py covers them)
# --------------------------------------------------------------------------------------------------------------------

@dataclass
class Diff:
    added: list[dict] = field(default_factory=list)    # ids stock does not have, in file order
    changed: list[dict] = field(default_factory=list)  # stock ids whose row differs, in file order
    deleted: set[int] = field(default_factory=set)     # stock ids the file dropped


def diff(stock: list[dict], rows: list[dict]) -> Diff:
    stock_by_id = {r["ID"]: r for r in stock}
    out = Diff()
    seen = set()
    for r in rows:
        seen.add(r["ID"])
        base = stock_by_id.get(r["ID"])
        if base is None:
            out.added.append(r)
        elif row_key(base) != row_key(r):
            out.changed.append(r)
    out.deleted = set(stock_by_id) - seen
    return out


def check_unique_ids(rows: list[dict], what: str) -> None:
    ids = [r["ID"] for r in rows]
    if len(ids) != len(set(ids)):
        dupes = sorted({i for i in ids if ids.count(i) > 1})[:10]
        raise SystemExit(f"{what} has duplicate ids {dupes}: the merge needs one row per id")


@dataclass
class MapCover:
    maps: set[int]                    # instance maps whose floors and chunks are ours
    areas: set[tuple[int, int]]       # (MapID, AreaID) whose WorldMapArea rows are ours


def map_cover(ours_diffs: dict[str, Diff]) -> MapCover:
    """What our map tables claim: every map our changed DungeonMap / DungeonMapChunk rows sit on, plus every non-
    continent map our changed WorldMapArea rows sit on (a floorless map like Zul'Farrak must not pick up Reforged
    floors), and the (MapID, AreaID) of each changed WorldMapArea row."""
    maps, areas = set(), set()
    for name in ("DungeonMap", "DungeonMapChunk"):
        d = ours_diffs.get(name)
        if d:
            maps |= {r["MapID"] for r in d.added + d.changed}
    d = ours_diffs.get("WorldMapArea")
    if d:
        for r in d.added + d.changed:
            areas.add((r["MapID"], r["AreaID"]))
            if r["MapID"] not in CONTINENT_MAPS:
                maps.add(r["MapID"])
    return MapCover(maps, areas)


def covered(name: str, row: dict, cover: MapCover) -> bool:
    if name == "WorldMapArea":
        return (row["MapID"], row["AreaID"]) in cover.areas
    return row["MapID"] in cover.maps


def ours_inserts(name: str, ours: list[dict], d: Diff, cover: MapCover | None) -> list[dict]:
    """Our rows that go into the merged table: the diff, and for a map table every row of ours on a covered map."""
    if cover is not None and name in MAP_TABLES:
        cov = [r for r in ours if covered(name, r, cover)]
        cov_ids = {r["ID"] for r in cov}
        rest = [r for r in d.added + d.changed if r["ID"] not in cov_ids]
        return rest + cov
    return d.added + d.changed


def find_collisions(rf: list[dict], inserts: list[dict], stock_ids: set[int]) -> list[int]:
    """Reforged-added ids that one of our inserted rows also uses, with different content. A Reforged edit of a stock
    row under one of our edits is not a collision: ours simply win that row."""
    ours_by_id = {r["ID"]: r for r in inserts}
    return sorted(r["ID"] for r in rf if r["ID"] not in stock_ids and r["ID"] in ours_by_id
                  and row_key(r) != row_key(ours_by_id[r["ID"]]))


def remap(name: str, ids: list[int], rf_tables: dict[str, list[dict]], taken: set[int]) -> tuple[dict[int, int],
                                                                                                    dict[str, int]]:
    """Move Reforged's rows `ids` of table `name` to free ids in REMAP_RANGES[name] and rewrite every Reforged
    reference to them (REFERENCES). Mutates `rf_tables` (Reforged rows only). `taken`: every id stock, ours or Reforged
    already uses in the table. Returns ({old: new}, {"Table.Column": rows rewritten})."""
    if not ids:
        return {}, {}
    if name not in REMAP_RANGES:
        raise SystemExit(f"{name}: Reforged ids {ids[:20]} collide with ours and {name} has no remap rule "
                         f"(REMAP_RANGES / REFERENCES in build_patch_rf.py). Add one once you know every table that "
                         f"points at {name}.ID")
    lo, hi = REMAP_RANGES[name]
    free = (i for i in range(lo, hi + 1) if i not in taken)
    mapping = {}
    for old in ids:
        new = next(free, None)
        if new is None:
            raise SystemExit(f"{name}: remap range {lo}-{hi} is full")
        mapping[old] = new
    for r in rf_tables[name]:
        if r["ID"] in mapping:
            r["ID"] = mapping[r["ID"]]
    rewritten = {}
    for ref_table, column in REFERENCES.get(name, ()):
        count = 0
        for r in rf_tables.get(ref_table, ()):
            if r[column] in mapping:
                r[column] = mapping[r[column]]
                count += 1
        rewritten[f"{ref_table}.{column}"] = count
    return mapping, rewritten


def apply_ours(rf: list[dict], inserts: list[dict], deleted: set[int]) -> list[dict]:
    """Reforged's rows in their file order with our rows replacing same-id ones in place, our deleted stock ids gone,
    and the rest of ours appended in our order."""
    ours_by_id = {r["ID"]: r for r in inserts}
    out = []
    for r in rf:
        if r["ID"] in deleted and r["ID"] not in ours_by_id:
            continue
        out.append(ours_by_id.pop(r["ID"], r))
    out.extend(r for r in inserts if r["ID"] in ours_by_id)
    return out


@dataclass
class TableResult:
    rows: list[dict]
    lines: list[str]


def merge_tables(stock: dict[str, list[dict]], ours: dict[str, list[dict]], rf: dict[str, list[dict]],
                 merged: list[str]) -> dict[str, TableResult]:
    """Merge every table in `merged` (each has stock, ours and Reforged rows). `rf` may hold more Reforged tables than
    `merged`: tables that only a remap's reference rewrite touches; one that gets rewritten is returned too.
    `rf` is mutated."""
    for name in merged:
        check_unique_ids(rf[name], f"Reforged {name}")
        check_unique_ids(ours[name], f"our {name}")
    diffs = {name: diff(stock[name], ours[name]) for name in merged}
    cover = map_cover(diffs) if any(n in MAP_TABLES for n in merged) else None

    results = {}
    lines: dict[str, list[str]] = {name: [] for name in merged}

    # Rule 4 first: Reforged's rows on maps we cover go, so they never count as collisions.
    dropped_floors: set[int] = set()
    for name in ("WorldMapArea", "DungeonMap", "DungeonMapChunk"):
        if name not in merged or cover is None:
            continue
        before = len(rf[name])
        if name == "DungeonMapChunk":
            keep = [r for r in rf[name] if not covered(name, r, cover) and r["DungeonMapID"] not in dropped_floors]
        else:
            keep = [r for r in rf[name] if not covered(name, r, cover)]
            if name == "DungeonMap":
                dropped_floors = {r["ID"] for r in rf[name]} - {r["ID"] for r in keep}
        rf[name] = keep
        dropped = before - len(keep)
        if dropped:
            what = "(MapID, AreaID) pairs we map" if name == "WorldMapArea" else f"{len(cover.maps)} maps we cover"
            lines[name].append(f"dropped {dropped} Reforged row(s) on the {what}")

    inserts = {name: ours_inserts(name, ours[name], diffs[name], cover) for name in merged}

    # Rule 3: collisions, remapped before our rows go in, so references are rewritten in Reforged rows only.
    rewritten_tables = set()
    for name in merged:
        stock_ids = {r["ID"] for r in stock[name]}
        ids = find_collisions(rf[name], inserts[name], stock_ids)
        if not ids:
            continue
        taken = stock_ids | {r["ID"] for r in ours[name]} | {r["ID"] for r in rf[name]}
        mapping, rewritten = remap(name, ids, rf, taken)
        pairs = ", ".join(f"{o}->{n}" for o, n in mapping.items())
        refs = ", ".join(f"{k}: {v} row(s)" for k, v in rewritten.items()) or "no references"
        lines[name].append(f"remapped {len(mapping)} colliding Reforged id(s): {pairs} ({refs})")
        rewritten_tables |= {k.split(".")[0] for k, v in rewritten.items() if v}

    for name in merged:
        d = diffs[name]
        out = apply_ours(rf[name], inserts[name], d.deleted)
        lines[name].insert(0, f"Reforged {len(rf[name])} row(s) after drops; ours +{len(d.added)} added, "
                              f"{len(d.changed)} changed, {len(d.deleted)} deleted vs stock"
                              + (f", {len(inserts[name])} inserted incl. covered maps" if name in MAP_TABLES
                                 and cover is not None else "")
                              + f" -> {len(out)} row(s)")
        check_unique_ids(out, f"merged {name}")
        results[name] = TableResult(out, lines[name])

    for name in sorted(rewritten_tables - set(merged)):
        results[name] = TableResult(rf[name], [f"Reforged's copy, references rewritten ({len(rf[name])} row(s))"])
    return results


# --------------------------------------------------------------------------------------------------------------------
# MPQ I/O
# --------------------------------------------------------------------------------------------------------------------

def list_mpq(mpq: Path) -> list[str]:
    """Stored paths of every file in `mpq` (smpq -l prints size, date, time, path; a path may hold spaces)."""
    out = subprocess.run([_find_smpq(), "-l", str(mpq)], check=True, capture_output=True, text=True).stdout
    paths = []
    for line in out.splitlines():
        parts = line.split(None, 3)
        if len(parts) == 4 and not parts[3].startswith("("):
            paths.append(parts[3])
    return paths


def extract(mpq: Path, paths: list[str]) -> dict[str, bytes]:
    """{stored path -> bytes}; every path must exist in `mpq`."""
    out = {}
    with tempfile.TemporaryDirectory(prefix="patch-rf-extract-") as tmp:
        tmp_path = Path(tmp)
        for i in range(0, len(paths), 300):
            chunk = paths[i:i + 300]
            subprocess.run([_find_smpq(), "-x", str(mpq), *chunk], cwd=tmp_path, check=True, capture_output=True,
                           text=True)
        for rel in paths:
            f = tmp_path / rel.replace("\\", "/")
            if not f.is_file():
                raise SystemExit(f"expected extracted file missing: {rel} (from {mpq})")
            out[rel] = f.read_bytes()
    return out


def read_rows(blob: bytes, table: dbcfmt.DbcTable, what: str) -> list[dict]:
    with tempfile.NamedTemporaryFile(suffix=".dbc") as f:
        f.write(blob)
        f.flush()
        try:
            return dbcfile.read_dbc(Path(f.name), table)
        except ValueError as e:
            raise SystemExit(f"{what}: {e}") from e


def load_stock(names: list[str], stock_data: Path | None, stock_dbc_dir: Path | None) -> dict[str, bytes | None]:
    """{dbc file name -> stock bytes, or None when stock has no such table}."""
    out: dict[str, bytes | None] = {}
    todo = list(names)
    if stock_dbc_dir:
        loose = {p.name.lower(): p for p in stock_dbc_dir.iterdir()}
        for n in names:
            if n.lower() in loose:
                out[n] = loose[n.lower()].read_bytes()
        todo = [n for n in names if n not in out]
    if todo and stock_data:
        for rel in STOCK_MPQS:
            mpq = stock_data / rel
            if not todo or not mpq.is_file():
                continue
            listing = {norm(p): p for p in list_mpq(mpq)}
            want = {n: listing[k] for n in todo if (k := norm(f"DBFilesClient\\{n}")) in listing}
            if want:
                blobs = extract(mpq, list(want.values()))
                for n, stored in want.items():
                    out[n] = blobs[stored]
                todo = [n for n in todo if n not in want]
    for n in todo:
        out[n] = None
    return out


# --------------------------------------------------------------------------------------------------------------------
# Build
# --------------------------------------------------------------------------------------------------------------------

def build(rf_dir: Path, rf_order: list[str] | None, ours_dir: Path, stock_data: Path | None,
          stock_dbc_dir: Path | None, out_name: str) -> tuple[dict[str, bytes], list[str]]:
    """Returns ({archive path -> bytes} for the overlay, summary lines)."""
    rf_list = rf_archives(rf_dir, out_name, rf_order)
    ours_list = ours_archives(ours_dir)
    listings = {mpq: list_mpq(mpq) for mpq in rf_list + ours_list}
    rf_win = winners(listings, rf_list)
    ours_win = winners(listings, ours_list)
    shared = sorted(set(rf_win) & set(ours_win))

    summary = [f"Reforged archives (lowest first): {', '.join(p.name for p in rf_list)}",
               f"our archives (lowest first): {', '.join(p.name for p in ours_list)}",
               f"{len(shared)} path(s) shipped by both sides"]

    dbc_paths = [k for k in shared if k.startswith("dbfilesclient\\") and k.endswith(".dbc")]
    other_paths = [k for k in shared if k not in dbc_paths]
    unknown = [k for k in dbc_paths if k.rsplit("\\", 1)[-1] not in TABLES]
    if unknown:
        raise SystemExit(f"both sides ship {unknown} and build_patch_rf.py has no layout for it (TABLES)")

    # Fetch every needed file, one smpq run per archive.
    wanted: dict[Path, set[str]] = {}
    for k in shared:
        wanted.setdefault(ours_win[k][0], set()).add(ours_win[k][1])
        wanted.setdefault(rf_win[k][0], set()).add(rf_win[k][1])
    merged_names = [TABLES[k.rsplit("\\", 1)[-1]].name for k in dbc_paths]
    ref_names = sorted({t for n in merged_names for t, _ in REFERENCES.get(n, ())} - set(merged_names))
    ref_keys = {}
    for n in ref_names:
        k = norm(f"DBFilesClient\\{TABLES_BY_NAME[n].dbc_filename}")
        if k in rf_win:
            ref_keys[n] = k
            wanted.setdefault(rf_win[k][0], set()).add(rf_win[k][1])
    blobs: dict[tuple[Path, str], bytes] = {}
    for mpq, paths in wanted.items():
        for stored, blob in extract(mpq, sorted(paths)).items():
            blobs[(mpq, stored)] = blob

    def rf_blob(k):
        return blobs[(rf_win[k][0], rf_win[k][1])]

    def ours_blob(k):
        return blobs[(ours_win[k][0], ours_win[k][1])]

    files: dict[str, bytes] = {}

    # Rule 1: non-DBC files.
    identical = 0
    for k in other_paths:
        if ours_blob(k) == rf_blob(k):
            identical += 1
            continue
        files[ours_win[k][1].replace("/", "\\")] = ours_blob(k)
    by_pair: dict[tuple[str, str], int] = {}
    for k in other_paths:
        pair = (ours_win[k][0].name, rf_win[k][0].name)
        by_pair[pair] = by_pair.get(pair, 0) + 1
    summary.append(f"non-DBC files: {len(other_paths)} shared, {len(other_paths) - identical} packed (our copy), "
                   f"{identical} identical to Reforged's and left out")
    for (o, r), n in sorted(by_pair.items()):
        summary.append(f"  {o} over {r}: {n}")

    # Rules 2-4: DBCs.
    stock_blobs = load_stock([TABLES[k.rsplit("\\", 1)[-1]].dbc_filename for k in dbc_paths], stock_data,
                             stock_dbc_dir)
    stock, ours, rf = {}, {}, {}
    for k in dbc_paths:
        t = TABLES[k.rsplit("\\", 1)[-1]]
        sb = stock_blobs[t.dbc_filename]
        stock[t.name] = read_rows(sb, t, f"stock {t.dbc_filename}") if sb is not None else []
        ours[t.name] = read_rows(ours_blob(k), t, f"{ours_win[k][0].name} {t.dbc_filename}")
        rf[t.name] = read_rows(rf_blob(k), t, f"{rf_win[k][0].name} {t.dbc_filename}")
    for n, k in ref_keys.items():
        rf[n] = read_rows(rf_blob(k), TABLES_BY_NAME[n], f"{rf_win[k][0].name} {TABLES_BY_NAME[n].dbc_filename}")
    rf_rows_in = {n: len(rows) for n, rows in rf.items()}

    results = merge_tables(stock, ours, rf, merged_names)
    for name, res in results.items():
        t = TABLES_BY_NAME[name]
        k = norm(f"DBFilesClient\\{t.dbc_filename}")
        files[f"DBFilesClient\\{t.dbc_filename}"] = dbcfile.pack_dbc_bytes(t, res.rows, sort=False)
        src = rf_win[k]
        shadow = f", shadows {', '.join(p.name for p in src[2])}" if src[2] else ""
        ours_src = f" + {ours_win[k][0].name}" if k in ours_win else ""
        summary.append(f"{t.dbc_filename}: {src[0].name} ({rf_rows_in[name]} rows{shadow}){ours_src}")
        if name in stock and not stock[name]:
            summary.append("  (no stock copy: every row of ours counts as added)")
        summary.extend(f"  {line}" for line in res.lines)
    return files, summary


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    default_rf_dir = Path(_RF_DEPLOY_ROOT) / "Data" if _RF_DEPLOY_ROOT else DEFAULT_RF_DIR
    default_ours = Path(_DEPLOY_ROOT) / "Data" if _DEPLOY_ROOT else DEFAULT_OURS_DIR
    parser.add_argument("--rf-dir", type=Path, default=default_rf_dir)
    parser.add_argument("--rf-order", type=str, default="")
    parser.add_argument("--ours-dir", type=Path, default=default_ours)
    parser.add_argument("--stock-data", type=Path, default=STOCK_DATA)
    parser.add_argument("--stock-dbc-dir", type=Path)
    parser.add_argument("--out-name", type=str, default=DEFAULT_OUT_NAME)
    parser.add_argument("--deploy-root", type=str, default=str(_RF_DEPLOY_ROOT) if _RF_DEPLOY_ROOT else "")
    args = parser.parse_args()

    order = [s for s in args.rf_order.split(",") if s.strip()] or None
    files, summary = build(args.rf_dir, order, args.ours_dir, args.stock_data, args.stock_dbc_dir, args.out_name)
    for line in summary:
        print(line)

    local_out = LOCAL_OUT_DIR / args.out_name
    local_out.parent.mkdir(parents=True, exist_ok=True)
    write_mpq(local_out, files)
    print(f"built {local_out} ({local_out.stat().st_size} bytes, {len(files)} files)")

    if args.deploy_root:
        deploy_path = Path(args.deploy_root) / "Data" / args.out_name
        deploy_path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(local_out, deploy_path)
        print(f"deployed -> {deploy_path}")


if __name__ == "__main__":
    main()
