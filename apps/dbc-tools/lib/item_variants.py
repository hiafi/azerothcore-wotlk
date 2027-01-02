"""
Item declarations resolved into ladder tiers (item-variants plan v2 s3 / s5.3, stage IV1): `expand()` takes every
`item(...)` of `source/items/` (`lib/dsl/items.py`), checks it against the live item rows and the itemization catalog,
gives each non-deferred tier its `item_template` entry (`lib/item_ids.py`) and works out, per tier, the item level,
quality, required level, flags, label and `item_itemization` row the emitters (IV2) write. Everything here is
read-only; the only file a full run writes from it is the lock (`ItemExpansion.lock_text`).

**Checks** (each message names the item key): the shapes exist, have the right kind and the secondary's rules hold
against the primary; `itemization="live"` has a live row; `base=` / `like=` exist; columns are real `item_template`
columns and none is a budget stat; one owner per entry (`item(base=X)` against `item_template(X)`, `items.csv` and
other items); the slot is budgetable (`item_slot_mult`) and an armor slot has an armor curve (a shield has none
until IV0b); per item, the tier item levels strictly increase (a WARNING when a tier lowers the quality); every
reference curve has each tier's item level and quality; and the budget resolves (`item_lib.budget.compute_breakdown`
on a stand-in row). A ladder name used by two different ladders is an ERROR.

**Itemization row per tier.** Shapes by name (`primary=None` is the Null shape; `secondary=None` takes the lowest-id
secondary shape whose rules pass, at `primary_share` 10000 it gets no budget). `primary_share` defaults to 6000 with
both shapes, 0 without a primary, 10000 without a secondary; `budget_mult` to 0.7 when the item has a Use / Equip /
Chance on hit effect (`spells=`, or a `keep_spells=True` stock item that has one), else 1.0. A `base=` item's stock
spell slots are cleared through `absorbed_spell_slots` unless `keep_spells=True` or `spells=` replaces them. The
`extra_*` fractions are resolved per tier against that tier's own baseline (Stamina, armor, weapon DPS, block value),
rounded as `item_itemization` stores them. `itemization="live"` keeps the live row exactly on the first tier; on the
higher tiers its absolute deltas become fractions of the first tier's baselines first, so they scale too. A `base=`
item without `extra_armor=` keeps its live row's `armor_delta` on its own tier (IV0b pins the itemized stock shields to
their stock armor that way); its minted tiers take the armor curve. `ResolvedTier.number` is the
`item_budget_variant.tier` value (`tier_number()`).

**One secondary on a pure-primary Rare / Epic** (level 60 stat curve LS2, HANDOFF 1.5). A tier of Quality 3 or 4 whose
row would carry `primary_share` 10000 (the default of a primary with no secondary, a declared 10000, the live row of an
`itemization="live"` item, a quest reward's line) takes `primary_share` 8000 and the Solo secondary shape of its
secondary's lead stat instead (`solo_secondary`: the one-stat shape of that stat whose rules pass against the primary,
the lowest id when two do). It is decided per tier, so a ladder that rises from Uncommon keeps 10000 on its Uncommon
tier. A lead stat with no Solo shape that goes with the primary is a WARNING and the row keeps 10000 (reported, not
forced). Uncommon and lower are untouched; a row with no secondary shape (jewelry-style, suffix pool) is too, and so
is every tier of a `primary_only=True` declaration (the whole budget stays on the primary).

**Weapon-tier defaults** (R1 S1). On a weapon-tier slot (`WEAPON_TIER_INV_TYPES`: weapons, shields, held in off-hand)
the stock budget is corrected per (role, slot): the stock conversion set every such item's `budget_mult` to its
(role, InventoryType) cell target per item level bucket, and matched weapon DPS through `dps_delta`
(docs/archive/itemization-changes.md, Buckets 1-2).
So, unless `budget_mult=` / `extra_dps=` are declared, each tier takes the
median `budget_mult` (times 0.7 with an effect) and the median `dps_delta / baseline DPS` of the live itemized items
of the same role, InventoryType, Quality and item level bucket (`RoleCells`; with fewer than
`ROLE_CELL_MIN_SAMPLES` samples the quality, then the bucket, is dropped; with none, 1.0 and 0). The role comes from
the shapes (a Dodge / Parry / Block / Defense secondary = tank, else an Intellect / Spirit / Spell Power lead primary
= caster, else physical) or `weapon_role=`. An `itemization="live"` item keeps its live row on its first tier; its
higher tiers take their own cell's `budget_mult` (the live value is its own bucket's cell) and keep the live DPS
fraction. The sample leaves out the custom item blocks and every entry an item declaration or lock line owns, so the
generator's own rows never feed back into it.

**Frozen cells** (R-W1 S2). That sample shrinks every time a declaration takes over another stock weapon, so a live
median would silently retune every earlier item of the same cell. A cell's values are therefore frozen the first time
any declaration asks for it: `source/items/item_role_cells.lock` (`CELLS_LOCK_PATH`, append-only like the id lock)
records (role, InventoryType, Quality, bucket) -> (budget_mult, dps fraction), or `none` for "no cell, the plain
default", and every later run reads the recorded values instead of the live sample. A full run appends the cells it
resolved for the first time (`ItemExpansion.cells_lock_appended`); `--check` names them. Adding a declaration can only
add cells, never change one another item already uses. Retuning a cell is a deliberate act: change a declaration
(`budget_mult=` / `extra_dps=` / `weapon_role=`), never the line.

**Bucket steps** (blackrock gear fix S1/S2). Each bucket was fit on its own, so two tiers of one ladder in different
buckets can take very different cells (the 101-200 caster cells, fit on TBC items, are 1.8x to 2.4x the 60-100 ones).
A tier whose `budget_mult` comes from a cell may step at most `ROLE_CELL_MAX_STEP` (1.5x) over the tier below it when
that one came from a cell too; a bigger step is an ERROR naming both cells. Declare `budget_mult=` on the item (the
lower cell, times 0.7 with an effect) to keep the ladder on the budget curve.

**Free DPS** (quest reward ruling 40). `free_dps=True` keeps the role cell's stats while `extra_dps=` sets the DPS:
the DPS over the cell's fraction costs `item_weapon_dps_cost` budget per point, so the tier's `budget_mult` is raised
by exactly that (`_free_dps_mult`, the same arithmetic as ItemBudget.cpp). It needs a weapon with a role cell, and the
raised multiplier must stay in the DSL's (0, 2]. `tier_extra_dps=` sets the DPS fraction of named tiers only (over
`extra_dps=` and the cell's), paid from the stat budget like `extra_dps=`.

**Durability** (R1 S2). A minted tier's `MaxDurability` is the median of live items of the same class, subclass,
InventoryType and Quality within 5 item levels (widened to 10, 20, then any level; at least
`DURABILITY_MIN_SAMPLES`), else the donor's (`base=` / `like=` row). `ResolvedTier.max_durability`; an explicit
`MaxDurability` column wins. A stock base tier keeps its own.

**Vendor price** (IV9). A minted tier's `SellPrice` / `BuyPrice` come from live items of the same class, subclass,
InventoryType and Quality with a `SellPrice` above 0 near its item level (at least `PRICE_MIN_SAMPLES`): the
median-low sample by `SellPrice` gives both columns, so the buy/sell ratio stays a stock one. `PRICE_SEARCH` is the
order the sample sets are tried in: a close level beats the exact subclass (no stock plate at item level 20, so a
level 20 plate Rare is priced like the level 20 Rares of any armor type of its slot, not like level 60 plate), and
any level is the last resort. With no sample at all a `base=` tier keeps the stock row's copied price and a `like=`
item the donor's. A stock base tier keeps its own price unless it has none
(`SellPrice` 0), then it gets one the same way. An explicit `SellPrice` or `BuyPrice` column wins (both columns).
`ResolvedTier.vendor_price`.
"""

from __future__ import annotations

import datetime
import math
import statistics
import sys
from dataclasses import dataclass, field

from . import item_ids, socket_picks, weapon_spell_power
from .source import block_text, in_block
from .dsl import items as items_dsl

ITEM_CLASS_WEAPON = 2
ITEM_CLASS_ARMOR = 4
ARMOR_SUBCLASS_SHIELD = 6
ARMOR_CURVE_SUBCLASSES = (1, 2, 3, 4, 6)  # cloth, leather, mail, plate, shield: item_armor_curve.armor_class
SPELL_SLOTS = 5
ITEMIZATION_COLUMNS = (
    "budget_mult", "stamina_delta", "dps_delta", "absorbed_spell_slots", "armor_delta", "primary_shape_id",
    "secondary_shape_id", "primary_share", "block_value_delta", "spell_power_per_dps",
)
REQUIRED_NEW_COLUMNS = ("class", "subclass", "InventoryType", "displayid")
# Weapon-tier slots whose stock budget was corrected per (role, slot)
# (docs/archive/itemization-changes.md Bucket 1): One-Hand,
# Shield, Ranged, Two-Hand, Main Hand, Off Hand, Held In Off-hand, Thrown, Ranged Right, Relic.
WEAPON_TIER_INV_TYPES = (13, 14, 15, 17, 21, 22, 23, 25, 26, 28)
# The stock conversion's item level buckets (each bucket was fit on its own, so a cell never mixes two).
ROLE_CELL_BUCKETS = ((1, 59), (60, 100), (101, 200), (201, 300))
ROLE_CELL_MIN_SAMPLES = 3
# The largest budget_mult step one ladder tier may take over the tier below it when both come from a role cell. The
# budget curve already scales the stats with item level, so a bigger step is a bucket artifact (blackrock gear REVIEW
# S1/S2: the 101-200 caster cells, fit on TBC items, gave a 2.4x jump from 91 to 101). The live vanilla ladders step at
# most 1.35x (caster one-hand 60-100 -> 101-200).
ROLE_CELL_MAX_STEP = 1.5
CASTER_LEAD_STATS = frozenset((5, 6, 45))  # Intellect, Spirit, Spell Power
# Level 60 stat curve LS2 (HANDOFF 1.5): a Rare or Epic item with no secondary budget (primary_share 10000) gets one
# secondary at primary_share 8000 instead; Uncommon keeps 10000.
SOLO_QUALITIES = (3, 4)  # Rare, Epic
SOLO_PRIMARY_SHARE = 8000
TANK_STATS = frozenset((12, 13, 14, 15, 48))  # Defense, Dodge, Parry, Block rating, Block value
DURABILITY_WINDOWS = (5, 10, 20, None)  # item level distance; None = any level
DURABILITY_MIN_SAMPLES = 3
# (key, item level distance) in the order tried. Keys: "slot" = class, subclass, InventoryType and Quality;
# "type" drops the subclass (any armor type of the slot); "any" drops the quality too. None = any level.
PRICE_SEARCH = (
    ("slot", 3), ("slot", 5), ("type", 3), ("type", 5), ("slot", 10), ("type", 10), ("slot", 20), ("type", 20),
    ("any", 5), ("any", 10), ("any", 20), ("slot", None), ("type", None), ("any", None),
)
PRICE_MIN_SAMPLES = 3
PRICE_COLUMNS = ("SellPrice", "BuyPrice")
CELLS_LOCK_PATH = item_ids.LOCK_PATH.parent / "item_role_cells.lock"
# Stock columns a minted copy inherits unpriced or unscaled (R1 N12): a WARNING names them on a base= item.
INHERITED_WARN_COLUMNS = (
    "holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res", "RandomProperty", "RandomSuffix",
    "ItemLimitCategory", "startquest", "ScriptName",
)


def _item_lib():
    """apps/item-tools' `item_lib.budget` and `item_lib.shapes` (no file I/O of their own)."""
    from . import trainer_state  # noqa: PLC0415

    item_tools = str(trainer_state.REPO_ROOT / "apps" / "item-tools")
    if item_tools not in sys.path:
        sys.path.append(item_tools)
    from item_lib import budget, shapes  # noqa: PLC0415

    return budget, shapes


def load_itemization_tables() -> tuple[dict, dict]:
    """(tables, shape catalog): the replayed itemization tables (`item_lib.budget_overlay.get_all()`, base dump plus
    every migration, pending and module SQL) and `item_lib.shapes.catalog()` over them."""
    _, shapes = _item_lib()
    from item_lib import budget_overlay  # noqa: PLC0415

    tables = budget_overlay.get_all()
    return tables, shapes.catalog(tables)


def _int(value, default: int = 0) -> int:
    try:
        return int(value)
    except (TypeError, ValueError):
        try:
            return int(float(value))
        except (TypeError, ValueError):
            return default


# ---------------------------------------------------------------------------------------------------------------------
# Result


@dataclass
class ResolvedTier:
    key: str
    tier: str
    label: str | None  # None: no tooltip line
    entry: int
    stock: bool  # the base= item's own stock entry (edited in place, never minted)
    ilvl: int
    quality: int
    required_level: int
    heroic_flag: bool
    variant_base: int | None  # the first tier's entry, None on the first tier itself
    itemization: dict  # ITEMIZATION_COLUMNS -> value
    columns: dict  # explicit item_template columns of this tier (the item's, then the tier's overrides)
    baselines: dict = field(default_factory=dict)  # stamina / armor / dps / block of this tier, for the deltas
    sockets: bool = True  # False: this tier drops the item's sockets and socket bonus (tier(sockets=False))
    # Set by a line of source/items/socket_picks.lock (lib/socket_picks.py): what this tier carries, over `sockets`.
    socket_colors: tuple[int, ...] | None = None
    socket_bonus: int | None = None
    number: int = 0  # item_budget_variant.tier: the tier's step= (0 Normal, 1 Heroic, 2.. empowered)
    max_durability: int | None = None  # MaxDurability of a minted tier (None: keep the row's); see the docstring
    vendor_price: tuple[int, int] | None = None  # (SellPrice, BuyPrice) to write (None: keep the row's); IV9
    budget_source: str = ""  # where budget_mult / dps_delta came from (declared, a role cell, live, default)
    # IV10 (lib/item_spell_copies.py): this tier's own spells, the declaration's with each `scale=` spell swapped for
    # the tier's copy. None: the declaration's spells as they are.
    spells: tuple | None = None
    # Weapon scaling WS0b (lib/weapon_spell_power.py): the item's spell power multiplier m (declared, else the role
    # default), the same on every tier; 0 on a non-weapon.
    spell_power_mult: float = 0.0

    @property
    def writes_label(self) -> bool:
        """Heroic tiers get the client's own line from flag 0x8, so no label table entry (IV4); a `label=None` tier
        has no line at all (quest reward itemization ruling 20)."""
        return not self.heroic_flag and self.label is not None


@dataclass
class ResolvedItem:
    decl: items_dsl.ItemDecl
    source_row: dict  # the stock row of a base= item; {} for a new item (its row is defaults + like + columns)
    like_columns: dict  # LIKE_COLUMNS copied from like= (empty for base= items)
    inventory_type: int
    item_class: int
    subclass: int
    sockets: tuple[int, ...]  # the item's socket colors (a `tier(sockets=False)` tier carries none)
    tiers: list[ResolvedTier] = field(default_factory=list)


@dataclass
class ItemExpansion:
    items: list[ResolvedItem] = field(default_factory=list)
    ladders: dict[str, items_dsl.Ladder] = field(default_factory=dict)
    assignment: item_ids.Assignment | None = None
    lock_appended: list[str] = field(default_factory=list)
    lock_text: str = ""
    cells_lock_appended: list[str] = field(default_factory=list)  # new frozen role cells (CELLS_LOCK_PATH)
    cells_lock_text: str = ""
    errors: list[str] = field(default_factory=list)
    warnings: list[str] = field(default_factory=list)
    notes: list[str] = field(default_factory=list)
    tables: dict | None = None  # the itemization tables the tiers were resolved against (None: no item declared)
    catalog: dict | None = None  # their shape catalog
    physical_cells: object = None  # weapon_spell_power.PhysicalCells of this run (LS4), for the undeclared weapons

    @property
    def minted(self) -> list[tuple[int, str, str]]:
        return self.assignment.minted if self.assignment else []


# ---------------------------------------------------------------------------------------------------------------------
# Shapes and curves


def _shape_index(catalog: dict) -> dict[str, dict]:
    return {shape["name"]: shape for shape in catalog.values()}


def _find_shape(where: str, name: str | int, kind: int, index: dict, errors: list[str]) -> dict | None:
    """The shape `name` names: an `item_shape.name`, or its `shape_id` (an int)."""
    _, shapes = _item_lib()
    if isinstance(name, int):
        shape = next((s for s in index.values() if s["shape_id"] == name), None)
        if shape is None:
            errors.append(f"{where}: no item_shape with shape_id {name}")
            return None
    else:
        shape = index.get(name)
    if shape is None:
        import difflib  # noqa: PLC0415

        close = difflib.get_close_matches(name, list(index), n=3)
        errors.append(f"{where}: no item_shape named {name!r}" + (f" (did you mean {close}?)" if close else ""))
        return None
    if shape["kind"] != kind:
        want = "primary" if kind == shapes.KIND_PRIMARY else "secondary"
        errors.append(f"{where}: item_shape {name!r} is not a {want} shape")
        return None
    return shape


def _baselines(tables: dict, ilvl: int, quality: int, inv_type: int, item_class: int, subclass: int) -> dict:
    """The tier's off-budget baselines, as `compute_breakdown` derives them (None where the item has none)."""
    budget, _ = _item_lib()
    out = {"stamina": None, "armor": None, "dps": None, "block": None}
    slot = tables["item_slot_mult"].get((inv_type,))
    qual = tables["item_quality_mult"].get((quality,))
    stamina = tables["item_stamina_curve"].get((ilvl,))
    if slot and qual and stamina:
        out["stamina"] = budget._round(stamina["stamina"] * slot["mult"] * qual["mult"])
    if item_class == ITEM_CLASS_ARMOR:
        curve = tables["item_armor_curve"].get((ilvl, subclass))
        armor_slot = tables["item_armor_slot_mult"].get((inv_type,))
        armor_qual = tables["item_armor_quality_mult"].get((quality,))
        if curve and armor_slot and armor_qual:
            out["armor"] = budget._round(curve["armor"] * armor_slot["mult"] * armor_qual["mult"])
        if subclass == ARMOR_SUBCLASS_SHIELD:
            block = tables["item_block_value_curve"].get((ilvl, quality))
            if block:
                out["block"] = budget._round(block["block_value"])
    if item_class == ITEM_CLASS_WEAPON:
        single = int(inv_type in budget.SINGLE_SLOT_INV_TYPES)
        dps = tables["item_weapon_dps_curve"].get((ilvl, quality, single))
        if dps:
            out["dps"] = float(dps["dps"])
    return out


def _curve_problems(tables: dict, ilvl: int, quality: int, inv_type: int, item_class: int, subclass: int,
                    sockets: int) -> list[str]:
    budget, _ = _item_lib()
    missing = []
    if (ilvl,) not in tables["item_budget_curve"]:
        missing.append(f"item_budget_curve has no ilvl {ilvl}")
    if (ilvl,) not in tables["item_stamina_curve"]:
        missing.append(f"item_stamina_curve has no ilvl {ilvl}")
    if (quality,) not in tables["item_quality_mult"]:
        missing.append(f"item_quality_mult has no Quality {quality}")
    if item_class == ITEM_CLASS_ARMOR and subclass in ARMOR_CURVE_SUBCLASSES:
        if (ilvl, subclass) not in tables["item_armor_curve"]:
            missing.append(f"item_armor_curve has no (ilvl {ilvl}, armor_class {subclass})")
        if (quality,) not in tables["item_armor_quality_mult"]:
            missing.append(f"item_armor_quality_mult has no Quality {quality}")
        if subclass == ARMOR_SUBCLASS_SHIELD and (ilvl, quality) not in tables["item_block_value_curve"]:
            missing.append(f"item_block_value_curve has no (ilvl {ilvl}, Quality {quality})")
    if item_class == ITEM_CLASS_WEAPON:
        single = int(inv_type in budget.SINGLE_SLOT_INV_TYPES)
        if (ilvl, quality, single) not in tables["item_weapon_dps_curve"]:
            missing.append(f"item_weapon_dps_curve has no (ilvl {ilvl}, Quality {quality}, single slot {single})")
    if sockets and (ilvl,) not in tables["item_gem_value_curve"]:
        missing.append(f"item_gem_value_curve has no ilvl {ilvl}")
    return missing


def _bucket(ilvl: int) -> int | None:
    return next((i for i, (low, high) in enumerate(ROLE_CELL_BUCKETS) if low <= ilvl <= high), None)


def solo_secondary(secondary: dict | None, primary: dict | None, catalog: dict) -> dict | None:
    """The one-stat secondary shape of `secondary`'s lead (rank 1) stat whose rules pass against `primary`'s stat set
    (HANDOFF 1.5), or None when there is none. `secondary` itself when it is already that shape; else the lowest shape
    id (MP5 47 / 79 and Dodge 54 / 80 each have two Solo shapes, told apart by their rules)."""
    _, shapes = _item_lib()
    if secondary is None or not secondary["stats"]:
        return None
    lead = secondary["stats"][0]
    primary_stats = set(primary["stats"]) if primary else set()
    solos = [s for _, s in sorted(catalog.items())
             if s["kind"] == shapes.KIND_SECONDARY and s["stats"] == [lead]
             and shapes.rules_satisfied(s, primary_stats)]
    if not solos:
        return None
    return next((s for s in solos if s["shape_id"] == secondary["shape_id"]), solos[0])


def apply_solo_secondary(itemization: dict, quality: int, catalog: dict) -> str | None:
    """HANDOFF 1.5 on one tier's `item_itemization` values, in place: a Rare / Epic tier with a primary, a secondary
    shape and primary_share 10000 gets primary_share 8000 and the Solo shape of its secondary's lead stat. Returns
    None when nothing needed to change or it was changed, else the reason a Solo shape could not be used (the row is
    left as it is: reported, not forced)."""
    if quality not in SOLO_QUALITIES or _int(itemization.get("primary_share")) != 10000:
        return None
    primary = catalog.get(_int(itemization.get("primary_shape_id")))
    secondary = catalog.get(_int(itemization.get("secondary_shape_id")))
    if primary is None or not primary["stats"] or secondary is None or not secondary["stats"]:
        return None  # no primary (a jewelry-style row) or no secondary shape: nothing to share
    solo = solo_secondary(secondary, primary, catalog)
    if solo is None:
        return (f"no Solo shape for the lead stat {secondary['stats'][0]} of secondary shape {secondary['name']!r} "
                f"goes with primary {primary['name']!r}")
    itemization["primary_share"] = SOLO_PRIMARY_SHARE
    itemization["secondary_shape_id"] = solo["shape_id"]
    return None


def shape_role(primary: dict | None, secondary: dict | None) -> str:
    """The weapon role of a (primary, secondary) shape pair, as the stock conversion classified it: tank when the
    secondary carries Defense / Dodge / Parry / Block, caster when the primary leads with Intellect / Spirit / Spell
    Power, else physical (a primary-less item too)."""
    if secondary is not None and TANK_STATS & set(secondary["stats"]):
        return "tank"
    if primary is not None and primary["stats"] and primary["stats"][0] in CASTER_LEAD_STATS:
        return "caster"
    return "physical"


@dataclass
class RoleCells:
    """Live (budget_mult, dps fraction) samples of the weapon-tier items, keyed (role, InventoryType, Quality,
    bucket). `lookup` gives the medians of the most specific cell with enough samples (see the module docstring)."""

    samples: dict = field(default_factory=dict)

    def add(self, role: str, inv_type: int, quality: int, ilvl: int, mult: float, dps_fraction: float | None):
        self.samples.setdefault((role, inv_type, quality, _bucket(ilvl)), []).append((mult, dps_fraction))

    def lookup(self, role: str, inv_type: int, quality: int, ilvl: int) -> tuple[float, float, str] | None:
        """(median budget_mult, median dps fraction, which cell) or None when no cell has enough samples."""
        bucket = _bucket(ilvl)
        for want_quality, want_bucket in ((quality, bucket), (None, bucket), (quality, None), (None, None)):
            values = [
                v for (r, inv, q, b), vs in self.samples.items() for v in vs
                if r == role and inv == inv_type and (want_quality is None or q == want_quality)
                and (want_bucket is None or b == want_bucket)
            ]
            if len(values) < ROLE_CELL_MIN_SAMPLES:
                continue
            mult = round(statistics.median(v[0] for v in values), 4)
            fractions = [v[1] for v in values if v[1] is not None]
            fraction = round(statistics.median(fractions), 4) if fractions else 0.0
            span = "" if want_bucket is None else "-".join(map(str, ROLE_CELL_BUCKETS[want_bucket]))
            where = (f"{role} InventoryType {inv_type}" + (f" Quality {want_quality}" if want_quality is not None
                                                            else "") + (f" ilvl {span}" if span else ""))
            return mult, fraction, f"{where} ({len(values)} live items)"
        return None


CELLS_LOCK_HEADER = """\
# Frozen weapon-tier role cells (item-variants R-W1 S2; lib/item_variants.py FrozenRoleCells): the budget_mult and
# weapon DPS fraction (dps_delta / baseline DPS) a weapon-tier item takes when it declares neither, per
# (role, InventoryType, Quality, item level bucket), frozen the first time any declaration asks for the cell.
#   <role> <InventoryType> <Quality> <bucket> <budget_mult> <dps fraction>   # <the live cell it came from> <date>
#   <role> <InventoryType> <Quality> <bucket> none                           # no live cell: the plain default
# <bucket> is the stock conversion's item level bucket (1-59, 60-100, 101-200, 201-300) or "any".
# Append-only: a full generate.py run appends the cells it resolved for the first time; never edit or delete a line
# (every item of the cell would change: retune one item through its declaration instead).
"""
_CELL_LINE_FIELDS = 6


class CellsLockError(ValueError):
    pass


def _bucket_text(bucket: int | None) -> str:
    return "any" if bucket is None else "-".join(map(str, ROLE_CELL_BUCKETS[bucket]))


def parse_cells_lock(text: str) -> dict:
    """{(role, InventoryType, Quality, bucket): (budget_mult, dps fraction, where) or None}; raises CellsLockError."""
    buckets = {_bucket_text(b): b for b in (None, *range(len(ROLE_CELL_BUCKETS)))}
    cells: dict = {}
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.split("#", 1)[0].split()
        if not line:
            continue
        where = f"{CELLS_LOCK_PATH.name} line {number}"
        try:
            role, inv_type, quality, bucket = line[0], int(line[1]), int(line[2]), buckets[line[3]]
            if line[4:] == ["none"]:
                value = None
            elif len(line) == _CELL_LINE_FIELDS:
                value = (float(line[4]), float(line[5]), raw.split("#", 1)[1].strip() if "#" in raw else "")
            else:
                raise ValueError
        except (IndexError, KeyError, ValueError):
            raise CellsLockError(f"{where}: malformed cell line {raw.strip()!r}") from None
        if role not in ("physical", "caster", "tank"):
            raise CellsLockError(f"{where}: unknown role {role!r}")
        key = (role, inv_type, quality, bucket)
        if key in cells:
            raise CellsLockError(f"{where}: cell {' '.join(line[:4])} is already frozen above")
        cells[key] = value
    return cells


@dataclass
class FrozenRoleCells:
    """`RoleCells.lookup` through the frozen cells lock: a recorded cell answers from the lock, an unrecorded one
    from the live sample and is queued for appending (`appended`)."""

    live: RoleCells
    frozen: dict = field(default_factory=dict)
    today: str = ""
    appended: dict = field(default_factory=dict)  # key -> lock line
    physical: object = None  # weapon_spell_power.PhysicalCells (LS4: the physical cells caster weapons read), or None

    def lookup(self, role: str, inv_type: int, quality: int, ilvl: int) -> tuple[float, float, str] | None:
        key = (role, inv_type, quality, _bucket(ilvl))
        if key in self.frozen:
            value = self.frozen[key]
            return None if value is None else (value[0], value[1], f"{value[2] or 'frozen'} (frozen)")
        value = self.live.lookup(role, inv_type, quality, ilvl)
        self.frozen[key] = value
        head = f"{role} {inv_type} {quality} {_bucket_text(key[3])}"
        self.appended[key] = (f"{head} none" if value is None
                              else f"{head} {value[0]:.4f} {value[1]:.4f}  # {value[2]} {self.today}".rstrip())
        return value

    def lines(self) -> list[str]:
        return [self.appended[k] for k in sorted(self.appended, key=lambda k: (k[0], k[1], k[2], _bucket_text(k[3])))]


def render_cells_lock(current: str, appended: list[str]) -> str:
    text = current if current.strip() else CELLS_LOCK_HEADER
    if not appended:
        return text
    return text + ("" if text.endswith("\n") else "\n") + "".join(f"{line}\n" for line in appended)


def build_role_cells(tables: dict, catalog: dict, live_rows: dict[int, dict], excluded) -> RoleCells:
    """The `RoleCells` of every live itemized weapon-tier item whose entry `excluded(entry)` does not leave out."""
    cells = RoleCells()
    for (entry,), row in tables["item_itemization"].items():
        item = live_rows.get(int(entry))
        if item is None or excluded(int(entry)):
            continue
        inv_type = _int(item.get("InventoryType"))
        if inv_type not in WEAPON_TIER_INV_TYPES:
            continue
        ilvl, quality = _int(item.get("ItemLevel")), _int(item.get("Quality"))
        role = shape_role(catalog.get(_int(row.get("primary_shape_id"))),
                          catalog.get(_int(row.get("secondary_shape_id"))))
        base = _baselines(tables, ilvl, quality, inv_type, _int(item.get("class")), _int(item.get("subclass")))
        fraction = float(row.get("dps_delta") or 0) / base["dps"] if base["dps"] else None
        cells.add(role, inv_type, quality, ilvl, float(row.get("budget_mult") or 0), fraction)
    return cells


@dataclass
class DurabilityIndex:
    """Live `MaxDurability` by (class, subclass, InventoryType, Quality): `[(ilvl, durability), ...]`."""

    rows: dict = field(default_factory=dict)

    def lookup(self, item_class: int, subclass: int, inv_type: int, quality: int, ilvl: int) -> int | None:
        values = self.rows.get((item_class, subclass, inv_type, quality), [])
        for window in DURABILITY_WINDOWS:
            near = [d for level, d in values if window is None or abs(level - ilvl) <= window]
            if len(near) >= DURABILITY_MIN_SAMPLES:
                return int(statistics.median_low(near))
        return None


def build_durability_index(live_rows: dict[int, dict], excluded) -> DurabilityIndex:
    index = DurabilityIndex()
    for entry, row in live_rows.items():
        if excluded(int(entry)):
            continue
        key = (_int(row.get("class")), _int(row.get("subclass")), _int(row.get("InventoryType")),
               _int(row.get("Quality")))
        index.rows.setdefault(key, []).append((_int(row.get("ItemLevel")), _int(row.get("MaxDurability"))))
    return index


@dataclass
class PriceIndex:
    """Live vendor prices by (class, subclass, InventoryType, Quality): `[(ilvl, SellPrice, BuyPrice), ...]`, only
    rows that sell for something."""

    rows: dict = field(default_factory=dict)

    def lookup(self, item_class: int, subclass: int, inv_type: int, quality: int,
               ilvl: int) -> tuple[int, int] | None:
        keys = {"slot": (item_class, subclass, inv_type, quality), "type": (item_class, None, inv_type, quality),
                "any": (item_class, None, inv_type, None)}
        for key, window in PRICE_SEARCH:
            near = sorted((sell, buy) for level, sell, buy in self.rows.get(keys[key], [])
                          if window is None or abs(level - ilvl) <= window)
            if len(near) >= PRICE_MIN_SAMPLES:
                return near[(len(near) - 1) // 2]  # median_low by SellPrice, with that row's own BuyPrice
        return None


def build_price_index(live_rows: dict[int, dict], excluded) -> PriceIndex:
    index = PriceIndex()
    for entry, row in live_rows.items():
        sell = _int(row.get("SellPrice"))
        if excluded(int(entry)) or sell <= 0:
            continue
        item_class, inv_type, quality = _int(row.get("class")), _int(row.get("InventoryType")), _int(row.get("Quality"))
        sample = (_int(row.get("ItemLevel")), sell, _int(row.get("BuyPrice")))
        for key in ((item_class, _int(row.get("subclass")), inv_type, quality), (item_class, None, inv_type, quality),
                    (item_class, None, inv_type, None)):
            index.rows.setdefault(key, []).append(sample)
    return index


def _scaled(fraction: float, baseline) -> float:
    return fraction * baseline if baseline else 0.0


FREE_DPS_MULT_DIGITS = 6  # item_itemization.budget_mult is a FLOAT column (~7 significant digits)


def _free_dps_mult(stand_in: dict, itemization: dict, cell_fraction: float, baseline_dps, tables: dict,
                   catalog: dict) -> float:
    """`budget_mult` for a `free_dps=True` tier: the integer budget of the role-cell version (its `dps_delta` the
    cell's fraction of `baseline_dps`) plus the DPS the declared `dps_delta` adds over it, times
    `item_weapon_dps_cost`, so the effective budget after the DPS is paid for (ItemBudget.cpp: `lround(curve * slot *
    quality * budget_mult * set discount - socket costs) - dps_delta * cost`) matches the role-cell version's. The
    new budget is an integer where the cut version's effective budget carries the cut's fraction, so the integer
    budgets either side of it are tried (nearest first) and the first whose stat line equals the role-cell version's
    wins; when neither does, the nearest (a stat line can then move one point between two stats)."""
    budget, _ = _item_lib()
    cell_delta = round(_scaled(cell_fraction, baseline_dps), 4)
    cut = budget.compute_breakdown(stand_in, {"entry": stand_in["entry"], **itemization, "dps_delta": cell_delta},
                                   tables, catalog)
    cost_row = tables["item_weapon_dps_cost"].get((1,))
    cost = cost_row["cost"] if cost_row else 1.0
    exact = cut["budget"] + (itemization["dps_delta"] - cell_delta) * cost
    scale = (tables["item_budget_curve"][(cut["item_level"],)]["budget"] * cut["slot_mult"] * cut["quality_mult"]
             * cut["set_discount"])

    def stat_line(b: dict) -> list:
        return [(a["stat_type"], a["rounded"]) for a in b["allocations"]] + [b["final_stamina"]]

    want = stat_line(cut)
    nearest = budget._round(exact)
    # Nearest first (lround's half-up on an x.5 tie): the fallback keeps the cut version's total budget.
    candidates = sorted({nearest, math.floor(exact), math.ceil(exact)}, key=lambda t: (abs(t - exact), t != nearest))
    mults = []
    for target in candidates:
        # Aimed at the integer budget exactly (an x.5 left to the float32 multiplier could round either way).
        mult = round((target + cut["socket_budget_cost"] + cut["socket_bonus_value"]) / scale, FREE_DPS_MULT_DIGITS)
        mults.append(mult)
        free = budget.compute_breakdown(stand_in, {"entry": stand_in["entry"], **itemization, "budget_mult": mult},
                                        tables, catalog)
        if stat_line(free) == want:
            return mult
    return mults[0]


def tier_number(ladder: items_dsl.Ladder, spec: items_dsl.Tier) -> int:
    """`item_budget_variant.tier` of `spec`: the tier's explicit `step=` (R1 N1; it used to be derived from the
    position). The numbers mean the same step on every ladder - 0 Normal, 1 Heroic, 2.. the empowered tiers - so
    `empowered_1_hm` is 2 like `empowered_1` and the empowered module looks both up as (base entry, 2). A ladder's
    base tier gets no variant row; a hard mode base (heroic_hm) is step 1."""
    del ladder  # the step is the tier's own; kept in the signature for the callers
    return spec.step


# ---------------------------------------------------------------------------------------------------------------------
# Resolution


def _stock_spell_slots(row: dict) -> int:
    return sum(1 << (n - 1) for n in range(1, SPELL_SLOTS + 1) if _int(row.get(f"spellid_{n}")))


def _resolve_item(
    decl: items_dsl.ItemDecl, live_rows: dict[int, dict], tables: dict, catalog: dict, shape_index: dict,
    columns: tuple[str, ...], errors: list[str], warnings: list[str],
    role_cells: RoleCells | FrozenRoleCells | None = None, durability: DurabilityIndex | None = None,
    spell_power_k: dict | None = None, prices: PriceIndex | None = None,
    pick: socket_picks.SocketPick | None = None,
) -> tuple[ResolvedItem, list[dict]] | None:
    """The item-level checks and the per-tier plan (entries are filled in later). Returns None when a check failed
    in a way that stops the tier plan (the errors say why)."""
    budget, shapes = _item_lib()
    where = decl.where
    start = len(errors)
    unknown = sorted(c for c in dict(decl.columns) if c not in columns)
    for tier_name, cols in decl.overrides:
        unknown += sorted(f"{c} (overrides[{tier_name!r}])" for c, _ in cols if c not in columns)
    if unknown:
        errors.append(f"{where}: no such item_template column(s): {', '.join(unknown)}")
    if decl.base is not None:
        source_row = live_rows.get(decl.base)
        if source_row is None:
            errors.append(f"{where}: base={decl.base} has no live item_template row (base dump plus migrations)")
            return None
        like_columns = {}
        # A column the declaration sets itself (columns=, every tier) is what the tiers carry, not the stock value.
        declared = dict(decl.columns)
        effective = {c: declared.get(c, source_row.get(c)) for c in INHERITED_WARN_COLUMNS}
        # A unique-equipped item gets its own ItemLimitCategory on every tier (lib/item_limits.py), whatever the stock
        # row (or an earlier run's row) carries.
        if decl.unique_equip is not None:
            unique = decl.unique_equip
        elif decl.spells is not None:
            unique = bool(decl.spells)
        else:
            unique = decl.keep_spells and any(source_row.get(f"spellid_{n}") for n in range(1, 6))
        if unique:
            effective["ItemLimitCategory"] = None
        inherited = [c for c in INHERITED_WARN_COLUMNS if effective[c] not in (None, "", 0, "0", 0.0)]
        # Only a ladder with tiers above the stock one mints copies (a one-tier ladder, quest_reward, mints none).
        if inherited and sum(not t.deferred for t in decl.ladder.tiers) > 1:
            warnings.append(
                f"{where}: base={decl.base} carries {', '.join(f'{c}={effective[c]!r}' for c in inherited)}; every "
                f"minted tier copies it unchanged (the budget neither prices nor scales it) - override it per tier "
                f"if that is wrong"
            )
    else:
        like_row = {}
        if decl.like is not None:
            like_row = live_rows.get(decl.like)
            if like_row is None:
                errors.append(f"{where}: like={decl.like} has no live item_template row")
                return None
        like_columns = {c: like_row[c] for c in items_dsl.LIKE_COLUMNS if c in like_row}
        source_row = {}  # a new item copies only LIKE_COLUMNS (not the like= item's set, spells or sockets)
    explicit = dict(decl.columns)
    if decl.suffix_pool is not None:
        explicit["RandomSuffix"] = decl.suffix_pool  # every tier rolls from the pool (crafting rework C7)
    look = {**source_row, **like_columns, **explicit}
    if decl.base is None:
        missing = [c for c in REQUIRED_NEW_COLUMNS if c not in like_columns and c not in explicit]
        if missing:
            errors.append(f"{where}: a new item needs like=<stock entry> or the column(s) {', '.join(missing)}")
            return None
    inv_type, item_class = _int(look.get("InventoryType")), _int(look.get("class"))
    subclass = _int(look.get("subclass"))
    sockets = decl.sockets or ()  # never the live row's: lib/item_emit.py `_tier_row`

    if (inv_type,) not in tables["item_slot_mult"]:
        errors.append(f"{where}: InventoryType {inv_type} has no item_slot_mult row, so the slot is not budgetable")
    curved = item_class == ITEM_CLASS_ARMOR and subclass in ARMOR_CURVE_SUBCLASSES
    if curved:
        has_curve = any(k[1] == subclass for k in tables["item_armor_curve"])
        if not has_curve or (inv_type,) not in tables["item_armor_slot_mult"]:
            what = "a shield" if subclass == ARMOR_SUBCLASS_SHIELD else f"armor subclass {subclass}"
            errors.append(
                f"{where}: {what} in InventoryType {inv_type} has no armor curve (item_armor_curve armor_class "
                f"{subclass} / item_armor_slot_mult {inv_type})"
                + (" - shields wait for IV0b's shield armor curve" if subclass == ARMOR_SUBCLASS_SHIELD else "")
            )
        if "armor" in explicit or any("armor" in dict(cols) for _, cols in decl.overrides):
            errors.append(f"{where}: armor comes from the armor curve on this slot and cannot be passed")
    if decl.extra_armor and not curved:
        errors.append(f"{where}: extra_armor= needs a slot with an armor curve")
    if decl.extra_dps and item_class != ITEM_CLASS_WEAPON:
        errors.append(f"{where}: extra_dps= needs a weapon")
    if decl.tier_extra_dps and item_class != ITEM_CLASS_WEAPON:
        errors.append(f"{where}: tier_extra_dps= needs a weapon")
    if decl.free_dps and item_class != ITEM_CLASS_WEAPON:
        errors.append(f"{where}: free_dps=True needs a weapon")
    weapon_tier = inv_type in WEAPON_TIER_INV_TYPES
    if decl.weapon_role is not None and not weapon_tier:
        errors.append(f"{where}: weapon_role= needs a weapon-tier slot (InventoryType {WEAPON_TIER_INV_TYPES})")
    if decl.extra_block and not (item_class == ITEM_CLASS_ARMOR and subclass == ARMOR_SUBCLASS_SHIELD):
        errors.append(f"{where}: extra_block= needs a shield")
    if decl.weapon_spell_power_mult is not None and item_class != ITEM_CLASS_WEAPON:
        errors.append(f"{where}: weapon_spell_power_mult= needs a weapon (item class {ITEM_CLASS_WEAPON})")

    stock_slots = _stock_spell_slots(source_row) if decl.base is not None else 0
    if decl.keep_spells:
        has_effect = bool(stock_slots)
        absorbed = 0
    elif decl.spells is not None:
        has_effect = bool(decl.spells)
        absorbed = 0
    else:
        has_effect = False
        absorbed = stock_slots

    # The itemization row of the first tier (deltas are fractions until the tier is known).
    live_row = None
    if decl.itemization == "live":
        live_row = tables["item_itemization"].get((decl.base,))
        if live_row is None:
            errors.append(f"{where}: itemization=\"live\" but base={decl.base} has no live item_itemization row")
            return None
        primary_id, secondary_id = _int(live_row["primary_shape_id"]), _int(live_row["secondary_shape_id"])
        share, mult = _int(live_row["primary_share"]), float(live_row["budget_mult"])
        absorbed = _int(live_row["absorbed_spell_slots"])
        role = decl.weapon_role or shape_role(catalog.get(primary_id), catalog.get(secondary_id))
    else:
        primary_name = decl.primary if decl.primary is not None else items_dsl.NULL_PRIMARY_SHAPE
        primary = _find_shape(f"{where} primary", primary_name, shapes.KIND_PRIMARY, shape_index, errors)
        suffix = decl.suffix_pool is not None
        if suffix:
            secondary = None  # no shape: the random suffix carries the secondaries (secondary_shape_id 0)
        elif decl.secondary is not None:
            secondary = _find_shape(f"{where} secondary", decl.secondary, shapes.KIND_SECONDARY, shape_index, errors)
            if primary is not None and secondary is not None and not shapes.rules_satisfied(
                secondary, set(primary["stats"]),
            ):
                errors.append(
                    f"{where}: secondary shape {decl.secondary!r} does not go with primary {primary['name']!r} "
                    f"({shapes.rule_summary(secondary, {})})"
                )
        else:
            secondary = None
            if primary is not None and not suffix:
                secondary = next((
                    s for _, s in sorted(catalog.items())
                    if s["kind"] == shapes.KIND_SECONDARY and shapes.rules_satisfied(s, set(primary["stats"]))
                ), None)
                if secondary is None:
                    errors.append(f"{where}: no secondary shape goes with primary {primary['name']!r}")
        if primary is None or (secondary is None and not suffix):
            return None
        primary_id = primary["shape_id"]
        secondary_id = items_dsl.SUFFIX_SECONDARY_SHAPE_ID if suffix else secondary["shape_id"]
        role = decl.weapon_role or shape_role(primary, secondary)
        if decl.primary_share is not None:
            share = decl.primary_share
        elif decl.primary is None:
            share = 0
        elif suffix:
            share = items_dsl.DEFAULT_SHARE_BOTH
        elif decl.secondary is None:
            share = 10000
        else:
            share = items_dsl.DEFAULT_SHARE_BOTH
        mult = decl.budget_mult  # None: per tier, the role cell (weapon-tier slot) or the plain default
    if len(errors) > start:
        return None
    # Weapon scaling WS0b: m from the role as the shapes declare it (before the materializer strips Spell Power), so a
    # Spell Power lead weapon stays a caster weapon.
    spell_power_mult = (weapon_spell_power.resolve_mult(decl.weapon_spell_power_mult, role)
                        if item_class == ITEM_CLASS_WEAPON else 0.0)

    # Tier levels, per item: the first tier takes the item's (or the stock row's) own.
    plans = []
    first = decl.ladder.tiers[0]
    for spec in decl.ladder.tiers:
        if spec.explicit:
            ilvl, quality, required = spec.ilvl, spec.quality, spec.required_level
        elif decl.base is not None:
            ilvl = decl.ilvl if decl.ilvl is not None else _int(source_row.get("ItemLevel"))
            quality = decl.quality if decl.quality is not None else _int(source_row.get("Quality"))
            required = (decl.required_level if decl.required_level is not None
                        else _int(source_row.get("RequiredLevel")))
        else:
            ilvl = decl.ilvl
            quality = decl.quality if decl.quality is not None else int(items_dsl.Quality.RARE)
            required = (decl.required_level if decl.required_level is not None
                        else max(1, ilvl - items_dsl.NEW_ITEM_LEVEL_GAP))
        plans.append({"spec": spec, "ilvl": ilvl, "quality": quality, "required": required,
                      "first": spec is first})
    for low, high in zip(plans, plans[1:]):
        if high["ilvl"] <= low["ilvl"]:
            errors.append(
                f"{where}: tier {high['spec'].name!r} (ilvl {high['ilvl']}) does not rise above tier "
                f"{low['spec'].name!r} (ilvl {low['ilvl']}); the ladder's levels must strictly increase"
            )
        if high["quality"] < low["quality"]:
            warnings.append(
                f"{where}: tier {high['spec'].name!r} lowers the quality ({low['quality']} -> {high['quality']})"
            )
    for plan in plans:
        # The sockets each tier carries: its socket pick's, else the item's on a tier that takes sockets.
        plan["sockets"], plan["bonus"] = (
            pick.tier_sockets(decl, plan["spec"].step, plan["ilvl"]) if pick is not None
            else (tuple(sockets) if plan["spec"].sockets else (), None))
        if plan["spec"].deferred:
            continue
        for problem in _curve_problems(tables, plan["ilvl"], plan["quality"], inv_type, item_class, subclass,
                                       len(plan["sockets"])):
            errors.append(f"{where} tier {plan['spec'].name!r}: {problem}")
    if len(errors) > start:
        return None

    # A taken-over stock item keeps its live armor_delta on its own (first) tier unless extra_armor= is declared:
    # IV0b pins every itemized stock shield to its stock armor that way, and a 0 here would retune it to the curve.
    # The minted tiers above take the curve (armor_delta 0, or extra_armor= scaled).
    stock_armor_delta = None
    if decl.base is not None and live_row is None and not decl.extra_armor:
        stock_row = tables["item_itemization"].get((decl.base,))
        if stock_row is not None:
            stock_armor_delta = _int(stock_row.get("armor_delta"))
    # Fractions of each delta: declared, or (live) the first tier's absolute delta over its baseline.
    fractions = {"stamina": decl.extra_stamina, "armor": decl.extra_armor, "dps": decl.extra_dps,
                 "block": decl.extra_block}  # dps None: per tier, the role cell's
    if live_row is not None:
        first_base = _baselines(tables, plans[0]["ilvl"], plans[0]["quality"], inv_type, item_class, subclass)
        for name, column in (("stamina", "stamina_delta"), ("armor", "armor_delta"), ("dps", "dps_delta"),
                             ("block", "block_value_delta")):
            fractions[name] = float(live_row[column]) / first_base[name] if first_base[name] else 0.0
    resolved = ResolvedItem(
        decl=decl, source_row=source_row, like_columns=like_columns, inventory_type=inv_type,
        item_class=item_class, subclass=subclass, sockets=tuple(sockets),
    )
    tier_plans = []
    previous_cell = None  # (tier name, cell) of the tier below when its budget_mult came from a role cell
    # LS4 (weapon_spell_power.py): a weapon whose DPS feeds spell power takes the physical role cell and no DPS credit;
    # a bow, gun or crossbow takes no DPS credit. A declared budget_mult= / extra_dps= wins.
    physical = getattr(role_cells, "physical", None)
    caster_rule = (weapon_tier and physical is not None
                   and weapon_spell_power.takes_physical_budget(item_class, inv_type, spell_power_mult, spell_power_k))
    hunter_rule = weapon_spell_power.is_hunter_ranged(item_class, subclass, inv_type)
    for plan in plans:
        spec = plan["spec"]
        if spec.deferred:
            continue
        base = _baselines(tables, plan["ilvl"], plan["quality"], inv_type, item_class, subclass)
        cell = None
        if caster_rule:
            found = physical.lookup(inv_type, plan["quality"], plan["ilvl"])
            if found is None:
                errors.append(f"{where} tier {spec.name!r}: no physical role cell for InventoryType {inv_type}, not "
                              f"even by fallback (a caster weapon takes the physical stat budget)")
                continue
            cell = (found[0], 0.0, f"physical {found[1]}, DPS 0")
        elif weapon_tier and role_cells is not None:
            cell = role_cells.lookup(role, inv_type, plan["quality"], plan["ilvl"])
        # Whether this tier's budget_mult comes from the cell (below): a live item's higher tiers, or no declared one.
        from_cell = cell is not None and (not plan["first"] if live_row is not None else mult is None)
        if from_cell and previous_cell is not None and previous_cell[1][0] > 0:
            step = cell[0] / previous_cell[1][0]
            if step > ROLE_CELL_MAX_STEP:
                errors.append(
                    f"{where} tier {spec.name!r}: its role cell's budget_mult {cell[0]} ({cell[2]}) is {step:.2f}x "
                    f"tier {previous_cell[0]!r}'s {previous_cell[1][0]} ({previous_cell[1][2]}), over the "
                    f"{ROLE_CELL_MAX_STEP}x a ladder step may take (an item level bucket artifact); declare "
                    f"budget_mult= (e.g. the lower cell, times 0.7 with an effect)"
                )
        previous_cell = (spec.name, cell) if from_cell else None
        if live_row is not None and plan["first"]:
            itemization = {c: live_row.get(c, 0) for c in ITEMIZATION_COLUMNS}
            source = "live row"
            if caster_rule and decl.budget_mult is None:
                itemization["budget_mult"], source = cell[0], f"live row, {cell[2]}"
            if (caster_rule or hunter_rule) and decl.extra_dps is None:
                itemization["dps_delta"] = 0.0
        else:
            tier_mult, dps_fraction, source = mult, fractions["dps"], "declared"
            if live_row is not None:
                tier_mult, source = (cell[0], f"role cell {cell[2]}, live DPS") if cell else (mult, "live row")
            elif tier_mult is None:
                if cell is not None:
                    effect = items_dsl.EFFECT_BUDGET_MULT if has_effect else 1.0
                    tier_mult, source = round(cell[0] * effect, 4), f"role cell {cell[2]}"
                else:
                    tier_mult = items_dsl.EFFECT_BUDGET_MULT if has_effect else 1.0
                    source = "default"
            if dps_fraction is None:
                dps_fraction = cell[1] if cell is not None and item_class == ITEM_CLASS_WEAPON else 0.0
            if (caster_rule or hunter_rule) and decl.extra_dps is None:
                dps_fraction = 0.0
            if (tier_dps := decl.tier_dps(spec.name)) is not None:
                dps_fraction, source = tier_dps, f"{source}, tier DPS {tier_dps}"  # a declared tier fraction wins
            itemization = {
                "budget_mult": tier_mult,
                "stamina_delta": budget._round(_scaled(fractions["stamina"], base["stamina"])),
                "dps_delta": round(_scaled(dps_fraction, base["dps"]), 4),
                "absorbed_spell_slots": absorbed,
                "armor_delta": budget._round(_scaled(fractions["armor"], base["armor"])),
                "primary_shape_id": primary_id,
                "secondary_shape_id": secondary_id,
                "primary_share": share,
                "block_value_delta": budget._round(_scaled(fractions["block"], base["block"])),
            }
            if plan["first"] and stock_armor_delta is not None:
                itemization["armor_delta"] = stock_armor_delta
        # Level 60 stat curve LS2: a Rare / Epic tier that would carry no secondary budget gets one Solo secondary,
        # unless the declaration opts out (`primary_only=True`: primary_share 10000 on every tier).
        if not decl.primary_only and (problem := apply_solo_secondary(itemization, plan["quality"], catalog)):
            warnings.append(f"{where} tier {spec.name!r}: primary_share 10000 kept, {problem}")
        # Weapon scaling WS0b/WS0c: the generator owns the column on every tier, the live first tier included, at any
        # item level (user ruling 2026-11-20: no item level limit).
        itemization["spell_power_per_dps"] = weapon_spell_power.coefficient(
            item_class, inv_type, spell_power_mult, spell_power_k)
        tier_columns = {**explicit, **decl.override_columns(spec.name)}
        # The budget must resolve on a stand-in row of this tier (the C++ would skip the item otherwise).
        stand_in = {**look, **tier_columns, "entry": decl.base or 0, "ItemLevel": plan["ilvl"],
                    "Quality": plan["quality"]}
        for n in range(1, 4):
            stand_in[f"socketColor_{n}"] = plan["sockets"][n - 1] if n <= len(plan["sockets"]) else 0
        try:
            if decl.free_dps and not (live_row is not None and plan["first"]):
                if cell is None:
                    errors.append(
                        f"{where} tier {spec.name!r}: free_dps=True needs a role cell (a weapon-tier slot whose "
                        f"role, InventoryType, Quality and bucket resolve to one)"
                    )
                    continue
                free_mult = _free_dps_mult(stand_in, itemization, cell[1], base["dps"], tables, catalog)
                if not 0 < free_mult <= 2:
                    errors.append(
                        f"{where} tier {spec.name!r}: free_dps=True needs budget_mult {free_mult}, outside (0, 2]"
                    )
                    continue
                itemization["budget_mult"] = free_mult
                source += ", free DPS"
            breakdown = budget.compute_breakdown(stand_in, {"entry": stand_in["entry"], **itemization}, tables,
                                                 catalog)
        except budget.BudgetError as error:
            errors.append(f"{where} tier {spec.name!r}: the budget does not resolve: {error}")
            continue
        max_durability = None
        if not (decl.base is not None and plan["first"]) and "MaxDurability" not in tier_columns:
            if durability is not None:
                max_durability = durability.lookup(item_class, subclass, inv_type, plan["quality"], plan["ilvl"])
            if max_durability is None:
                donor = source_row if decl.base is not None else live_rows.get(decl.like) if decl.like else None
                max_durability = _int(donor.get("MaxDurability")) if donor else None
        vendor_price = None
        stock_tier = decl.base is not None and plan["first"]
        if (prices is not None and not any(c in tier_columns for c in PRICE_COLUMNS)
                and not (stock_tier and _int(source_row.get("SellPrice")) > 0)):
            vendor_price = prices.lookup(item_class, subclass, inv_type, plan["quality"], plan["ilvl"])
            if vendor_price is None and decl.base is None and decl.like:
                donor = live_rows.get(decl.like) or {}
                if _int(donor.get("SellPrice")) > 0:
                    vendor_price = (_int(donor.get("SellPrice")), _int(donor.get("BuyPrice")))
        tier_plans.append({
            "spec": spec, "ilvl": plan["ilvl"], "quality": plan["quality"], "required": plan["required"],
            "first": plan["first"], "itemization": itemization, "columns": tier_columns, "baselines": base,
            "number": tier_number(decl.ladder, spec), "sockets": spec.sockets, "max_durability": max_durability,
            "socket_colors": plan["sockets"] if pick is not None else None, "socket_bonus": plan["bonus"],
            "vendor_price": vendor_price, "budget_source": source, "spell_power_mult": spell_power_mult,
            # The materialized stat lines (stat type -> value, zero lines left out as the materializer does); the live
            # first tier of an itemization="live" item computes from its live row the same way.
            "stats": {a["stat_type"]: a["rounded"] for a in breakdown["allocations"] if a["rounded"]},
        })
    if len(errors) > start:
        return None
    return resolved, tier_plans


def expand(
    declarations: list[dict], *, ids_cfg: dict, live_rows: dict[int, dict], columns: tuple[str, ...],
    items_csv_ids=(), item_template_decl_ids=(), tables_loader=load_itemization_tables,
    item_dbc_ids_loader=None, lock: item_ids.Lock | None = None, lock_path=None,
    today: str | None = None, labels_loader=None, cells_lock_text: str | None = None,
    spell_power_k: dict | None = None, socket_picks_text: str | None = None,
) -> ItemExpansion:
    """Resolves `declarations` (`dsl_classes["item_declarations"]`). `live_rows` are the live item_template rows by
    entry, `columns` its column names; `items_csv_ids` and `item_template_decl_ids` the entries other declarations
    own. `tables_loader` gives (tables, catalog) and runs only when an item is declared; `item_dbc_ids_loader` gives
    the live item_dbc ids a new id must skip (runs only when an id is minted). `lock` defaults to the file.
    `labels_loader` gives the current tooltip label table (`item_labels.read_table`, the default) for the retire
    suggestion of a dropped tier. `cells_lock_text` is the frozen role cells lock; None reads `CELLS_LOCK_PATH` when
    `lock` is None too (the real run), else starts empty (a test passing its own id lock). `spell_power_k` is the
    weapon spell power constant table (None: `weapon_spell_power.K_SP`; tests pass theirs): every tier's
    `spell_power_per_dps` is k_sp(slot) x the item's m (weapon scaling WS0b/WS0c). `socket_picks_text` is the socket
    picks lock (lib/socket_picks.py), defaulted like `cells_lock_text`."""
    out = ItemExpansion()
    if socket_picks_text is None:
        socket_picks_text = (socket_picks.LOCK_PATH.read_text(encoding="utf-8")
                             if lock is None and socket_picks.LOCK_PATH.is_file() else "")
    try:
        picks = socket_picks.parse_lock(socket_picks_text)
    except socket_picks.SocketPickError as error:
        out.errors.append(f"items: {error}")
        return out
    if cells_lock_text is None:
        cells_lock_text = (CELLS_LOCK_PATH.read_text(encoding="utf-8")
                           if lock is None and CELLS_LOCK_PATH.is_file() else "")
    out.cells_lock_text = cells_lock_text
    try:
        frozen_cells = parse_cells_lock(cells_lock_text)
    except CellsLockError as error:
        out.errors.append(f"items: {error}")
        return out
    block = ids_cfg.get(item_ids.LOCK_BLOCK)
    decls = [entry["_decl"] for entry in declarations]
    try:
        if lock is None:
            lock = item_ids.load_lock(lock_path or item_ids.LOCK_PATH, block)
        elif block:
            lock = item_ids.parse_lock(lock.text, block)
    except item_ids.LockError as error:
        out.errors.append(f"items: {error}")
        return out
    if not decls and not lock.lines:
        out.lock_text = lock.text
        return out
    if block is None:
        out.errors.append(f"items: source/ids.yaml has no {item_ids.LOCK_BLOCK} block - minted item ids come from it")
        return out

    # One name per ladder object.
    for decl in decls:
        known = out.ladders.get(decl.ladder.name)
        if known is not None and known != decl.ladder:
            out.errors.append(
                f"item {decl.key!r}: ladder name {decl.ladder.name!r} is used by two different ladders"
            )
        out.ladders.setdefault(decl.ladder.name, decl.ladder)

    # One owner per entry: base= against item_template(), items.csv, other items and the item block.
    item_block = ids_cfg.get("item")
    csv_ids = {int(e) for e in items_csv_ids}
    edited = {int(e) for e in item_template_decl_ids}
    bases: dict[int, str] = {}
    for decl in decls:
        if decl.base is None:
            continue
        if decl.base in edited:
            out.errors.append(f"{decl.where}: base={decl.base} is also edited by item_template({decl.base}, ...); "
                              f"one owner per entry - move those columns into the item() declaration")
        if decl.base in csv_ids:
            out.errors.append(f"{decl.where}: base={decl.base} also has a source/items.csv row; one owner per entry")
        if item_block and item_block["start"] <= decl.base <= item_block["end"]:
            out.errors.append(f"{decl.where}: base={decl.base} is inside the custom item block, not a stock item")
        if decl.base in bases:
            out.errors.append(f"{decl.where}: base={decl.base} is already item {bases[decl.base]!r}'s")
        bases.setdefault(decl.base, decl.key)
    for line in lock.lines:
        if not line.base and (line.entry in csv_ids or line.entry in edited):
            out.errors.append(f"items: minted entry {line.entry} ({line.key} {line.tier}) is also declared by "
                              f"{'source/items.csv' if line.entry in csv_ids else 'item_template()'}")
    unowned = item_ids.unowned_block_entries(lock, live_rows, block)
    if unowned:
        out.errors.append(
            f"items: live item_template row(s) {', '.join(map(str, unowned[:20]))}"
            f"{' ...' if len(unowned) > 20 else ''} sit in the {item_ids.LOCK_BLOCK} block "
            f"({block_text(block)}) but no {item_ids.LOCK_PATH.name} line owns them"
        )

    resolved_items: list[tuple[ResolvedItem, list[dict]]] = []
    if decls:
        tables, catalog = tables_loader()
        out.tables, out.catalog = tables, catalog
        shape_index = _shape_index(catalog)
        # The live samples leave out the custom item blocks and every entry an item owns (declared or locked), so
        # the generator's own rows never feed back into the defaults.
        blocks = [ids_cfg[name] for name in ("item", item_ids.LOCK_BLOCK) if ids_cfg.get(name)]
        owned = {d.base for d in decls if d.base is not None} | {line.entry for line in lock.lines}

        def excluded(entry: int) -> bool:
            return entry in owned or any(in_block(entry, b) for b in blocks)

        role_cells = FrozenRoleCells(build_role_cells(tables, catalog, live_rows, excluded), frozen_cells,
                                     today or datetime.date.today().isoformat())
        # LS4: the physical cells caster weapons take, read from a snapshot of the lock before this run freezes more.
        role_cells.physical = out.physical_cells = weapon_spell_power.PhysicalCells(dict(frozen_cells), role_cells.live)
        durability = build_durability_index(live_rows, excluded)
        prices = build_price_index(live_rows, excluded)
        for decl in decls:
            pick = picks.get(decl.key)
            if pick is not None and (problem := socket_picks.problem(pick, decl)):
                out.errors.append(f"{decl.where}: {problem}")
                continue
            result = _resolve_item(decl, live_rows, tables, catalog, shape_index, columns, out.errors, out.warnings,
                                   role_cells, durability, spell_power_k, prices, pick)
            if result is not None:
                resolved_items.append(result)

    # Ids: every declared, non-deferred tier (also of an item whose checks failed, so the retire guard does not
    # call a merely broken item "removed"; its lines are not appended while the run has errors anyway).
    wanted = []
    for decl in decls:
        first = next((t for t in decl.ladder.tiers if not t.deferred), None)
        for spec in decl.ladder.tiers:
            if spec.deferred:
                continue
            wanted.append(item_ids.Wanted(decl.key, spec.name, decl.base if spec is first else None))
    taken = set(live_rows) | csv_ids | edited
    locked_pairs = lock.by_pair  # a property that builds the dict: once, not once per wanted tier
    needs_mint = any(w.base is None and (w.key, w.tier) not in locked_pairs for w in wanted)
    if needs_mint and item_dbc_ids_loader is not None:
        taken |= set(item_dbc_ids_loader())
    wanted_pairs = {(w.key, w.tier) for w in wanted}
    labels = {}
    if any(line.pair not in wanted_pairs and not line.retired for line in lock.lines):  # a retire suggestion
        if labels_loader is None:
            from . import item_labels  # noqa: PLC0415

            labels_loader = item_labels.read_table
        labels = labels_loader()
    assignment = item_ids.assign(lock, wanted, block, taken, live_rows, today, labels)
    out.assignment = assignment
    out.errors += assignment.errors
    out.notes += assignment.notes

    for resolved, tier_plans in resolved_items:
        decl = resolved.decl
        if any((decl.key, p["spec"].name) not in assignment.entries for p in tier_plans):
            continue
        variant_base = None
        for plan in tier_plans:
            spec = plan["spec"]
            entry = assignment.entries[(decl.key, spec.name)]
            resolved.tiers.append(ResolvedTier(
                key=decl.key, tier=spec.name, label=spec.label, entry=entry,
                stock=decl.base is not None and entry == decl.base, ilvl=plan["ilvl"], quality=plan["quality"],
                required_level=plan["required"], heroic_flag=spec.heroic_flag, variant_base=variant_base,
                itemization=plan["itemization"], columns=plan["columns"], baselines=plan["baselines"],
                number=plan["number"], sockets=plan["sockets"], max_durability=plan["max_durability"],
                budget_source=plan["budget_source"], spell_power_mult=plan["spell_power_mult"],
                vendor_price=plan.get("vendor_price"), socket_colors=plan.get("socket_colors"),
                socket_bonus=plan.get("socket_bonus"),
            ))
            if variant_base is None:
                variant_base = entry
        out.items.append(resolved)

    if out.errors:
        out.lock_text = lock.text
        return out
    if decls:
        out.cells_lock_appended = role_cells.lines()
        out.cells_lock_text = render_cells_lock(out.cells_lock_text, out.cells_lock_appended)
        if out.cells_lock_appended:
            out.notes.append(f"items: {len(out.cells_lock_appended)} new frozen role cell(s) for "
                             f"{CELLS_LOCK_PATH.name} (a full run appends them; commit the file)")
    out.lock_appended = assignment.appended
    out.lock_text = item_ids.lock_text(lock, assignment.appended)
    if assignment.minted or assignment.bases:
        out.notes.append(
            f"items: {len(assignment.minted)} new item id(s) and {len(assignment.bases)} new stock base(s) for "
            f"{item_ids.LOCK_PATH.name} (a full run appends them; commit the file)"
        )
    return out


def summary_notes(expansion: ItemExpansion, check: bool) -> list[str]:
    """What `--check` (every new lock line) or a full run (a count) prints about the ids."""
    if expansion.assignment is None:
        return []
    notes = []
    tiers = sum(len(item.tiers) for item in expansion.items)
    if expansion.items:
        notes.append(f"items: {len(expansion.items)} item(s), {tiers} tier(s) on {len(expansion.ladders)} ladder(s)")
    if check:
        notes += [f"items: would append to {item_ids.LOCK_PATH.name}: {line}" for line in expansion.lock_appended]
        notes += [f"items: would append to {CELLS_LOCK_PATH.name}: {line}" for line in expansion.cells_lock_appended]
    return notes
