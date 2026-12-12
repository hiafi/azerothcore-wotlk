"""
Per-class rows of the game tables ("gt" stores) a new player class needs (Classless Hero HC1; the DSL half is
`lib/dsl/classes.py`'s `gt_class_rows()`).

The server indexes the crit and regen stores by class slot, `(class - 1) * 100 + level - 1`
(Player.cpp:5255-5440, DBCStores.cpp:321-330); the two per-class base-crit stores by `class - 1`; and
`gtOCTClassCombatRatingScalar` by `(class - 1) * 32 + rating + 1`. Every stock file already holds 11 class slots, so
class 10 has rows (placeholders: 0.2 base crit, a 0.0 combat rating scalar that turns every rating into 0%, no spirit
regen). A new class therefore overwrites rows, it never adds any, and only the slots 1-11 exist.

Each store has a server half, the `gt*_dbc` SQL overlay (a SPELL_TABLES entry, one registry list per store), and a
client half in patch-Y (`patch_gt_tables.py`), where the character sheet takes the same tables from its own copy.
`gtOCTRegenMP` is client-only: the server reads the file's table nowhere (DBCStores.cpp:328, commented out), so it
has no SQL table. `write_client_rows()` writes the client half's input, `class-rows.tsv`, in the
`table<TAB>id<TAB>value` shape `patch_gt_tables.py --server-values` reads.
"""

from __future__ import annotations

import struct
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from . import gt_dbc

# The stock files hold slots for classes 1-11 (class 10 unused): 11 * 100 rows, 11 base rows, 11 * 32 scalar rows.
MAX_CLASS_SLOT = 11
CLASS_LEVEL, CLASS, CLASS_RATING = "class_level", "class", "class_rating"
CLASS_TSV_NAME = "class-rows.tsv"


@dataclass(frozen=True)
class GtStore:
    short: str  # the name `gt_class_rows()` takes as a keyword
    sql_table: str  # the server overlay table; also the TSV table name (a client-only store has no real SQL table)
    dbc_file: str  # the client file, in patch-Y and as the stock copy under var/extractors/dbc/
    kind: str  # CLASS_LEVEL, CLASS or CLASS_RATING: how a (class, level / rating) pair becomes the row index
    registry_key: str  # the `lib.dsl.registry.Registry` list holding the declared rows
    server: bool = True  # False: no server table, the declared rows only reach the client


STORES = (
    GtStore("melee_crit", "gtchancetomeleecrit_dbc", "GtChanceToMeleeCrit.dbc", CLASS_LEVEL, "gt_melee_crit"),
    GtStore("melee_crit_base", "gtchancetomeleecritbase_dbc", "GtChanceToMeleeCritBase.dbc", CLASS,
            "gt_melee_crit_base"),
    GtStore("spell_crit", "gtchancetospellcrit_dbc", "GtChanceToSpellCrit.dbc", CLASS_LEVEL, "gt_spell_crit"),
    GtStore("spell_crit_base", "gtchancetospellcritbase_dbc", "GtChanceToSpellCritBase.dbc", CLASS,
            "gt_spell_crit_base"),
    GtStore("regen_hp_per_spt", "gtregenhpperspt_dbc", "GtRegenHPPerSpt.dbc", CLASS_LEVEL, "gt_regen_hp_per_spt"),
    GtStore("oct_regen_hp", "gtoctregenhp_dbc", "GtOCTRegenHP.dbc", CLASS_LEVEL, "gt_oct_regen_hp"),
    GtStore("regen_mp_per_spt", "gtregenmpperspt_dbc", "GtRegenMPPerSpt.dbc", CLASS_LEVEL, "gt_regen_mp_per_spt"),
    GtStore("oct_regen_mp", "gtoctregenmp_dbc", "GtOCTRegenMP.dbc", CLASS_LEVEL, "gt_oct_regen_mp", server=False),
    GtStore("class_rating_scalar", "gtoctclasscombatratingscalar_dbc", "GtOCTClassCombatRatingScalar.dbc",
            CLASS_RATING, "gt_class_rating_scalar"),
)
STORES_BY_SHORT = {store.short: store for store in STORES}
SERVER_STORES = tuple(store for store in STORES if store.server)
SQL_COLUMNS = ("ID", "Data")


def row_id(store: GtStore, class_id: int, position: int = 0) -> int:
    """The row index of `class_id`'s row: `position` is the level (1-100) for a per-level store, the combat rating
    (0-31) for the scalar store, and ignored for a per-class store."""
    if store.kind == CLASS_LEVEL:
        return gt_dbc.class_level_index(class_id, position)
    if store.kind == CLASS:
        return class_id - 1
    return gt_dbc.class_scalar_index(class_id, position)


def positions(store: GtStore) -> range:
    """The levels (per-level store), combat ratings (scalar store) or the single slot of one class."""
    if store.kind == CLASS_LEVEL:
        return range(1, gt_dbc.GT_MAX_LEVEL + 1)
    if store.kind == CLASS_RATING:
        return range(gt_dbc.GT_MAX_RATING)
    return range(1)


def float32_short(value: float) -> float:
    """The shortest decimal that is the same float32: a value read from a client file is a float32 widened to a double
    (0.0025870000012218952), the SQL overlay should say 0.002587."""
    packed = struct.pack("<f", value)
    for digits in range(1, 10):
        candidate = float(f"{value:.{digits}g}")
        if struct.pack("<f", candidate) == packed:
            return candidate
    return float(value)


def stock_rows(directory: Path, store: GtStore) -> dict[int, float] | None:
    """`{row id: value}` of the stock client file, or None when it is not extracted."""
    path = Path(directory) / store.dbc_file
    if not path.is_file():
        return None
    data = path.read_bytes()
    header = gt_dbc.read_header(data)
    index_map = gt_dbc.build_index_map(data, header)
    return {idx: float32_short(gt_dbc.get_float(data, header, offset)) for idx, offset in index_map.items()}


def template_rows(directory: Path, live: Callable[[GtStore], dict[int, float]] | None = None) -> dict[str, dict]:
    """`{store short: {row id: value}}`: the stock file's rows with the live SQL overlay on top (`live(store)`
    returns `{id: Data}` for a server store), the table the server effectively reads. A missing stock file leaves the
    store out, which `gt_class_rows()` reports."""
    out: dict[str, dict] = {}
    for store in STORES:
        rows = stock_rows(directory, store)
        if rows is None:
            continue
        if live is not None and store.server:
            rows.update(live(store))
        out[store.short] = rows
    return out


def build_rows(
    store: GtStore, class_id: int, template_class: int | tuple[int, ...], source: dict[int, float], override=None, *,
    caller: str,
) -> list[dict]:
    """The `class_id` rows of `store`, copied from `template_class`'s slot of `source` with `override` laid over.
    A tuple of template classes takes, per position, the mean of their rows (as the float32 the files store).

    `override`: None (a pure copy), a number (every row of the class), a `{position: value}` dict (only those levels
    or ratings) or a callable `(position, template value) -> value` (every row)."""
    template_classes = template_class if isinstance(template_class, tuple) else (template_class,)
    rows = []
    unknown = set()
    if isinstance(override, dict):
        unknown = set(override) - set(positions(store))
    if unknown:
        raise ValueError(f"{caller}: {store.short} has no position(s) {sorted(unknown)} "
                         f"(valid: {positions(store).start}-{positions(store).stop - 1})")
    for position in positions(store):
        values = []
        for template in template_classes:
            source_id = row_id(store, template, position)
            if source_id not in source:
                raise ValueError(f"{caller}: the {store.short} store has no row {source_id} for template class "
                                 f"{template} (position {position})")
            values.append(source[source_id])
        value = values[0] if len(values) == 1 else float32_short(sum(values) / len(values))
        if callable(override):
            value = override(position, value)
        elif isinstance(override, dict):
            value = override.get(position, value)
        elif override is not None:
            value = override
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            raise ValueError(f"{caller}: {store.short} position {position}: {value!r} is not a number")
        target = row_id(store, class_id, position)
        rows.append({"ID": target, "Data": float(value), "id": target})
    return rows


def client_lines(dsl_classes: dict[str, list[dict]]) -> list[str]:
    """`table<TAB>id<TAB>value` lines of every declared row, in a stable order."""
    lines = []
    for store in STORES:
        for row in sorted(dsl_classes.get(store.registry_key, []), key=lambda r: int(r["ID"])):
            lines.append(f"{store.sql_table}\t{int(row['ID'])}\t{float(row['Data'])!r}")
    return lines


def write_client_rows(dsl_classes: dict[str, list[dict]], path: Path) -> str:
    """Writes `class-rows.tsv` when any class row is declared and removes a stale one when none is; returns what it
    did (`wrote N rows`, `removed`, or `""` for nothing to do)."""
    lines = client_lines(dsl_classes)
    if lines:
        text = "\n".join(lines) + "\n"
        if path.is_file() and path.read_text() == text:
            return ""
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)
        return f"wrote {len(lines)} class row(s) to {path}"
    if path.is_file():
        path.unlink()
        return f"removed the stale {path}"
    return ""


def read_client_rows(path: Path) -> dict[str, dict[int, float]]:
    """`{store sql_table: {id: value}}` from `class-rows.tsv`; empty when the file is absent."""
    out: dict[str, dict[int, float]] = {}
    if not path.is_file():
        return out
    valid = {store.sql_table for store in STORES}
    for lineno, line in enumerate(path.read_text().splitlines(), start=1):
        if not line.strip():
            continue
        parts = line.split("\t")
        if len(parts) != 3 or parts[0] not in valid:
            raise ValueError(f"{path}:{lineno}: expected `<gt store table>\\t<id>\\t<value>`, got {line!r}")
        out.setdefault(parts[0], {})[int(parts[1])] = float(parts[2])
    return out


def apply_client_rows(
    class_rows: dict[str, dict[int, float]], client_bytes: Callable[[str], bytes],
) -> dict[str, tuple[bytes, list[gt_dbc.Change]]]:
    """`{dbc file: (patched bytes, changes)}` for every store with declared rows, over `client_bytes(file)` (the
    stock file, or an earlier patch of it)."""
    out = {}
    for store in STORES:
        values = class_rows.get(store.sql_table)
        if not values:
            continue
        out[store.dbc_file] = gt_dbc.patch_values(client_bytes(store.dbc_file), values, sorted(values))
    return out


def check(dsl_classes: dict[str, list[dict]], stock_directory: Path) -> list[str]:
    """The whole-run errors of the declared class rows: a row outside the stock file's slots. Stock files are only
    read when rows are declared."""
    errors = []
    for store in STORES:
        declared = dsl_classes.get(store.registry_key, [])
        if not declared:
            continue
        stock = stock_rows(stock_directory, store)
        if stock is None:
            errors.append(f"{store.dbc_file} is missing from {stock_directory} (gt_class_rows() needs the stock file "
                          f"for its row count and the client half); run: docker cp ac-worldserver:/azerothcore/env/"
                          f"dist/data/dbc/{store.dbc_file[0].lower() + store.dbc_file[1:]} {stock_directory}/"
                          f"{store.dbc_file}")
            continue
        missing = sorted(int(r["ID"]) for r in declared if int(r["ID"]) not in stock)
        if missing:
            errors.append(f"gt_class_rows(): {store.dbc_file} has no row(s) {missing[:5]} (it holds "
                          f"{len(stock)} rows, class slots 1-{MAX_CLASS_SLOT})")
    return errors
