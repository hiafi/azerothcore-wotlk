"""
The T1 world boss list items (the gear stage): source/items/world_bosses_t1.py.

Checks:
  - the list: 22 items on the single-tier `world_boss_t1` ladder, keys `wbt1_`, one declaration per stock entry (20
    `base=` items, 2 new), the bosses' counts (Azuregos 10, Lord Kazzak 12), the excluded items (The Eye of Shadow,
    the Right Claw, the Collar) declared by nobody, no other source file owning an entry;
  - the doc's stats: each item's primary and secondaries are the stats docs/dungeons/world-bosses-t1-rework.md ## Loot
    "Final list" names for it (Stamina is everywhere, so it is left out) plus the two ruled differences (gear G6: the
    Demolisher's Versatility, the Left Claw's Cooldown Haste); when the nested docs repo is present, the spec's table
    and the tracker docs/dungeons/raid-loot-t1.md "### T1 world bosses" are parsed and compared with this file's
    tables (names, boss, call, type, slot, stats), the ruled differences listed;
  - the doc's type and slot: the look donor (`like=`) or the stock entry (`base=`) has the class, subclass and
    InventoryType the doc names; Typhoon is retyped to a Two-Hand Staff (class 2, subclass 10, inventory type 17, G5);
  - levels: every item is Epic at item level 66, required level 60, Bind on Pickup (G1); the stock levels are pinned
    from the live rows (15 above 66, five at 66), the 15 re-leveled ones declare `ilvl=66`;
  - the ladder: one tier, Normal, step 0, the green label "Normal" (G2);
  - every shape exists, jewelry carries secondaries only, every Solo secondary is declared, the tank pieces;
  - the two new items: a look donor (20680, 20671), unused by any other source file and by the crafted set data, free
    names, Bind on Pickup, required level 60;
  - the two sockets (G3: red, bonus 3267 and 2874) and their budget cost, nobody else socketed;
  - the kept effects (G8: Haste 21165 on slot 1 of 17112, Eskhandar's Rake 22639 on slot 1 of 18202, both Chance on
    hit) and every other stock spell slot absorbed: no MP5 and no stat Equip spell survives on a materialized row;
  - `unique_equip=False` on both effect items and no limit category (G7), set 261 only on the Left Claw (G9), the
    stock `maxcount` 1 of the Left Claw, the Drape and the Pelt, the dropped resistances;
  - the weapons: the six role cells are already frozen (no cell is appended), the effect and set discounts, Spell Power
    from DPS on the two caster weapons only, the DPS against the stock rows;
  - the materialized rows: every shape stat has a point (the Blackrock gear review's S3).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_world_bosses_t1_items.py
"""

from __future__ import annotations

import re
import sys
import unittest
from dataclasses import dataclass
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl.items import NULL_PRIMARY_SHAPE, Quality, Socket  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

R = Socket.RED
AZUREGOS, KAZZAK = "Azuregos", "Kazzak"
BOSS_COUNT = {AZUREGOS: 10, KAZZAK: 12}
ILVL, REQUIRED_LEVEL = 66, 60

# key -> (boss, stock entry or None for a new item, the spec's stats in the spec's order).
LIST = {
    "wbt1_crystal_adorned_crown": (AZUREGOS, 19132, "Int Crit Vers"),
    "wbt1_drape_of_benediction": (AZUREGOS, 18208, "Spi Crit CDH"),
    "wbt1_puissant_cape": (AZUREGOS, 18541, "Str Crit Haste"),
    "wbt1_unmelting_ice_girdle": (AZUREGOS, 18547, "Str Dodge Parry"),
    "wbt1_leggings_of_arcane_supremacy": (AZUREGOS, 18545, "Int Haste Mastery"),
    "wbt1_snowblind_shoes": (AZUREGOS, 19131, "Spi Haste CDH"),
    "wbt1_fang_of_the_mystics": (AZUREGOS, 17070, "Int Crit"),
    "wbt1_eskhandars_left_claw": (AZUREGOS, 18202, "Agi"),
    "wbt1_typhoon": (AZUREGOS, 18542, "Agi Dodge"),
    "wbt1_cold_snap": (AZUREGOS, 19130, "Int Crit"),
    "wbt1_infernal_headcage": (KAZZAK, 18546, "Int Haste Crit"),
    "wbt1_soulbinder_chain_spaulders": (KAZZAK, None, "Agi Crit Mastery"),
    "wbt1_eskhandars_pelt": (KAZZAK, 18204, "Agi Crit"),
    "wbt1_blacklight_bracer": (KAZZAK, 19135, "Spi Crit Mastery"),
    "wbt1_doomhide_gauntlets": (KAZZAK, 18544, "Agi Crit Haste"),
    "wbt1_flayed_doomguard_belt": (KAZZAK, 19134, "Int Crit Haste"),
    "wbt1_fel_infused_leggings": (KAZZAK, 19133, "Int Crit Proc"),
    "wbt1_legplates_of_the_tainted_scar": (KAZZAK, None, "Str Crit Vers"),
    "wbt1_blazefury_medallion": (KAZZAK, 17111, "Crit Haste"),
    "wbt1_ring_of_entropy": (KAZZAK, 18543, "Crit Mastery"),
    "wbt1_empyrean_demolisher": (KAZZAK, 17112, "Str"),
    "wbt1_amberseal_keeper": (KAZZAK, 17113, "Spi Mastery"),
}
# The two ruled differences from the spec's stats cell (gear G6, 2026-12-02): "Strength; keeps its haste proc" and
# "Agility; keeps Eskhandar's Rake" cannot be primary-only items (level 60 Rare and Epic items always get a Solo
# secondary, LS2), so the Demolisher gets Versatility and the Left Claw Cooldown Haste.
RULED_EXTRA = {"wbt1_empyrean_demolisher": "Vers", "wbt1_eskhandars_left_claw": "CDH"}
# The doc's Call column (spec and tracker): the Left Claw is "Keep" in both; it is an Alter here (G6 B: its stats
# change, it keeps Rake and set 261). Every other stock entry is "Alter", the two new items "Add".
DOC_KEEP = {"wbt1_eskhandars_left_claw"}
NAMES = {
    "wbt1_crystal_adorned_crown": "Crystal Adorned Crown",
    "wbt1_drape_of_benediction": "Drape of Benediction",
    "wbt1_puissant_cape": "Puissant Cape",
    "wbt1_unmelting_ice_girdle": "Unmelting Ice Girdle",
    "wbt1_leggings_of_arcane_supremacy": "Leggings of Arcane Supremacy",
    "wbt1_snowblind_shoes": "Snowblind Shoes",
    "wbt1_fang_of_the_mystics": "Fang of the Mystics",
    "wbt1_eskhandars_left_claw": "Eskhandar's Left Claw",
    "wbt1_typhoon": "Typhoon",
    "wbt1_cold_snap": "Cold Snap",
    "wbt1_infernal_headcage": "Infernal Headcage",
    "wbt1_soulbinder_chain_spaulders": "Soulbinder Chain Spaulders",
    "wbt1_eskhandars_pelt": "Eskhandar's Pelt",
    "wbt1_blacklight_bracer": "Blacklight Bracer",
    "wbt1_doomhide_gauntlets": "Doomhide Gauntlets",
    "wbt1_flayed_doomguard_belt": "Flayed Doomguard Belt",
    "wbt1_fel_infused_leggings": "Fel Infused Leggings",
    "wbt1_legplates_of_the_tainted_scar": "Legplates of the Tainted Scar",
    "wbt1_blazefury_medallion": "Blazefury Medallion",
    "wbt1_ring_of_entropy": "Ring of Entropy",
    "wbt1_empyrean_demolisher": "Empyrean Demolisher",
    "wbt1_amberseal_keeper": "Amberseal Keeper",
}
# key -> the doc's (type, slot), normalized (see `_norm`): cloaks are "cloak", jewelry has no type.
TYPES = {
    "wbt1_crystal_adorned_crown": ("cloth", "head"),
    "wbt1_drape_of_benediction": ("cloak", "back"),
    "wbt1_puissant_cape": ("cloak", "back"),
    "wbt1_unmelting_ice_girdle": ("plate", "waist"),
    "wbt1_leggings_of_arcane_supremacy": ("cloth", "legs"),
    "wbt1_snowblind_shoes": ("cloth", "feet"),
    "wbt1_fang_of_the_mystics": ("dagger", "main hand"),
    "wbt1_eskhandars_left_claw": ("fist weapon", "off hand"),
    "wbt1_typhoon": ("staff", "two hand"),
    "wbt1_cold_snap": ("wand", "ranged"),
    "wbt1_infernal_headcage": ("mail", "head"),
    "wbt1_soulbinder_chain_spaulders": ("mail", "shoulder"),
    "wbt1_eskhandars_pelt": ("cloak", "back"),
    "wbt1_blacklight_bracer": ("cloth", "wrist"),
    "wbt1_doomhide_gauntlets": ("leather", "hands"),
    "wbt1_flayed_doomguard_belt": ("leather", "waist"),
    "wbt1_fel_infused_leggings": ("cloth", "legs"),
    "wbt1_legplates_of_the_tainted_scar": ("plate", "legs"),
    "wbt1_blazefury_medallion": ("", "neck"),
    "wbt1_ring_of_entropy": ("", "finger"),
    "wbt1_empyrean_demolisher": ("mace", "main hand"),
    "wbt1_amberseal_keeper": ("staff", "two hand"),
}
# The doc's normalized (type, slot) -> the (class, subclass, InventoryType) triples it allows. The Demolisher is an
# InventoryType 13 one-hand live (the doc says "Main hand": doc correction 5), so a main hand takes 13 or 21.
DOC_TYPES = {
    ("cloth", "head"): {(4, 1, 1)}, ("mail", "head"): {(4, 3, 1)}, ("mail", "shoulder"): {(4, 3, 3)},
    ("cloak", "back"): {(4, 1, 16)}, ("cloth", "wrist"): {(4, 1, 9)}, ("leather", "hands"): {(4, 2, 10)},
    ("plate", "waist"): {(4, 4, 6)}, ("leather", "waist"): {(4, 2, 6)}, ("cloth", "legs"): {(4, 1, 7)},
    ("plate", "legs"): {(4, 4, 7)}, ("cloth", "feet"): {(4, 1, 8)}, ("", "neck"): {(4, 0, 2)},
    ("", "finger"): {(4, 0, 11)}, ("dagger", "main hand"): {(2, 15, 21), (2, 15, 13)},
    ("mace", "main hand"): {(2, 4, 21), (2, 4, 13)}, ("fist weapon", "off hand"): {(2, 13, 22)},
    ("staff", "two hand"): {(2, 10, 17)}, ("wand", "ranged"): {(2, 19, 26)},
}
STAT_NAMES = {"Str": "Strength", "Agi": "Agility", "Int": "Intellect", "Spi": "Spirit", "Crit": "Crit",
              "Haste": "Haste", "Mastery": "Mastery", "Vers": "Versatility", "CDH": "CDH", "Proc": "Proc",
              "Dodge": "Dodge", "Parry": "Parry"}
DOC_STATS = {"Strength": "Str", "Agility": "Agi", "Intellect": "Int", "Spirit": "Spi", "Crit": "Crit", "Haste": "Haste",
             "Mastery": "Mastery", "Versatility": "Vers", "Cooldown Haste": "CDH", "Proc Chance": "Proc",
             "Dodge": "Dodge", "Parry": "Parry"}
PRIMARIES = {"Strength", "Agility", "Intellect", "Spirit"}
# item_template stat_type -> short name (the materialized rows).
STAT_TYPES = {3: "Agi", 4: "Str", 5: "Int", 6: "Spi", 7: "Sta", 13: "Dodge", 14: "Parry", 22: "Mastery", 23: "Vers",
              24: "CDH", 32: "Crit", 33: "Proc", 36: "Haste", 45: "SP"}

# The 20 stock entries and their live item level and required level 2026-12-02 (GEAR-FACTS 2.1). 15 are above 66 and
# are re-leveled down by ruling 46; 17112, 18202, 18204, 18543 and 19135 are 66 already (handoff says 68 to 71; the
# Drape and the Amberseal Keeper are 67).
STOCK_ILVL = {
    19132: 68, 18208: 67, 18541: 70, 18547: 71, 18545: 69, 19131: 69, 17070: 70, 18202: 66, 18542: 68, 19130: 70,
    18546: 69, 18204: 66, 19135: 66, 18544: 71, 19134: 68, 19133: 71, 17111: 68, 18543: 66, 17112: 66, 17113: 67,
}
STOCK_ALREADY_66 = {17112, 18202, 18204, 18543, 19135}
STOCK_DPS = {17070: 51.8, 17112: 48.0, 18202: 48.0, 18542: 51.3, 17113: 51.0, 19130: 51.9}  # the DB damage columns
# The materialized DPS of each weapon (the frozen cells, REVIEW n3): pinned to 0.1, so a baseline or DPS fraction change
# shows up here and not only a wrong cell.
BUILT_DPS = {
    "wbt1_fang_of_the_mystics": 48.0, "wbt1_empyrean_demolisher": 47.95, "wbt1_eskhandars_left_claw": 47.92,
    "wbt1_typhoon": 60.89, "wbt1_amberseal_keeper": 57.14, "wbt1_cold_snap": 45.71,
}

# The sockets (G3 A): one standalone armor piece per boss; red, and a stock +4 rating (3267 Haste, 2874 Crit).
SOCKETS = {"wbt1_leggings_of_arcane_supremacy": (R,), "wbt1_legplates_of_the_tainted_scar": (R,)}
BONUS = {"wbt1_leggings_of_arcane_supremacy": 3267, "wbt1_legplates_of_the_tainted_scar": 2874}
SOCKET_COST = 8  # item_gem_value_curve at item level 66
JEWELRY = {"wbt1_blazefury_medallion", "wbt1_ring_of_entropy"}
TANK = {"wbt1_unmelting_ice_girdle", "wbt1_typhoon"}
CASTER_WEAPONS = {"wbt1_fang_of_the_mystics", "wbt1_amberseal_keeper"}  # Spell Power from DPS
WEAPONS = {"wbt1_fang_of_the_mystics", "wbt1_eskhandars_left_claw", "wbt1_typhoon", "wbt1_cold_snap",
           "wbt1_empyrean_demolisher", "wbt1_amberseal_keeper"}

# The look donors (G4 A): the new items copy class, subclass, display, material, sheath, inventory type, delay, bonding.
DONORS = {"wbt1_soulbinder_chain_spaulders": 20680, "wbt1_legplates_of_the_tainted_scar": 20671}

# The kept stock effects (G8 A): key -> ((slot, spell id, trigger, ppm),) on the live rows; trigger 2 is Chance on hit.
KEPT_EFFECTS = {
    "wbt1_empyrean_demolisher": ((1, 21165, 2, 1.5),),
    "wbt1_eskhandars_left_claw": ((1, 22639, 2, 2.5),),
}
# Stock spell slots that fold into the budget: entry -> ((slot, spell id),). MP5 and stat Equip spells.
MP5_SPELLS = {21362, 21363, 21636}
STAT_EQUIP_SPELLS = {14049, 15809, 7597, 18384}  # Attack Power x2, crit rating x2 (the Pelt's 7597, 18384 twice)
ABSORBED = {
    18541: ((1, 14049),), 19131: ((2, 21363),), 17070: ((2, 21362),), 18204: ((1, 7597),), 19135: ((1, 18384),),
    18544: ((1, 15809),), 18543: ((1, 18384),), 17113: ((1, 21636),),
}
UNIQUE_STOCK = {"wbt1_eskhandars_left_claw", "wbt1_drape_of_benediction", "wbt1_eskhandars_pelt"}  # maxcount 1
# The stock resistances (item_template columns) the declarations drop: entry -> columns (the doc: "Resistances are
# dropped"; gear G13 B keeps the Girdle's, the Headcage's and the Medallion's as stock).
RESISTANCES = ("holy_res", "fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res")
STOCK_RESISTANCE_COLUMNS = {
    18545: {"frost_res", "arcane_res"}, 18544: {"fire_res", "shadow_res"},
    17113: {"fire_res", "nature_res", "frost_res", "shadow_res", "arcane_res"},
}
# Columns a declaration sets beyond the look (key -> columns), besides `bonding` on a new item.
CLEARED = {
    "wbt1_leggings_of_arcane_supremacy": {"frost_res": 0, "arcane_res": 0},
    "wbt1_doomhide_gauntlets": {"fire_res": 0, "shadow_res": 0},
    "wbt1_amberseal_keeper": {"fire_res": 0, "nature_res": 0, "frost_res": 0, "shadow_res": 0, "arcane_res": 0},
    "wbt1_typhoon": {"subclass": 10, "SoundOverrideSubclass": 8},
}
# G13 B: the flavor resistances kept as stock (entry -> column -> value).
KEPT_RESISTANCES = {18547: {"frost_res": 16}, 18546: {"fire_res": 10, "shadow_res": 10}, 17111: {"fire_res": 12}}
# The items outside the list: The Eye of Shadow, the Right Claw (Magmadar), the Collar, Mature Blue Dragon Sinew.
EXCLUDED_ENTRIES = {18665, 18203, 18205, 18704}


def stat_names(decl) -> set[str]:
    """The stats a declaration's shapes name, as the doc spells them (Stamina left out)."""
    names = set()
    for shape in (decl.primary, decl.secondary):
        if shape is None or shape == NULL_PRIMARY_SHAPE:
            continue
        for part in shape.replace(" (Solo)", "").replace(" (Any)", "").split("/"):
            names.add(part.strip())
    return names


def _short(stats_cell: str) -> set[str]:
    """{short stat names} of a doc stats cell ("Agility; keeps Eskhandar's Rake" -> {Agi})."""
    return {DOC_STATS[s.strip()] for s in stats_cell.split(";")[0].split(",")}


def _norm(kind: str, slot: str) -> tuple[str, str]:
    """A doc (type, slot) cell pair as this file's TYPES spells it."""
    kind, slot = kind.strip().lower(), slot.strip().lower().replace("-", " ")
    if slot == "back":
        kind = "cloak"
    if kind in ("neck", "ring"):
        kind = ""
    return kind, slot


def _table(path: Path, start_re: str, stop_re: str, width: int) -> list[list[str]]:
    """The rows (cell lists) of the markdown table that follows the line matching `start_re`."""
    lines = path.read_text(encoding="utf-8").splitlines()
    start = next(i for i, line in enumerate(lines) if re.match(start_re, line))
    rows = []
    for line in lines[start + 1:]:
        if re.match(stop_re, line):
            break
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < width or cells[0] in ("Slot", "Boss", "Item") or set(cells[0]) <= {"-", " "}:
            continue
        rows.append(cells)
    return rows


@dataclass
class Built:
    """One item's materialized Normal tier, as generate.py builds it (`item_emit.build`, one stock or new row)."""

    row: dict
    set_columns: list
    plan: dict
    breakdown: dict
    stats: dict  # stat type -> value, Stamina left out, zero lines left out


def materialize(decls: dict) -> tuple[dict, object, object]:
    """({key: Built}, the FrozenRoleCells used, the `item_emit.build` emission): each item resolved the way
    `item_variants.expand` does it (the frozen role cells lock, the physical cells a caster weapon reads, the effect
    discount, sockets, the set discount, a minted tier's durability), its tier row as `item_emit._tier_row` builds it
    and the budget breakdown of that row. The emission is `item_emit.build` over the same tiers (a new item's entry is 0
    here: the write run mints it)."""
    from lib import item_emit, item_variants, weapon_spell_power  # noqa: PLC0415

    tables, catalog = item_variants.load_itemization_tables()
    live_rows = id_blocks.spell_tables.load_live_item_template_rows()
    cells = item_variants.FrozenRoleCells(
        item_variants.RoleCells(), item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text()),
    )
    cells.physical = weapon_spell_power.PhysicalCells(dict(cells.frozen), cells.live)
    shape_index = item_variants._shape_index(catalog)
    columns = tuple(id_blocks.spell_tables.ITEM_TEMPLATE_COLUMNS)
    defaults = id_blocks.spell_tables.ITEM_TEMPLATE_DEFAULTS
    out = {}
    items = []
    for key, decl in decls.items():
        errors, warnings = [], []
        result = item_variants._resolve_item(decl, live_rows, tables, catalog, shape_index, columns, errors, warnings,
                                             cells)
        if result is None or errors:
            raise AssertionError(f"{key}: does not resolve: {errors}")
        if warnings:
            raise AssertionError(f"{key}: warnings: {warnings}")
        item, plans = result
        if len(plans) != 1:
            raise AssertionError(f"{key}: {len(plans)} tiers")
        plan = plans[0]
        spec = plan["spec"]
        tier = item_variants.ResolvedTier(
            key=key, tier=spec.name, label=spec.label, entry=decl.base or 0, stock=decl.base is not None,
            ilvl=plan["ilvl"], quality=plan["quality"], required_level=plan["required"],
            heroic_flag=spec.heroic_flag, variant_base=None, itemization=plan["itemization"],
            columns=plan["columns"], baselines=plan["baselines"], number=plan["number"], sockets=plan["sockets"],
            max_durability=plan["max_durability"], budget_source=plan["budget_source"],
            spell_power_mult=plan["spell_power_mult"])
        item.tiers = [tier]
        items.append(item)
        row, set_columns = item_emit._tier_row(item, tier, defaults, columns)
        breakdown = item_emit._breakdown(row, {"entry": tier.entry, **tier.itemization}, tables, catalog)
        row.update(item_emit.materialized_stat_fields(breakdown))
        stats = {STAT_TYPES[a["stat_type"]]: a["rounded"] for a in breakdown["allocations"] if a["rounded"]}
        out[key] = Built(row, set_columns, plan, breakdown, stats)
    emission = item_emit.build(item_variants.ItemExpansion(items=items, tables=tables, catalog=catalog),
                               columns=columns, defaults=defaults)
    if emission.errors:
        raise AssertionError(f"item_emit.build: {emission.errors}")
    return out, cells, emission


def _lock_entries() -> set[int]:
    """Entries item_ids.lock holds for this file's keys (empty before the write run)."""
    lock = TOOL_ROOT / "source" / "items" / "item_ids.lock"
    return {int(entry) for entry, key, *_ in (line.split() for line in lock.read_text().splitlines() if line.strip())
            if key in LIST}


class WorldBossesT1ItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("wbt1_")}
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.built, cls.cells, cls.emission = materialize(cls.decls)
        # every item declaration of source/items (all files), for the one-owner and donor checks (REVIEW M3: a
        # variable `like=` or `base=` would slip past a grep of the source text)
        cls.others = [e["_decl"] for e in cls.reg.item_declarations if not e["id"].startswith("wbt1_")]
        cls.written = bool(_lock_entries())  # after the write run the live rows already carry this list's edits

    # --- the list -------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(LIST))
        self.assertEqual(set(self.decls), set(NAMES))
        self.assertEqual(set(self.decls), set(TYPES))
        self.assertEqual(len(self.decls), 22)
        counts = {}
        for boss, _, _ in LIST.values():
            counts[boss] = counts.get(boss, 0) + 1
        self.assertEqual(counts, BOSS_COUNT)
        bases = [d.base for d in self.decls.values() if d.base is not None]
        self.assertEqual(len(bases), len(set(bases)))  # one declaration per stock entry
        self.assertEqual(set(bases), set(STOCK_ILVL))
        self.assertEqual(len(bases), 20)
        self.assertEqual(len(self.decls) - len(bases), 2)  # two new items
        for key, decl in self.decls.items():
            self.assertEqual(decl.base, LIST[key][1], key)
            self.assertEqual(decl.ladder.name, "world_boss_t1", key)
        self.assertEqual({k for k, (_, s, _) in LIST.items() if s is None}, set(DONORS))

    def test_the_excluded_items_are_nobodys(self):
        """The Eye of Shadow, the Right Claw, the Collar and the Sinew stay outside the stage; no other declaration
        (the registry, every source file) owns any of the 20 stock entries (one owner per entry)."""
        self.assertFalse({d.base for d in self.decls.values()} & EXCLUDED_ENTRIES)
        self.assertEqual({d.like for d in self.decls.values() if d.like}, set(DONORS.values()))
        self.assertGreater(len(self.others), 1000)  # the registry loaded every source file, not just this one
        taken = {d.base: d.key for d in self.others if d.base is not None}
        self.assertFalse({e: k for e, k in taken.items() if e in STOCK_ILVL},
                         "an entry another declaration owns")

    def test_the_ladder(self):
        """One tier, Normal, step 0, the green label "Normal" (G2 A); the first tier takes the item's own level."""
        ladders = {id(d.ladder): d.ladder for d in self.decls.values()}
        self.assertEqual(len(ladders), 1)  # one ladder object (ladders.py `WORLD_BOSS_T1`) for all 22
        ladder = next(iter(ladders.values()))
        self.assertEqual(ladder.name, "world_boss_t1")
        self.assertEqual(len(ladder.tiers), 1)
        tier = ladder.tiers[0]
        self.assertEqual((tier.name, tier.step, tier.label), ("normal", 0, "Normal"))
        self.assertFalse(tier.explicit or tier.deferred or tier.heroic_flag)
        self.assertTrue(tier.sockets)
        for key, built in self.built.items():
            self.assertEqual(built.plan["spec"].name, "normal", key)

    def test_the_doc_stats(self):
        for key, (_, _, stats) in LIST.items():
            wanted = {STAT_NAMES[s] for s in (stats + " " + RULED_EXTRA.get(key, "")).split()}
            decl = self.decls[key]
            self.assertEqual(stat_names(decl), wanted, key)
            # a primary shape names exactly one primary; a secondary shape only secondaries
            self.assertEqual(len(stat_names(decl) & PRIMARIES), 0 if decl.primary is None else 1, key)
            self.assertFalse(
                set(decl.secondary.replace(" (Solo)", "").replace(" (Any)", "").split("/")) & PRIMARIES, key)

    def test_the_doc_coverage_counts(self):
        """The tracker's "Crit is on 15 of the 22 items" and the stat counts the ruled G6 pairs change: Versatility 2 to
        3 and Cooldown Haste 2 to 3 (the handoff's doc correction 7)."""
        counts = {}
        for key, (_, _, stats) in LIST.items():
            for stat in (stats + " " + RULED_EXTRA.get(key, "")).split():
                counts[stat] = counts.get(stat, 0) + 1
        self.assertEqual((counts["Crit"], counts["Vers"], counts["CDH"]), (15, 3, 3))

    def test_the_doc_tables_when_present(self):
        """The spec's final list and the tracker's copy, parsed: names, boss, call, type, slot and stats equal this
        file's tables, apart from the ruled differences. The docs/ checkout is a nested private repo and may be absent
        (CI): a skip."""
        main = REPO_ROOT / "docs" / "dungeons" / "world-bosses-t1-rework.md"
        copy = REPO_ROOT / "docs" / "dungeons" / "raid-loot-t1.md"
        if not main.is_file() or not copy.is_file():
            self.skipTest("docs/dungeons/world-bosses-t1-rework.md is not checked out here")
        by_name = {name: key for key, name in NAMES.items()}
        boss = {"Azuregos": AZUREGOS, "Kazzak": KAZZAK, "Lord Kazzak": KAZZAK}
        # spec: Slot | Type | Stats | Item | Boss | Call
        parsed = {}
        for cells in _table(main, r"^### Final list", r"^- Lists:", 6):
            slot, kind, stats, item, who, call = cells[:6]
            name = re.sub(r"\s+\d{5}$", "", item.strip("*"))
            parsed[name] = (boss[who], call, _norm(kind, slot), _short(stats))
        self.assertEqual(set(parsed), set(by_name))
        # tracker: Boss | Item | Call | Type | Slot | Stats
        copied = {}
        for cells in _table(copy, r"^### T1 world bosses", r"^### Zul", 6):
            who, item, call, kind, slot, stats = cells[:6]
            copied[item.strip("*")] = (boss[who], call, _norm(kind, slot), _short(stats))
        self.assertEqual(parsed, copied)  # the two docs agree on every row
        for name, (who, call, type_slot, stats) in parsed.items():
            key = by_name[name]
            self.assertEqual(who, LIST[key][0], key)
            self.assertEqual(call, "Keep" if key in DOC_KEEP else "Alter" if LIST[key][1] else "Add", key)
            self.assertEqual(type_slot, TYPES[key], key)
            self.assertEqual(stats, set(LIST[key][2].split()), key)

    # --- type, slot, names ----------------------------------------------------------------------------------------

    def test_type_and_slot(self):
        """like= and base= bring class, subclass and InventoryType: every donor or stock row is of the doc's type; the
        only declared class column is Typhoon's subclass. Typhoon is class 2, subclass 10 (a Two-Hand Staff), inventory
        type 17."""
        for key, decl in self.decls.items():
            row = self.rows[decl.base if decl.base is not None else decl.like]
            declared = dict(decl.columns)
            subclass = declared.get("subclass", int(row["subclass"]))
            got = (int(row["class"]), int(subclass), int(row["InventoryType"]))
            self.assertIn(got, DOC_TYPES[TYPES[key]], key)
            self.assertFalse({"class", "InventoryType", "displayid"} & set(declared), key)
            built = self.built[key].row
            self.assertEqual((int(built["class"]), int(built["subclass"]), int(built["InventoryType"])), got, key)
        typhoon = self.built["wbt1_typhoon"].row
        self.assertEqual((int(typhoon["class"]), int(typhoon["subclass"]), int(typhoon["InventoryType"])), (2, 10, 17))

    def test_typhoon_retype(self):
        """G5 A: the Two-Hand Sword (subclass 8) becomes a Two-Hand Staff (subclass 10), the model stays: the
        declaration sets `subclass` and (G17 B, sword swing sounds) `SoundOverrideSubclass` 8, both Item.dbc fields, so
        the pipeline emits an Item.dbc row for the stock entry; no other declaration changes an Item.dbc field of its
        stock entry."""
        from lib import item_emit  # noqa: PLC0415

        dbc_columns = {column for _, column in item_emit.DBC_FIELDS}
        decl = self.decls["wbt1_typhoon"]
        self.assertEqual(dict(decl.columns), {"subclass": 10, "SoundOverrideSubclass": 8})
        self.assertEqual(int(self.rows[18542]["subclass"]), 10 if self.written else 8)
        self.assertEqual((int(self.rows[18542]["class"]), int(self.rows[18542]["InventoryType"])), (2, 17))
        self.assertIn("subclass", self.built["wbt1_typhoon"].set_columns)
        for key, built in self.built.items():
            changes = dbc_columns & set(built.set_columns)
            self.assertEqual(changes, {"subclass", "SoundOverrideSubclass"} if key == "wbt1_typhoon" else set(), key)
        # the emission itself (REVIEW n5): one Item.dbc row for a stock entry, Typhoon's, subclass 10; the two new
        # items (entry 0 here) get theirs as every minted item does
        stock = [e for e in self.emission.dbc_entries if e["id"]]
        self.assertEqual([e["id"] for e in stock], [18542])
        self.assertEqual({k: v for k, v in stock[0].items() if k not in ("id", "notes")},
                         {f: int(self.built["wbt1_typhoon"].row[c]) for f, c in item_emit.DBC_FIELDS})
        self.assertEqual(int(self.built["wbt1_typhoon"].row["subclass"]), 10)
        self.assertEqual(int(self.built["wbt1_typhoon"].row["SoundOverrideSubclass"]), 8)
        self.assertEqual(len(self.emission.dbc_entries), 3)
        self.assertEqual(len(self.emission.template_edits), 20)
        self.assertEqual(len(self.emission.template_rows), 2)
        self.assertEqual(set(self.emission.labels.values()), {"Normal"})
        # the staff keeps the Agility, Dodge tank role: the tank cell 17, a Strength or Agility primary
        self.assertEqual(self.decls["wbt1_typhoon"].primary, "Agility (Solo)")
        self.assertEqual(self.decls["wbt1_typhoon"].secondary, "Dodge (Solo)")

    def test_stock_names(self):
        """A stock entry's live name is the doc's; a new item's name is free in the live item_template (the write run
        mints them: those entries are then live under their own names)."""
        minted = _lock_entries()
        names = {row["name"] for entry, row in self.rows.items() if entry not in minted}
        for key, decl in self.decls.items():
            if decl.base is not None:
                self.assertEqual(self.rows[decl.base]["name"], NAMES[key], key)
            else:
                self.assertEqual(decl.name, NAMES[key], key)
                self.assertNotIn(NAMES[key], names, key)

    # --- levels ---------------------------------------------------------------------------------------------------

    def test_stock_levels(self):
        """A stock entry's live level (pinned): 15 above 66 are re-leveled down by declaring `ilvl=66` (after the write
        run the live rows already read 66), five are 66 and declare none; every stock row is Epic, required level 60,
        Bind on Pickup, so no quality or required level is passed."""
        self.assertEqual({e for e, level in STOCK_ILVL.items() if level == ILVL}, STOCK_ALREADY_66)
        self.assertEqual(len([1 for level in STOCK_ILVL.values() if level > ILVL]), 15)
        self.assertTrue(all(67 <= level <= 71 for e, level in STOCK_ILVL.items() if e not in STOCK_ALREADY_66))
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            self.assertEqual(int(row["ItemLevel"]), ILVL if self.written else STOCK_ILVL[decl.base], key)
            self.assertEqual(decl.ilvl, None if decl.base in STOCK_ALREADY_66 else ILVL, key)
            self.assertIsNone(decl.quality, key)
            self.assertIsNone(decl.required_level, key)
            self.assertEqual((int(row["Quality"]), int(row["RequiredLevel"]), int(row["bonding"])), (4, 60, 1), key)
            self.assertEqual(decl.overrides, (), key)

    def test_new_items(self):
        """The two new items: a look donor, Bind on Pickup, Epic, item level 66, required level 60 (the default would be
        61, above the level 60 cap)."""
        for key, decl in self.decls.items():
            if decl.base is not None:
                continue
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)
            self.assertEqual(decl.like, DONORS[key], key)
            self.assertEqual((decl.ilvl, int(decl.quality), decl.required_level), (ILVL, int(Quality.EPIC),
                                                                                    REQUIRED_LEVEL), key)
            self.assertIsNone(decl.spells, key)
            self.assertFalse(decl.keep_spells, key)

    def test_resolved_level_quality_binding(self):
        """Every materialized row: Epic, item level 66, required level 60, Bind on Pickup (G1 A)."""
        for key, built in self.built.items():
            row = built.row
            self.assertEqual((int(row["ItemLevel"]), int(row["Quality"]), int(row["RequiredLevel"]),
                              int(row["bonding"])), (ILVL, 4, REQUIRED_LEVEL, 1), key)
            self.assertEqual((built.plan["ilvl"], built.plan["quality"], built.plan["required"]),
                             (ILVL, 4, REQUIRED_LEVEL), key)

    # --- shapes, jewelry ------------------------------------------------------------------------------------------

    def test_shapes_exist(self):
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        known = {shape["name"] for shape in catalog.values()}
        for key, decl in self.decls.items():
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    self.assertIn(name, known, f"{key}: {name}")
        # the Solo secondaries the handoff names, by id: Crit 25, Versatility 28, Dodge (Solo) 54, CDH 72
        by_name = {shape["name"]: sid for sid, shape in catalog.items()}
        self.assertEqual((by_name["Crit (Solo)"], by_name["Versatility (Solo)"], by_name["Dodge (Solo)"],
                          by_name["CDH (Solo)"]), (25, 28, 54, 72))

    def test_solo_secondaries_are_declared(self):
        """An omitted `secondary=` silently picks Crit (Solo): every item declares one, and a Solo secondary is the
        whole secondary of the single-stat items."""
        solo = {"wbt1_fang_of_the_mystics": "Crit (Solo)", "wbt1_eskhandars_left_claw": "CDH (Solo)",
                "wbt1_typhoon": "Dodge (Solo)", "wbt1_cold_snap": "Crit (Solo)",
                "wbt1_eskhandars_pelt": "Crit (Solo)", "wbt1_empyrean_demolisher": "Versatility (Solo)",
                "wbt1_amberseal_keeper": "Mastery (Solo)"}
        for key, decl in self.decls.items():
            self.assertIsNotNone(decl.secondary, key)
            self.assertEqual(decl.secondary.endswith("(Solo)"), key in solo, key)
        self.assertEqual({k: self.decls[k].secondary for k in solo}, solo)

    def test_jewelry(self):
        """The neck and the ring carry secondaries only (Systems.md); a jewelry piece has no socket and no Agility."""
        for key in JEWELRY:
            decl = self.decls[key]
            self.assertIsNone(decl.primary, key)
            self.assertEqual(decl.primary_share, 0, key)
            self.assertNotRegex(decl.secondary, r"Dodge|Parry|Block|MP5", key)
            self.assertFalse(set(self.built[key].stats) & {"Agi", "Str", "Int", "Spi"}, key)
        for key, decl in self.decls.items():
            if decl.primary is None:
                self.assertIn(key, JEWELRY, key)
            self.assertNotEqual(decl.primary, NULL_PRIMARY_SHAPE, key)
            self.assertEqual(TYPES[key][1] in ("finger", "neck"), key in JEWELRY, key)

    def test_tank_pieces(self):
        """Dodge and Parry go on the plate girdle and Typhoon only, with a Strength or Agility primary."""
        tank = set()
        for key, decl in self.decls.items():
            if re.search(r"Dodge|Parry|Block|Defense", decl.secondary):
                tank.add(key)
                self.assertIn(decl.primary, ("Strength (Solo)", "Agility (Solo)"), key)
        self.assertEqual(tank, TANK)
        self.assertEqual(self.decls["wbt1_unmelting_ice_girdle"].secondary, "Dodge/Parry")
        self.assertIsNone(self.decls["wbt1_unmelting_ice_girdle"].sockets)  # tank gear: no socket here

    def test_the_g6_pairs(self):
        """Gear G6: the Demolisher is Strength + Versatility (A), the Left Claw Agility + Cooldown Haste (B, not the
        live conversion: no `itemization="live"`), primary-led (share 8000: the 7 / 3 and 6 / 2
        splits the ruling shows)."""
        demolisher = self.decls["wbt1_empyrean_demolisher"]
        claw = self.decls["wbt1_eskhandars_left_claw"]
        self.assertEqual((demolisher.primary, demolisher.secondary), ("Strength (Solo)", "Versatility (Solo)"))
        self.assertEqual((claw.primary, claw.secondary), ("Agility (Solo)", "CDH (Solo)"))
        from lib.item_variants import SOLO_PRIMARY_SHARE  # noqa: PLC0415

        self.assertEqual(SOLO_PRIMARY_SHARE, 8000)  # the LS2 share the ruled 7 / 3 and 6 / 2 come from
        for decl in (demolisher, claw):
            self.assertIsNone(decl.itemization)
            self.assertEqual(decl.primary_share, SOLO_PRIMARY_SHARE)
        for key in ("wbt1_empyrean_demolisher", "wbt1_eskhandars_left_claw"):
            stats = self.built[key].stats
            primary = {"wbt1_empyrean_demolisher": "Str", "wbt1_eskhandars_left_claw": "Agi"}[key]
            secondary = {"wbt1_empyrean_demolisher": "Vers", "wbt1_eskhandars_left_claw": "CDH"}[key]
            self.assertEqual(set(stats), {primary, secondary}, key)
            self.assertGreater(stats[primary], stats[secondary], key)
        self.assertEqual({k: d.primary_share for k, d in self.decls.items() if d.primary_share is not None}, {
            "wbt1_empyrean_demolisher": 8000, "wbt1_eskhandars_left_claw": 8000,
            "wbt1_blazefury_medallion": 0, "wbt1_ring_of_entropy": 0})

    # --- the new items' look --------------------------------------------------------------------------------------

    def test_look_donors(self):
        """Each new item copies one donor's look (class, subclass, display, material, sheath, inventory type, delay,
        bonding): the right armor type and slot, never another declaration's donor nor a crafted set look donor
        (`lib/crafting_sets_data.py`); the donors' visuals are unverified offline."""
        for key, donor in DONORS.items():
            row = self.rows[donor]
            self.assertEqual((int(row["class"]), int(row["subclass"]), int(row["InventoryType"])),
                             next(iter(DOC_TYPES[TYPES[key]])), key)
            built = self.built[key].row
            for column in ("class", "subclass", "InventoryType", "displayid", "Material", "sheath", "delay"):
                self.assertEqual(int(built[column]), int(row[column]), f"{key} {column}")
        self.assertEqual(int(self.rows[20680]["displayid"]), 26919)
        self.assertEqual(int(self.rows[20671]["displayid"]), 33124)
        taken = {entry for d in self.others for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(DONORS.values()) & taken)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in DONORS.values():
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
        self.assertEqual(len(set(DONORS.values())), 2)

    # --- sockets, columns -----------------------------------------------------------------------------------------

    def test_sockets(self):
        socketed = {k: d.sockets for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertEqual({k: d.socket_bonus for k, d in self.decls.items() if d.sockets}, BONUS)
        for key, decl in self.decls.items():
            self.assertEqual(decl.sockets is None, decl.socket_bonus is None, key)
            built = self.built[key]
            self.assertEqual(int(built.row["socketColor_1"]), 2 if key in SOCKETS else 0, key)  # 2 is red
            self.assertEqual(int(built.row["socketColor_2"]) + int(built.row["socketColor_3"]), 0, key)
            self.assertEqual(int(built.row["socketBonus"]), BONUS.get(key, 0), key)
            self.assertEqual(built.breakdown["socket_count"], 1 if key in SOCKETS else 0, key)
            self.assertEqual(built.breakdown["socket_budget_cost"], SOCKET_COST if key in SOCKETS else 0, key)
        # one per boss, never jewelry, tank gear or a weapon; one armor piece each (Cloth legs, Plate legs)
        self.assertEqual({LIST[k][0] for k in SOCKETS}, {AZUREGOS, KAZZAK})
        self.assertFalse(set(SOCKETS) & (JEWELRY | TANK | WEAPONS))
        self.assertEqual({TYPES[k] for k in SOCKETS}, {("cloth", "legs"), ("plate", "legs")})
        for key in SOCKETS:
            self.assertIn(self.decls[key].socket_bonus, (2874, 3267), key)  # a stock +4 Crit or Haste

    def test_column_edits(self):
        """The only columns a declaration sets: the dropped resistances, Typhoon's subclass and, on a new item, Bind on
        Pickup. A stock entry has no random property, suffix or limit category; no `itemset` is passed."""
        for key, decl in self.decls.items():
            columns = dict(decl.columns)
            if decl.base is not None:
                self.assertEqual(columns, CLEARED.get(key, {}), key)
            else:
                self.assertEqual(columns, {"bonding": 1, **CLEARED.get(key, {})}, key)
            self.assertNotIn("itemset", columns, key)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            self.assertEqual(int(row["RandomProperty"]), 0, key)
            self.assertEqual(int(row["RandomSuffix"]), 0, key)
            self.assertEqual(int(row["ItemLimitCategory"]), 0, key)

    def test_resistances_are_dropped(self):
        """The doc: "Resistances are dropped", except the three flavor rows gear G13 B keeps. Each stock row's nonzero
        resistance columns are exactly the zeroed ones plus the kept ones (before the write run, the kept ones only
        after it), and every materialized row carries only the kept values."""
        for key, decl in self.decls.items():
            cleared = {c for c, v in CLEARED.get(key, {}).items() if c in RESISTANCES}
            self.assertEqual(cleared, STOCK_RESISTANCE_COLUMNS.get(decl.base, set()), key)
            kept = KEPT_RESISTANCES.get(decl.base, {})
            row = self.rows[decl.base] if decl.base is not None else {}
            live = {c: int(row.get(c, 0) or 0) for c in RESISTANCES if int(row.get(c, 0) or 0)}
            self.assertEqual(set(live), set(kept) if self.written else cleared | set(kept), key)
            for column, value in kept.items():
                self.assertEqual(live[column], value, f"{key} {column}")
            for column in RESISTANCES:
                self.assertEqual(int(self.built[key].row[column] or 0), kept.get(column, 0), f"{key} {column}")

    # --- effects, sets, unique ------------------------------------------------------------------------------------

    def test_kept_effects(self):
        """G8 A: two stock flat effects are kept (`keep_spells`), Chance on hit on slot 1: Haste 21165 (1.5 ppm) and
        Eskhandar's Rake 22639 (2.5 ppm); nobody declares spells of their own."""
        self.assertEqual({k for k, d in self.decls.items() if d.keep_spells}, set(KEPT_EFFECTS))
        self.assertEqual({k for k, d in self.decls.items() if d.spells is not None}, set())
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            slots = tuple((n, int(row[f"spellid_{n}"]), int(row[f"spelltrigger_{n}"]), float(row[f"spellppmRate_{n}"]))
                          for n in range(1, 6) if int(row[f"spellid_{n}"]))
            if key in KEPT_EFFECTS:
                self.assertEqual(slots, KEPT_EFFECTS[key], key)
                self.assertEqual(self.built[key].plan["itemization"]["absorbed_spell_slots"], 0, key)
                self.assertEqual(tuple((int(self.built[key].row[f"spellid_{n}"]),) for n in range(1, 6)
                                       if int(self.built[key].row[f"spellid_{n}"])), ((slots[0][1],),), key)
            else:
                self.assertEqual(tuple((n, spell) for n, spell, *_ in slots), ABSORBED.get(decl.base, ()), key)
        for key, decl in self.decls.items():
            if decl.base is None:
                self.assertFalse(any(int(self.built[key].row[f"spellid_{n}"]) for n in range(1, 6)), key)

    def test_the_absorbed_spell_slots(self):
        """Every other stock spell slot folds into the budget (the `absorbed_spell_slots` bitmask): MP5 (Fang, Snowblind
        Shoes, Amberseal Keeper) and the stat Equip spells (Puissant Cape and Doomhide Gauntlets Attack Power, the Pelt,
        Bracer and Ring crit rating) must not survive on a materialized row: the stock slots minus the absorbed ones are
        the kept effects only."""
        self.assertEqual({s for slots in ABSORBED.values() for _, s in slots}, MP5_SPELLS | STAT_EQUIP_SPELLS)
        self.assertEqual(sum(1 for slots in ABSORBED.values() for _, s in slots if s in MP5_SPELLS), 3)
        for key, decl in self.decls.items():
            if decl.base is None:
                continue
            row = self.rows[decl.base]
            mask = int(self.built[key].plan["itemization"]["absorbed_spell_slots"])
            survives = {int(row[f"spellid_{n}"]) for n in range(1, 6)
                        if int(row[f"spellid_{n}"]) and not mask >> (n - 1) & 1}
            self.assertEqual(survives, {s for _, s, *_ in KEPT_EFFECTS.get(key, ())}, key)
            self.assertFalse(survives & (MP5_SPELLS | STAT_EQUIP_SPELLS), key)
            self.assertEqual(mask, sum(1 << (n - 1) for n, _ in ABSORBED.get(decl.base, ())), key)

    def test_the_effect_discount(self):
        """Each kept effect pays 0.7 of its role cell (EFFECT_BUDGET_MULT, G8 A): the Demolisher the physical 13 cell,
        the Left Claw the physical 22 cell; a stock flat spell is never scaled."""
        from lib.dsl.items import EFFECT_BUDGET_MULT  # noqa: PLC0415

        self.assertEqual(EFFECT_BUDGET_MULT, 0.7)
        frozen = self.cells.frozen
        cell13 = frozen[("physical", 13, 4, 1)][0]
        cell22 = frozen[("physical", 22, 4, 1)][0]
        self.assertEqual(self.built["wbt1_empyrean_demolisher"].plan["itemization"]["budget_mult"],
                         round(cell13 * 0.7, 4))
        self.assertEqual(self.built["wbt1_eskhandars_left_claw"].plan["itemization"]["budget_mult"],
                         round(cell22 * 0.7, 4))
        for key in ("wbt1_empyrean_demolisher", "wbt1_eskhandars_left_claw"):
            self.assertIsNone(self.decls[key].budget_mult, key)

    def test_unique_equip_and_limit_categories(self):
        """G7 A: `unique_equip=False` on both effect items, so no ItemLimitCategory row is minted and the
        Demolisher gains no Unique-Equipped line; no declaration sets a limit category."""
        self.assertEqual({k for k, d in self.decls.items() if d.unique_equip is not None}, set(KEPT_EFFECTS))
        for key in KEPT_EFFECTS:
            self.assertIs(self.decls[key].unique_equip, False, key)
        for key, built in self.built.items():
            self.assertEqual(int(built.row["ItemLimitCategory"]), 0, key)
            self.assertNotIn("ItemLimitCategory", built.set_columns, key)
        self.assertNotIn("ItemLimitCategory", {c for d in self.decls.values() for c, _ in d.columns})
        lock = (TOOL_ROOT / "source" / "items" / "item_limit_ids.lock")
        if lock.is_file():  # no line for this list's keys
            self.assertNotRegex(lock.read_text(encoding="utf-8"), r"wbt1_")

    def test_set_261_and_stock_maxcount(self):
        """G9 A: set 261 "Spirit of Eskhandar" is the two claws only; the Left Claw stays in it (the 0.9 set
        discount) and the Pelt is not a piece (`itemset` 0). The Left Claw, the Drape and the Pelt keep their stock
        maxcount 1."""
        in_set = {k for k, d in self.decls.items() if d.base is not None and int(self.rows[d.base]["itemset"]) == 261}
        self.assertEqual(in_set, {"wbt1_eskhandars_left_claw"})
        self.assertEqual(int(self.rows[18204]["itemset"]), 0)
        self.assertNotIn(18203, {d.base for d in self.decls.values()})  # the Right Claw is Magmadar's
        self.assertEqual(int(self.rows[18203]["itemset"]), 261)
        for key, built in self.built.items():
            self.assertEqual(int(built.row["itemset"]), 261 if key == "wbt1_eskhandars_left_claw" else 0, key)
            self.assertEqual(built.breakdown["is_set_piece"], key == "wbt1_eskhandars_left_claw", key)
            self.assertEqual(built.breakdown["set_discount"], 0.9 if key == "wbt1_eskhandars_left_claw" else 1.0, key)
            self.assertEqual(int(built.row["maxcount"]), 1 if key in UNIQUE_STOCK else 0, key)
            self.assertNotIn("maxcount", dict(self.decls[key].columns), key)
            self.assertNotIn("maxcount", built.set_columns, key)

    # --- weapons --------------------------------------------------------------------------------------------------

    def test_role_cells_are_frozen(self):
        """The six weapon cells these items need already sit in item_role_cells.lock (Quality 4, 60-100): no cell is
        appended to the lock, and no caster weapon falls back to a neighboring physical cell."""
        from lib import item_variants  # noqa: PLC0415

        frozen = item_variants.parse_cells_lock(item_variants.CELLS_LOCK_PATH.read_text())
        for cell in (("caster", 26, 4, 1), ("physical", 13, 4, 1), ("physical", 22, 4, 1), ("physical", 17, 4, 1),
                     ("tank", 17, 4, 1), ("physical", 13, 3, 1), ("physical", 22, 3, 1), ("physical", 17, 3, 1),
                     ("caster", 26, 3, 1), ("tank", 17, 3, 1), ("caster", 21, 4, 1), ("caster", 17, 4, 1),
                     ("caster", 21, 3, 1), ("caster", 17, 3, 1)):
            self.assertIsNotNone(frozen.get(cell), cell)
        self.assertEqual(self.cells.appended, {})
        self.assertEqual(self.cells.physical.fallbacks, {})

    def test_the_weapon_budgets(self):
        """The caster weapons (Fang, Amberseal Keeper) take the physical budget and carry their Spell Power from
        their DPS (off budget); the wand takes the caster cell 26 and no Spell Power; Typhoon the tank cell; no weapon
        declares its own multiplier or DPS."""
        frozen = self.cells.frozen
        want = {
            "wbt1_fang_of_the_mystics": frozen[("physical", 13, 4, 1)][0],
            "wbt1_amberseal_keeper": frozen[("physical", 17, 4, 1)][0],
            "wbt1_cold_snap": frozen[("caster", 26, 4, 1)][0],
            "wbt1_typhoon": frozen[("tank", 17, 4, 1)][0],
        }
        for key, mult in want.items():
            self.assertEqual(self.built[key].plan["itemization"]["budget_mult"], mult, key)
        for key in WEAPONS:
            decl = self.decls[key]
            self.assertEqual((decl.budget_mult, decl.extra_dps, decl.free_dps, decl.weapon_role),
                             (None, None, False, None), key)
            breakdown = self.built[key].breakdown
            self.assertEqual(breakdown["weapon_spell_power"] > 0, key in CASTER_WEAPONS, key)
            self.assertEqual(self.built[key].plan["itemization"]["spell_power_per_dps"] > 0, key in CASTER_WEAPONS, key)
            self.assertNotIn("SP", self.built[key].stats, key)  # Spell Power is the off-budget line, never a shape stat
        # armor pieces carry no weapon fields
        for key, built in self.built.items():
            if key not in WEAPONS:
                self.assertEqual(float(built.row["dmg_min1"]) + float(built.row["dmg_max1"]), 0.0, key)

    def test_weapon_dps_against_stock(self):
        """The materialized DPS of each weapon, pinned (BUILT_DPS), against the stock DB columns (51.8, 48.0, 48.0,
        51.3, 51.0, 51.9): the role cells keep each within a few DPS of stock, and none is zero."""
        stock = {17070: 51.8, 17112: 48.0, 18202: 48.0, 18542: 51.3, 17113: 51.0, 19130: 51.9}
        self.assertEqual(set(stock), set(STOCK_DPS))
        for key in WEAPONS:
            decl = self.decls[key]
            row = self.built[key].row
            dps = (float(row["dmg_min1"]) + float(row["dmg_max1"])) / 2 / (int(row["delay"]) / 1000)
            self.assertAlmostEqual(dps, self.built[key].breakdown["final_dps"], delta=0.3, msg=key)
            self.assertAlmostEqual(dps, BUILT_DPS[key], delta=0.1, msg=key)
            self.assertLess(abs(dps - stock[decl.base]), 12.0, f"{key}: {dps:.1f} against {stock[decl.base]}")
            self.assertEqual(int(row["delay"]), int(self.rows[decl.base]["delay"]), key)  # the speed is the stock's

    # --- materialized ---------------------------------------------------------------------------------------------

    def test_every_shape_stat_is_on_the_row(self):
        """The materialized rows, not the declaration: every stat of the item's shapes has at least one point (Blackrock
        gear review S3: the declaration named the stat, the thin budget dropped it). Every item carries Stamina."""
        from lib import item_variants  # noqa: PLC0415

        _, catalog = item_variants.load_itemization_tables()
        by_name = {shape["name"]: shape for shape in catalog.values()}
        for key, decl in self.decls.items():
            wanted = set()
            for name in (decl.primary, decl.secondary):
                if name is not None:
                    wanted |= {STAT_TYPES[s] for s in by_name[name]["stats"]}
            got = set(self.built[key].stats)
            if key in CASTER_WEAPONS:
                wanted.discard("SP")
            self.assertFalse(sorted(wanted - got), f"{key}: a shape stat rounds to 0 ({self.built[key].stats})")
            self.assertEqual(got, wanted, key)
            stamina = [int(self.built[key].row[f"stat_value{n}"]) for n in range(1, 11)
                       if int(self.built[key].row[f"stat_type{n}"]) == 7]
            self.assertTrue(stamina and stamina[0] > 0, f"{key}: no Stamina line")

    def test_no_dead_stats(self):
        """Hit, Defense, MP5, Attack Power and Spell Power are not stats of any materialized armor piece or jewelry."""
        dead = {12, 31, 38, 43, 45}  # Defense, Hit, Attack Power, MP5, Spell Power (item_template stat types)
        for key, built in self.built.items():
            types = {int(built.row[f"stat_type{n}"]) for n in range(1, 11) if int(built.row[f"stat_value{n}"])}
            if key in CASTER_WEAPONS:
                types.discard(45)  # the weapon's off-budget Spell Power line
            self.assertFalse(types & dead, f"{key}: {sorted(types & dead)}")


if __name__ == "__main__":
    unittest.main()
