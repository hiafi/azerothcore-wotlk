#!/usr/bin/env python3
"""
Builds the Reforged overlay MPQ (default patch-ZZ.mpq): one merged copy of every file that both one of our client
patches (patch-F/I/M/W/X/Y/Z) and one of Project Reforged's archives (patch-RF-*.mpq) ship, where the client would not
already pick the right copy. Only players who opt in to Reforged get it, from the second patch root.

Load order: under the St0ny #21 exe patch the client loads Data/patch-*.mpq in alphabetical order of file name and a
later name wins (user's in-game test, 2026-12-05). So patch-RF-* loads after our patch-F/I/M but before patch-W/X/Y/Z,
and the overlay has to load after all of them: otherwise patch-W's whole-file DungeonMap/DungeonMapChunk/WorldMapArea
would shadow the merged ones (and drop Reforged's TBC maps). "patch-ZZ.mpq" sorts after "patch-Z.mpq" because
'Z' > '.'; nothing in it overlaps patch-Z, so loading after Z is harmless.

Rule (user ruling, 2026-12-05): every file or row we add or change wins over Reforged; Reforged wins everywhere else.
A client loads only whole files, so:

1. Non-DBC files (textures, models, Lua), per shared path (classify_file):
   - our copy is byte-identical to stock: Reforged should win. Left out when Reforged already loads after our archive;
     Reforged's copy is packed when our archive loads after Reforged's (W/X/Y/Z).
   - otherwise ours should win. Left out when our archive already loads after every Reforged archive that ships the
     path (W/X/Y/Z), or when it is byte-identical to Reforged's; our copy is packed otherwise.
   A model family (.m2/.mdx with its .skin/.anim, a .wmo with its groups) split differently between the two sides
   stops the build: mixing one side's mesh with the other's skins breaks the model.
   A Lua file in LUA_SPLICES (AccountLogin.lua) is neither: Reforged's copy is packed with our marked login scene block
   spliced in, because each side's whole file goes with that side's own XML.
   A Reforged variant (client UI repo, reforged/**, --variants-dir) wins over both: our whole file written against
   Reforged's own copy (the Hero's CharacterCreate.lua/.xml, Classless Hero HC2), packed as it is. Each variant
   records the sha256 of the Reforged copy it was made from ("server: Reforged base sha256 <hex>"); a variant whose
   base is no longer Reforged's winning copy, or whose path no Reforged archive ships, stops the build.
   (A missing default variants folder only warns.)
2. DBCs: Reforged's copy plus only our diff against stock: rows we added, stock rows we changed and stock rows we
   deleted. Our untouched stock rows never overwrite Reforged's, or every Reforged HD swap would be lost. Rows compare
   by value (strings as text, floats bit for bit), and every merged file is written with a fresh string block.
   Reforged's copy is the winner in --rf-order, except for a table in LAYERED_TABLES shipped by several Reforged
   archives: those are layered (the first copy, then each later copy's diff against stock, a later copy winning a
   row both change). A merged file equal to Reforged's winning copy is left out when our archive loads before it.
3. Id collisions (a Reforged-added id that is also one of our ids, with different content): ours keep the id. The
   Reforged row moves to a free id in REMAP_RANGES and every Reforged reference to it (REFERENCES) is rewritten; a
   referencing table that no merged file carries is added to the overlay as Reforged's copy with the rewrite. A
   collision in a table without a remap rule stops the build.
4. Dungeon maps (WorldMapArea, DungeonMap, DungeonMapChunk, WorldMapTransforms): ours win for every map we cover.
   Reforged's floors, chunks and transforms on those maps are dropped (two sets would show duplicate floors; a
   transform would force a floor that no longer exists), and so are its WorldMapArea rows for the same
   (MapID, AreaID). Its maps for anything else (TBC) stay. Reforged's WorldMapTransforms is read even though we do not
   ship one, and packed when rows drop. Every DungeonMap id the map tables reference must resolve (DUNGEONMAP_REFS),
   or the build stops.

Inputs:
- Reforged: every patch-RF-*.mpq in --rf-dir except the overlay itself (--out-name).
- Ours: every patch-<letter>.mpq in --ours-dir; a later letter wins between two of ours, like the client.
- Stock: each file's highest-priority copy in a stock 3.3.5a client (--stock-data, STOCK_MPQS), or loose DBCs in
  --stock-dbc-dir. The stock client was chosen over the server's /azerothcore/env/dist/data/dbc/ (container
  ac-worldserver): the two are byte-identical for every table merged here (checked 2026-12-05), the client is what the
  patches stack on, and reading it needs no running container. A missing stock client, or a merged DBC stock does not
  have, stops the build.

Usage:
    python3 apps/dbc-tools/build_patch_rf.py [--rf-dir DIR] [--rf-order A,B,...] [--ours-dir DIR]
                                             [--stock-data DIR] [--stock-dbc-dir DIR] [--out-name NAME]
                                             [--variants-dir DIR] [--deploy-root PATH]

    --rf-order     Reforged archive priority, lowest first, as letters (A,B,C) or file names. Default: alphabetical,
                   which is what the client does; any other order prints a warning, because the overlay then
                   merges on a copy the client does not pick. Every archive found must be listed.
    --out-name     Overlay archive name (default patch-ZZ.mpq, see "Load order" above).
    --variants-dir Reforged variants of our files (default: client/ui-overrides/reforged in this checkout; '' for
                   none). A folder named here must exist; a missing default folder prints a warning and builds
                   without variants, so every patch deploy's overlay refresh keeps working.
    --deploy-root  The Reforged patch root whose Data/ receives the overlay (default: RF_DEPLOY_ROOT from
                   lib/local_config.py; '' only builds apps/dbc-tools/var/dbc-patch/<out-name>). The copy is atomic:
                   it goes to <root>/.<out-name>.tmp first (manifest_gen.py skips dot files at the root).

The build_patch_{f,i,m,w,x}.py scripts call refresh_after_deploy() (lib/rf_overlay.py) after deploying into the live
DEPLOY_ROOT, which reruns this build when RF_DEPLOY_ROOT is configured.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import re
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
DEFAULT_VARIANTS_DIR = TOOL_ROOT.parent.parent / "client" / "ui-overrides" / "reforged"

try:
    from lib.local_config import DEPLOY_ROOT as _DEPLOY_ROOT
except ImportError:
    _DEPLOY_ROOT = None
try:
    from lib.local_config import RF_DEPLOY_ROOT as _RF_DEPLOY_ROOT
except ImportError:
    _RF_DEPLOY_ROOT = None

# Stock 3.3.5a client archives, highest priority first: locale patches over general patches over locale bases over
# the base archives.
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
    dbcfmt.DUNGEONMAP, dbcfmt.DUNGEONMAPCHUNK, dbcfmt.WORLDMAPTRANSFORMS, dbcfmt.GAMEOBJECTDISPLAYINFO,
    dbcfmt.SPELLICON,
)}
TABLES_BY_NAME = {t.name: t for t in TABLES.values()}

# Tables whose copies in several Reforged archives are layered instead of the last one winning (user ruling,
# 2026-12-05). Only where it is sound: SoundEntries rows are independent, and RF-P and RF-S add disjoint sets that agree
# where they overlap (90 shared additions identical, 74 of 75 shared stock edits identical). Not layered, because the
# copies are whole alternative versions of the same rows rather than independent additions: LightIntBand (RF-E / RF-N,
# 5,521 rows differ, same row set), AreaTable and WMOAreaTable (RF-M / RF-S, same row sets, 120 / 83 rows differ). None
# of those three is shipped by us either, so they never reach the overlay.
LAYERED_TABLES = frozenset({"SoundEntries"})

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

MAP_TABLES = ("WorldMapArea", "DungeonMap", "DungeonMapChunk", "WorldMapTransforms")
# Map tables Reforged ships that we may not: read from Reforged whenever a map table is merged, so rule 4 reaches them.
RF_MAP_DEPENDENTS = ("WorldMapTransforms",)
# Every column of a map table that holds a DungeonMap id (0 = none), and the rows rule 4 drops for pointing at a
# dropped floor. Checked after the merge: an unresolved one stops the build.
DUNGEONMAP_REFS = (("DungeonMapChunk", "DungeonMapID"), ("WorldMapTransforms", "NewDungeonMapID"))
# Continents carry many zone maps each: our row for one zone must not claim the whole continent's floors.
CONTINENT_MAPS = frozenset({0, 1, 530, 571, 609})

MODEL_EXTENSIONS = (".m2", ".mdx", ".skin", ".anim", ".wmo")

# Lua files both sides rewrite, where neither whole file may win: Reforged's AccountLogin.lua goes with its own
# AccountLogin.xml (saved password, hidden buttons), and ours picks the login scene of the open expansion (client UI
# repo, Interface/GlueXML/AccountLogin.lua). The overlay packs Reforged's copy with our marked block spliced in
# (splice_login_scene), so it changes whenever either side does.
LUA_SPLICES = frozenset({"interface\\gluexml\\accountlogin.lua"})
SCENE_BEGIN = "-- server: login scene begin"
SCENE_END = "-- server: login scene end"
SCENE_CALL = "AccountLogin_SetLoginScene(self);"
# The stock model pick in AccountLogin_OnLoad, which Reforged keeps: replaced by our scene call.
STOCK_MODEL_PICK = re.compile(r"\tif \(IsStreamingTrial\(\)\) then\r?\n.*?\r?\n\tend\r?\n", re.S)

# A Reforged variant's record of the Reforged copy it was made from (see rule 1).
VARIANT_BASE = re.compile(rb"server: Reforged base sha256 ([0-9a-f]{64})")


def norm(path: str) -> str:
    """Archive path as the client looks it up: backslashes, case-insensitive."""
    return path.replace("/", "\\").lower()


def row_key(row: dict) -> tuple:
    """A row's value for comparison: strings as text, floats by their 32-bit pattern (NaN-safe)."""
    return tuple(struct.pack("<f", v) if isinstance(v, float) else v for v in row.values())


def loads_after(a: Path, b: Path) -> bool:
    """True when the client loads archive `a` after `b` (so `a` wins): alphabetical, case-insensitive names."""
    return a.name.lower() > b.name.lower()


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


def order_warning(rf_list: list[Path]) -> str | None:
    """A warning when the order is not the client's (alphabetical)."""
    if [p.name.lower() for p in rf_list] == sorted(p.name.lower() for p in rf_list):
        return None
    return ("WARNING: --rf-order is not alphabetical. The client always loads patch-RF-* alphabetically, so this "
            "overlay is merged on a different Reforged copy than the one the client picks, and overrides it.")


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
# Rule 1: non-DBC files (pure; lib/test_build_patch_rf.py covers them)
# --------------------------------------------------------------------------------------------------------------------

def classify_file(ours: bytes, rf: bytes, stock: bytes | None, ours_after_rf: bool) -> tuple[str | None, str]:
    """What the overlay packs for one shared non-DBC path: ("ours" | "rf" | None, reason)."""
    if stock is not None and ours == stock:
        if ours_after_rf:
            return "rf", "ours is stock and loads after Reforged: Reforged's copy packed"
        return None, "ours is stock: Reforged already wins"
    if ours_after_rf:
        return None, "ours already loads after Reforged"
    if ours == rf:
        return None, "identical to Reforged's"
    return "ours", "our copy packed"


def splice_login_scene(ours: bytes, rf: bytes) -> bytes:
    """Reforged's AccountLogin.lua with our login scene block (SCENE_BEGIN..SCENE_END) put first and the stock model
    pick in AccountLogin_OnLoad replaced by our scene call. Latin-1 keeps every byte of either file."""
    ours_text, rf_text = ours.decode("latin-1"), rf.decode("latin-1")
    begin, end = ours_text.find(SCENE_BEGIN), ours_text.find(SCENE_END)
    if begin < 0 or end < begin:
        raise SystemExit(f"our AccountLogin.lua has no {SCENE_BEGIN!r} .. {SCENE_END!r} block to splice")
    call = next((line for line in ours_text.splitlines() if SCENE_CALL in line and "function" not in line), None)
    if call is None:
        raise SystemExit(f"our AccountLogin.lua never calls {SCENE_CALL}")
    if SCENE_BEGIN in rf_text:
        raise SystemExit("Reforged's AccountLogin.lua already has a login scene block")
    newline = "\r\n" if "\r\n" in rf_text else "\n"
    picks = STOCK_MODEL_PICK.findall(rf_text)
    if len(picks) != 1 or "SetModel" not in picks[0]:
        raise SystemExit(f"Reforged's AccountLogin.lua: expected one IsStreamingTrial model pick, found {len(picks)}")
    block = ours_text[begin:end + len(SCENE_END)].replace("\r\n", "\n").replace("\n", newline)
    rf_text = rf_text.replace(picks[0], call.rstrip("\r") + newline)
    return (block + newline + newline + rf_text).encode("latin-1")


def load_variants(variants_dir: Path | None, required: bool = True) -> dict[str, tuple[str, bytes]]:
    """{normalized path -> (path, bytes)} for every file under `variants_dir` (dotfiles skipped); None = no variants.
    A missing folder stops the build when `required` (a folder named on the command line); the default folder may be
    missing (a client UI checkout from before the variants, or none at all): a warning, and no variants."""
    if variants_dir is None:
        return {}
    if not variants_dir.is_dir():
        if required:
            raise SystemExit(f"no Reforged variants folder {variants_dir} (pass --variants-dir '' to build without "
                             f"them)")
        print(f"WARNING: no Reforged variants folder {variants_dir}: the overlay carries no variants (Reforged "
              f"players keep Reforged's own create screen, which stops at ten classes)")
        return {}
    out = {}
    for f in sorted(variants_dir.rglob("*")):
        rel = f.relative_to(variants_dir)
        if f.is_file() and not any(part.startswith(".") for part in rel.parts):
            path = str(rel).replace("/", "\\")
            out[norm(path)] = (path, f.read_bytes())
    return out


def check_variant(path: str, variant: bytes, rf: bytes | None) -> None:
    """Stops the build unless `variant` names Reforged's current copy of its path as its base."""
    if rf is None:
        raise SystemExit(f"Reforged variant {path}: no Reforged archive ships this path any more")
    found = VARIANT_BASE.findall(variant)
    if len(found) != 1:
        raise SystemExit(f"Reforged variant {path}: expected one 'server: Reforged base sha256 <hex>' line, "
                         f"found {len(found)}")
    if found[0].decode() != hashlib.sha256(rf).hexdigest():
        raise SystemExit(f"Reforged variant {path}: Reforged's copy changed since the variant was made; rebuild it "
                         f"on the new copy (client UI repo, tools/make_hero_character_create.py)")


def model_family(key: str) -> str | None:
    """The model a file belongs to (normalized path without its per-file suffix), or None for a non-model file:
    X.m2 / X.mdx -> X, X00.skin -> X, X0000-00.anim -> X, X.wmo / X_000.wmo -> X.wmo."""
    if key.endswith((".m2", ".mdx")):
        return key.rsplit(".", 1)[0]
    if key.endswith(".skin"):
        return re.sub(r"\d\d\.skin$", "", key)
    if key.endswith(".anim"):
        return re.sub(r"\d{4}-\d\d\.anim$", "", key)
    if key.endswith(".wmo"):
        return re.sub(r"_\d{3}$", "", key[:-4]) + ".wmo"
    return None


def split_families(ours_keys, rf_keys, shared) -> list[str]:
    """Model families with a shared file whose member sets differ between the two sides."""
    def families(keys):
        out: dict[str, set[str]] = {}
        for k in keys:
            if k.endswith(MODEL_EXTENSIONS):
                out.setdefault(model_family(k), set()).add(k)
        return out

    ours_f, rf_f = families(ours_keys), families(rf_keys)
    bad = sorted({fam for k in shared if (fam := model_family(k)) is not None
                  and ours_f.get(fam, set()) != rf_f.get(fam, set())})
    return bad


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


def apply_ours(rf: list[dict], inserts: list[dict], deleted: set[int]) -> list[dict]:
    """`rf`'s rows in their file order with `inserts` replacing same-id ones in place, `deleted` stock ids gone, and
    the rest of `inserts` appended in their order."""
    ours_by_id = {r["ID"]: r for r in inserts}
    out = []
    for r in rf:
        if r["ID"] in deleted and r["ID"] not in ours_by_id:
            continue
        out.append(ours_by_id.pop(r["ID"], r))
    out.extend(r for r in inserts if r["ID"] in ours_by_id)
    return out


def layer(stock: list[dict], copies: list[list[dict]]) -> tuple[list[dict], list[str]]:
    """Several Reforged copies of one table, lowest priority first, as one: the first copy, then each later copy's diff
    against stock on top (a later copy wins a row both change; a stock row a copy merely keeps does not undo an earlier
    copy's edit). Returns (rows, summary lines)."""
    rows = list(copies[0])
    lines = []
    for i, copy_rows in enumerate(copies[1:], 1):
        d = diff(stock, copy_rows)
        before = {r["ID"]: r for r in rows}
        overridden = sum(1 for r in d.added + d.changed
                         if r["ID"] in before and row_key(before[r["ID"]]) != row_key(r))
        rows = apply_ours(rows, d.added + d.changed, d.deleted)
        lines.append(f"layer {i}: +{len(d.added)} added, {len(d.changed)} changed, {len(d.deleted)} deleted vs stock; "
                     f"wins {overridden} row(s) an earlier copy had differently")
    return rows, lines


@dataclass
class MapCover:
    maps: set[int]                    # instance maps whose floors, chunks and transforms are ours
    areas: set[tuple[int, int]]       # (MapID, AreaID) whose WorldMapArea rows are ours


def map_cover(ours_diffs: dict[str, Diff]) -> MapCover:
    """What our map tables claim: every map our changed DungeonMap / DungeonMapChunk rows sit on, plus every non-
    continent map our changed WorldMapArea rows sit on (a floorless map like Zul'Farrak must not pick up Reforged
    floors), and the (MapID, AreaID) of each changed WorldMapArea row."""
    maps, areas = set(), set()
    for name in ("DungeonMap", "DungeonMapChunk", "WorldMapTransforms"):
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


def dungeonmap_problems(tables: dict[str, list[dict]]) -> list[str]:
    """Every DungeonMap id a map table references (DUNGEONMAP_REFS, 0 = none) that the DungeonMap rows lack."""
    if "DungeonMap" not in tables:
        return []
    floors = {r["ID"] for r in tables["DungeonMap"]}
    problems = []
    for name, column in DUNGEONMAP_REFS:
        for r in tables.get(name, ()):
            if r[column] and r[column] not in floors:
                problems.append(f"{name} {r['ID']} (map {r['MapID']}): {column} {r[column]} is not a DungeonMap row")
    return problems


@dataclass
class TableResult:
    rows: list[dict]
    lines: list[str]


def merge_tables(stock: dict[str, list[dict]], ours: dict[str, list[dict]], rf: dict[str, list[dict]],
                 merged: list[str]) -> dict[str, TableResult]:
    """Merge every table in `merged` (each has stock, ours and Reforged rows). `rf` may hold more Reforged tables than
    `merged`: ones a remap's reference rewrite touches, and map tables only Reforged ships (RF_MAP_DEPENDENTS); one that
    gets rewritten or loses rows is returned too. `rf` is mutated."""
    for name in merged:
        check_unique_ids(rf[name], f"Reforged {name}")
        check_unique_ids(ours[name], f"our {name}")
    diffs = {name: diff(stock[name], ours[name]) for name in merged}
    cover = map_cover(diffs) if any(n in MAP_TABLES for n in merged) else None

    results = {}
    lines: dict[str, list[str]] = {name: [] for name in set(merged) | set(rf)}
    touched_extra: set[str] = set()

    # Rule 4 first: Reforged's rows on maps we cover go, so they never count as collisions.
    dropped_floors: set[int] = set()
    if cover is not None:
        for name in MAP_TABLES:
            if name not in rf:
                continue
            before = len(rf[name])
            keep = [r for r in rf[name] if not covered(name, r, cover)]
            if name == "DungeonMap":
                dropped_floors = {r["ID"] for r in rf[name]} - {r["ID"] for r in keep}
            for ref_table, column in DUNGEONMAP_REFS:
                if ref_table == name:
                    keep = [r for r in keep if r[column] not in dropped_floors]
            rf[name] = keep
            dropped = before - len(keep)
            if dropped:
                what = ("(MapID, AreaID) pairs we map" if name == "WorldMapArea"
                        else f"{len(cover.maps)} maps we cover or their dropped floors")
                lines[name].append(f"dropped {dropped} Reforged row(s) on the {what}")
                if name not in merged:
                    touched_extra.add(name)

    inserts = {name: ours_inserts(name, ours[name], diffs[name], cover) for name in merged}

    # Rule 3: collisions, remapped before our rows go in, so references are rewritten in Reforged rows only.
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
        for k, v in rewritten.items():
            if v and k.split(".")[0] not in merged:
                touched_extra.add(k.split(".")[0])
                lines[k.split(".")[0]].append(f"references rewritten by the {name} remap ({v} row(s))")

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

    for name in sorted(touched_extra):
        results[name] = TableResult(rf[name], [f"Reforged's copy ({len(rf[name])} row(s) kept)"] + lines[name])

    final = {name: res.rows for name, res in results.items()}
    for name in rf:
        final.setdefault(name, rf[name])
    problems = dungeonmap_problems(final)
    if problems:
        raise SystemExit("unresolved DungeonMap references after the merge (the client would ask for a missing "
                         "floor):\n  " + "\n  ".join(problems[:20]))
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


def load_stock(keys: list[str], stock_data: Path | None, stock_dbc_dir: Path | None) -> dict[str, bytes | None]:
    """{normalized archive path -> its stock bytes, or None when the stock client has no such file}."""
    if stock_dbc_dir is None and not (stock_data and stock_data.is_dir()):
        raise SystemExit(f"stock client not found at {stock_data} (drive unmounted?): without it every row of ours "
                         f"looks added. Pass --stock-data or --stock-dbc-dir.")
    out: dict[str, bytes | None] = {}
    todo = list(keys)
    if stock_dbc_dir:
        loose = {p.name.lower(): p for p in stock_dbc_dir.iterdir()}
        for k in keys:
            name = k.rsplit("\\", 1)[-1]
            if k.startswith("dbfilesclient\\") and name in loose:
                out[k] = loose[name].read_bytes()
        todo = [k for k in keys if k not in out]
    if todo and stock_data and stock_data.is_dir():
        for rel in STOCK_MPQS:
            mpq = stock_data / rel
            if not todo or not mpq.is_file():
                continue
            listing = {norm(p): p for p in list_mpq(mpq)}
            want = {k: listing[k] for k in todo if k in listing}
            if want:
                blobs = extract(mpq, list(want.values()))
                for k, stored in want.items():
                    out[k] = blobs[stored]
                todo = [k for k in todo if k not in want]
    for k in todo:
        out[k] = None
    return out


# --------------------------------------------------------------------------------------------------------------------
# Build
# --------------------------------------------------------------------------------------------------------------------

def build(rf_dir: Path, rf_order: list[str] | None, ours_dir: Path, stock_data: Path | None,
          stock_dbc_dir: Path | None, out_name: str,
          variants: dict[str, tuple[str, bytes]] | None = None) -> tuple[dict[str, bytes], list[str]]:
    """Returns ({archive path -> bytes} for the overlay, summary lines). `variants` comes from load_variants."""
    variants = variants or {}
    rf_list = rf_archives(rf_dir, out_name, rf_order)
    ours_list = ours_archives(ours_dir)
    listings = {mpq: list_mpq(mpq) for mpq in rf_list + ours_list}
    stored = {mpq: {norm(p): p for p in paths} for mpq, paths in listings.items()}
    rf_win = winners(listings, rf_list)
    ours_win = winners(listings, ours_list)
    shared = sorted(set(rf_win) & set(ours_win))

    summary = [f"Reforged archives (lowest first): {', '.join(p.name for p in rf_list)}",
               f"our archives (lowest first): {', '.join(p.name for p in ours_list)}",
               f"{len(shared)} path(s) shipped by both sides"]
    if (warning := order_warning(rf_list)):
        summary.insert(0, warning)

    bad = split_families(ours_win, rf_win, shared)
    if bad:
        raise SystemExit(f"model families split differently between ours and Reforged (mesh and skins would mix): "
                         f"{bad[:10]}")

    dbc_paths = [k for k in shared if k.startswith("dbfilesclient\\") and k.endswith(".dbc")]
    other_paths = [k for k in shared if k not in dbc_paths]
    unknown = [k for k in dbc_paths if k.rsplit("\\", 1)[-1] not in TABLES]
    if unknown:
        raise SystemExit(f"both sides ship {unknown} and build_patch_rf.py has no layout for it (TABLES)")
    merged_names = [TABLES[k.rsplit("\\", 1)[-1]].name for k in dbc_paths]

    # Reforged-only tables the merge reads: remap references, and map dependents when a map table is merged.
    extra_names = set(t for n in merged_names for t, _ in REFERENCES.get(n, ()))
    if any(n in MAP_TABLES for n in merged_names):
        extra_names |= set(RF_MAP_DEPENDENTS)
    extra_keys = {}
    for n in sorted(extra_names - set(merged_names)):
        k = norm(f"DBFilesClient\\{TABLES_BY_NAME[n].dbc_filename}")
        if k in rf_win:
            extra_keys[n] = k

    def rf_copies(k):
        """Every Reforged archive shipping `k`, lowest priority first (the winner last)."""
        return rf_win[k][2] + [rf_win[k][0]]

    # Fetch every needed file, one smpq run per archive.
    wanted: dict[Path, set[str]] = {}
    for k in shared:
        wanted.setdefault(ours_win[k][0], set()).add(ours_win[k][1])
        for mpq in rf_copies(k):
            wanted.setdefault(mpq, set()).add(stored[mpq][k])
    for k in extra_keys.values():
        wanted.setdefault(rf_win[k][0], set()).add(rf_win[k][1])
    for k, (path, _) in variants.items():
        if k not in rf_win:
            check_variant(path, b"", None)
        wanted.setdefault(rf_win[k][0], set()).add(rf_win[k][1])
    blobs: dict[tuple[Path, str], bytes] = {}
    for mpq, paths in wanted.items():
        for path, blob in extract(mpq, sorted(paths)).items():
            blobs[(mpq, norm(path))] = blob

    def rf_blob(k, mpq=None):
        return blobs[(mpq or rf_win[k][0], k)]

    def ours_blob(k):
        return blobs[(ours_win[k][0], k)]

    stock_blobs = load_stock(shared, stock_data, stock_dbc_dir)
    files: dict[str, bytes] = {}

    # Rule 1: non-DBC files.
    reasons: dict[str, int] = {}
    for k, (path, blob) in variants.items():
        check_variant(path, blob, rf_blob(k))
        files[rf_win[k][1].replace("/", "\\")] = blob
    if variants:
        summary.append(f"Reforged variants packed: {', '.join(path for path, _ in variants.values())}")
    for k in other_paths:
        if k in variants:
            continue
        if k in LUA_SPLICES:
            files[rf_win[k][1].replace("/", "\\")] = splice_login_scene(ours_blob(k), rf_blob(k))
            reason = "Lua spliced: Reforged's copy with our block"
            reasons[reason] = reasons.get(reason, 0) + 1
            continue
        client_rf = max(rf_copies(k), key=lambda p: p.name.lower())
        action, reason = classify_file(ours_blob(k), rf_blob(k), stock_blobs[k], loads_after(ours_win[k][0], client_rf))
        reasons[reason] = reasons.get(reason, 0) + 1
        if action == "ours":
            files[ours_win[k][1].replace("/", "\\")] = ours_blob(k)
        elif action == "rf":
            files[rf_win[k][1].replace("/", "\\")] = rf_blob(k)
    by_pair: dict[tuple[str, str], int] = {}
    for k in other_paths:
        pair = (ours_win[k][0].name, rf_win[k][0].name)
        by_pair[pair] = by_pair.get(pair, 0) + 1
    summary.append(f"non-DBC files: {len(other_paths)} shared")
    for reason, n in sorted(reasons.items()):
        summary.append(f"  {n}: {reason}")
    for (o, r), n in sorted(by_pair.items()):
        summary.append(f"  {o} / {r}: {n}")

    # Rules 2-4: DBCs.
    stock, ours, rf, rf_winner_rows, layered_lines = {}, {}, {}, {}, {}
    for k in dbc_paths:
        t = TABLES[k.rsplit("\\", 1)[-1]]
        sb = stock_blobs[k]
        if sb is None:
            raise SystemExit(f"the stock client has no {t.dbc_filename}: the merge cannot tell our rows from stock")
        stock[t.name] = read_rows(sb, t, f"stock {t.dbc_filename}")
        ours[t.name] = read_rows(ours_blob(k), t, f"{ours_win[k][0].name} {t.dbc_filename}")
        copies = [read_rows(rf_blob(k, mpq), t, f"{mpq.name} {t.dbc_filename}") for mpq in rf_copies(k)]
        rf_winner_rows[t.name] = [row_key(r) for r in copies[-1]]
        if t.name in LAYERED_TABLES and len(copies) > 1:
            rf[t.name], layered_lines[t.name] = layer(stock[t.name], copies)
        else:
            rf[t.name] = copies[-1]
    for n, k in extra_keys.items():
        rf[n] = read_rows(rf_blob(k), TABLES_BY_NAME[n], f"{rf_win[k][0].name} {TABLES_BY_NAME[n].dbc_filename}")
    rf_rows_in = {n: len(rows) for n, rows in rf.items()}

    results = merge_tables(stock, ours, rf, merged_names)
    for name, res in results.items():
        t = TABLES_BY_NAME[name]
        k = norm(f"DBFilesClient\\{t.dbc_filename}")
        src = rf_win[k]
        copies = rf_copies(k)
        if name in layered_lines:
            head = f"{t.dbc_filename}: layered {' < '.join(p.name for p in copies)} ({rf_rows_in[name]} rows)"
        else:
            shadow = f", shadows {', '.join(p.name for p in src[2])}" if src[2] else ""
            head = f"{t.dbc_filename}: {src[0].name} ({rf_rows_in[name]} rows{shadow})"
        if k in ours_win:
            head += f" + {ours_win[k][0].name}"
        summary.append(head)
        summary.extend(f"  {line}" for line in layered_lines.get(name, []))
        summary.extend(f"  {line}" for line in res.lines)
        unchanged = name in rf_winner_rows and [row_key(r) for r in res.rows] == rf_winner_rows[name]
        if unchanged and not loads_after(ours_win[k][0], src[0]):
            summary.append(f"  left out: equal to {src[0].name}'s copy, which already loads after "
                           f"{ours_win[k][0].name}")
            continue
        files[f"DBFilesClient\\{t.dbc_filename}"] = dbcfile.pack_dbc_bytes(t, res.rows, sort=False)
    return files, summary


def deploy(local_out: Path, deploy_root: Path, out_name: str) -> Path:
    """Copy atomically: a dot-named temp file at the root (manifest_gen.py skips root-level dot files, and it is on
    the same file system as Data/), then a rename over Data/<out_name>."""
    deploy_path = deploy_root / "Data" / out_name
    deploy_path.parent.mkdir(parents=True, exist_ok=True)
    tmp = deploy_root / f".{out_name}.tmp"
    shutil.copyfile(local_out, tmp)
    os.replace(tmp, deploy_path)
    return deploy_path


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
    parser.add_argument("--variants-dir", type=str, default=None)
    parser.add_argument("--deploy-root", type=str, default=str(_RF_DEPLOY_ROOT) if _RF_DEPLOY_ROOT else "")
    args = parser.parse_args()

    order = [s for s in args.rf_order.split(",") if s.strip()] or None
    if args.variants_dir is None:
        variants = load_variants(DEFAULT_VARIANTS_DIR, required=False)
    else:
        variants = load_variants(Path(args.variants_dir) if args.variants_dir else None)
    files, summary = build(args.rf_dir, order, args.ours_dir, args.stock_data, args.stock_dbc_dir, args.out_name,
                           variants)
    for line in summary:
        print(line)

    local_out = LOCAL_OUT_DIR / args.out_name
    local_out.parent.mkdir(parents=True, exist_ok=True)
    write_mpq(local_out, files)
    print(f"built {local_out} ({local_out.stat().st_size} bytes, {len(files)} files)")

    if args.deploy_root:
        print(f"deployed -> {deploy(local_out, Path(args.deploy_root), args.out_name)}")


if __name__ == "__main__":
    main()
