"""
The Molten Core tier set tokens, the Hydraxian Ember, the ember costs and Duke Hydraxis's vendor (the gear stage,
LIST-C):
source/items/molten_core_tokens.py (four `set_token()` declarations on the `raid_t1_set` ladder, twelve item_template
rows), source/items/molten_core_vendor.py (two `item_cost()` and one `item_vendor()`), source/npcs/molten_core/
hydraxis_vendor.py (the vendor flag) and data/sql/updates/pending_db_world/rev_molten_core_gear_hydraxis.sql (the
ember's
item_template row and the vendor gossip option).

Checks:
  - the four tokens: names (G14 A), slots (head 1, chest 5 and 20, hands 10, feet 8), the description (G18), the look
    donors (free stock class 15 tokens, none shared with another token or another declaration, none a crafting look
    donor, none named in an unbuilt design);
  - the ladder and the tier names: `normal`, `heroic`, `heroic_hm` (Normal 66, Heroic 76 with the flag, Hard Mode 81),
    Epic on every tier (G1), required level 60, no class restriction, the tier names equal the dungeon ladders';
  - the ids: entries 70645-70656 inside the `item_set_token` block, costs 3107-3118 inside `item_extended_cost`,
    slot-major over the tiers, none taken by another entry or by the ember;
  - the rows `item_sets` builds: 12 rows, the right level, quality, flags, name and description, 12 extended cost rows
    of one token each, every spell column zero (G18), 8 tier labels;
  - the ember (G2 A): the source/items.csv row and the item_template row of the pending SQL agree (class 15, subclass 4,
    display, Common, Bind on Pickup, stack 200, no spell), the ember sits outside the token entries, and it is free in
    live item_template until the SQL is applied (after it, the live row equals the SQL's);
  - the two ember costs (3119: 20 embers, 3120: 30 embers) and the vendor: ten rows at 3119 for the ten Hydraxian
    pieces of the designer's table, none for a token (Q3 A: 3120 stays unused), the order, the expansion through
    `item_sets._expand_item_costs` and `_expand_item_vendors` (fake resolved entries: the real ones come from the
    write run);
  - Duke Hydraxis: `creature_template_columns(13278, npcflag=131)` is the only edit, the vendor-flag check reads it,
    and the gossip option row (menu 5065, option 2, vendor, `OptionNpcFlag` 128, no condition) is free live before the
    SQL and equal to it after, the two quintessence options keep their rows, conditions and SmartAI.

Every check passes before and after the write run and the db-import (RB-109, HANDOFF section 14): no lock tail and no
probe id is read; the live rows are compared only to "absent, or the SQL's own row".

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_molten_core_tokens.py
"""

from __future__ import annotations

import csv
import importlib.util
import os
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import item_sets, trainer_state  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry, sets as sets_dsl  # noqa: E402
from lib.dsl.items import Quality  # noqa: E402
from lib.dsl.sets import ItemCostDecl, ItemVendorDecl, SetTokenDecl  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

DOCS_DIR = Path(os.environ.get("MOLTEN_CORE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC_DUNGEONS = DOCS_DIR / "dungeons"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_molten_core_gear_hydraxis.sql"
NPC_FILE = TOOL_ROOT / "source" / "npcs" / "molten_core" / "hydraxis_vendor.py"
ITEMS_CSV = TOOL_ROOT / "source" / "items.csv"

TIERS = ("normal", "heroic", "heroic_hm")
LEVELS = {"normal": 66, "heroic": 76, "heroic_hm": 81}
HEROIC_TOOLTIP_FLAG = 0x8
# key -> (name, InventoryTypes, look donor, first entry, first cost): slot-major over the tiers.
TOKENS = {
    "mc_token_head": ("Helm of the Firelord", (1,), 29760, 70645, 3107),
    "mc_token_chest": ("Chestguard of the Firelord", (5, 20), 30237, 70648, 3110),
    "mc_token_hands": ("Gauntlets of the Firelord", (10,), 22371, 70651, 3113),
    "mc_token_feet": ("Sabatons of the Firelord", (8,), 22372, 70654, 3116),
}
DESCRIPTION = "Turn it in at a tier set quartermaster for the matching piece of any T1 set."
HARD_MODE_TOKENS = (70647, 70650, 70653, 70656)

EMBER = 70660
EMBER_NAME = "Hydraxian Ember"
EMBER_DISPLAY = 22639  # Juju Ember 12455's look
PIECE_COST, TOKEN_COST = 3119, 3120
HYDRAXIS = 13278
MENU = 5065
HYDRAXIAN_KEYS = (
    "mchm_mantle_of_the_seven_brands", "mchm_purging_flame_signet", "mchm_tidecarver", "mchm_frozen_ember",
    "mchm_waterlords_scepter", "mchm_mantle_of_the_rising_tide", "mchm_pearl_of_quenched_embers",
    "mchm_bracers_of_the_seven_embers", "mchm_wrath_of_the_firelord", "mchm_cauterizing_ember",
)
RAGNAROS_HM_KEYS = (
    "mchm_splitting_blow", "mchm_living_meteor", "mchm_brand_of_the_seven_runes", "mchm_heart_of_the_living_flame",
    "mchm_cooled_magma_heart",
)
# The unbuilt designs' docs: no look donor is named in them (HANDOFF 14 item 8).
UNBUILT_DESIGN_DOCS = ("molten-core-rework.md", "molten-core-lucifron-rework.md", "molten-core-magmadar-rework.md",
                       "molten-core-garr-rework.md", "molten-core-gehennas-rework.md",
                       "molten-core-baron-geddon-rework.md", "molten-core-shazzrah-rework.md",
                       "molten-core-stock-inventory.md", "raid-loot-t1.md", "raid-sets-t1.md")


def _items_csv() -> dict[int, dict]:
    with ITEMS_CSV.open(encoding="utf-8", newline="") as handle:
        return {int(row["id"]): row for row in csv.DictReader(handle)}


def _statements(path: Path) -> list[str]:
    """The SQL statements of `path`, comment lines dropped (a `;` inside a quoted text does not occur in this file)."""
    text = "\n".join(line for line in path.read_text(encoding="utf-8").splitlines() if not line.startswith("--"))
    return [" ".join(part.split()) for part in text.split(";") if part.strip()]


def _tuple_values(text: str) -> list:
    """The values of one SQL tuple body (the text between the parentheses): ints, floats and quoted strings."""
    values, pos = [], 0
    token = re.compile(r"\s*(?:'((?:[^']|'')*)'|(-?\d+\.\d+)|(-?\d+)|(NULL))\s*(?:,|$)")
    while pos < len(text):
        match = token.match(text, pos)
        if not match:
            raise AssertionError(f"cannot read the SQL values at {text[pos:pos + 40]!r}")
        string, real, number, null = match.groups()
        values.append(string.replace("''", "'") if string is not None else float(real) if real is not None
                      else int(number) if number is not None else None)
        pos = match.end()
    return values


def _insert(path: Path, table: str) -> dict:
    """{column: value} of the first row of `INSERT INTO table (...) VALUES (...)` in the rev."""
    for statement in _statements(path):
        match = re.match(rf"INSERT INTO `{table}` \((.*?)\) VALUES \((.*?)\)(?: ON DUPLICATE KEY UPDATE .*)?$",
                         statement)
        if match:
            columns = [c.strip().strip("`") for c in match.group(1).split(",")]
            values = _tuple_values(match.group(2))
            assert len(columns) == len(values), (table, len(columns), len(values))
            return dict(zip(columns, values))
    raise AssertionError(f"no INSERT INTO {table} in {path.name}")


class MoltenCoreTokensTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        decls = [e["_decl"] for e in cls.reg.item_set_declarations]
        cls.tokens = {d.key: d for d in decls if isinstance(d, SetTokenDecl) and d.key.startswith("mc_token_")}
        cls.other_tokens = [d for d in decls if isinstance(d, SetTokenDecl) and not d.key.startswith("mc_token_")]
        cls.costs = {d.cost_id: d for d in decls if isinstance(d, ItemCostDecl)}
        cls.vendors = [d for d in decls if isinstance(d, ItemVendorDecl)]
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.items = [e["_decl"] for e in cls.reg.item_declarations]
        cls.csv = _items_csv()
        cls.out = item_sets.SetExpansion()
        cls.names = item_sets._expand_tokens(cls.out, cls.tokens, id_blocks.IDS, cls.rows,
                                             SimpleNamespace(items=[]), set(cls.csv))

    # --- the tokens -----------------------------------------------------------------------------------------------

    def test_the_tokens(self):
        self.assertEqual(set(self.tokens), set(TOKENS))
        self.assertEqual(len(self.tokens), 4)
        self.assertEqual(list(self.tokens), list(TOKENS))  # declared slot-major, head first
        for key, (name, inv_types, donor, entry, cost) in TOKENS.items():
            token = self.tokens[key]
            self.assertEqual(token.name, name, key)
            self.assertEqual(token.slots, inv_types, key)
            self.assertEqual(token.like, donor, key)
            self.assertEqual(token.description, DESCRIPTION, key)  # G18
            self.assertNotRegex(token.description, r"[\"'\\]", key)
            self.assertEqual(token.columns, (), key)  # nothing beyond the declaration and the tier
            self.assertEqual(token.ladder.name, "raid_t1_set", key)
            self.assertEqual([t for t, _ in token.entries], list(TIERS), key)
            self.assertEqual([t for t, _ in token.costs], list(TIERS), key)
            for n, tier in enumerate(TIERS):
                self.assertEqual(token.entry(tier), entry + n, f"{key} {tier}")
                self.assertEqual(token.cost(tier), cost + n, f"{key} {tier}")
            self.assertEqual((token.ilvl, int(token.quality), token.required_level), (66, int(Quality.EPIC), 60), key)

    def test_the_names_follow_g14_a(self):
        """G14 A: Helm, Chestguard, Gauntlets and Sabatons "of the Firelord"."""
        self.assertEqual({t.name for t in self.tokens.values()},
                         {"Helm of the Firelord", "Chestguard of the Firelord", "Gauntlets of the Firelord",
                          "Sabatons of the Firelord"})

    def test_the_ladder(self):
        """Normal 66, Heroic 76 (flag 0x8, no label), Hard Mode 81 (label "Hard Mode"), steps 0, 1, 2, Epic on every
        tier (G1: the token follows its piece)."""
        ladders = {id(t.ladder): t.ladder for t in self.tokens.values()}
        self.assertEqual(len(ladders), 1)
        ladder = next(iter(ladders.values()))
        self.assertEqual([t.name for t in ladder.tiers], list(TIERS))
        normal, heroic, hard = ladder.tiers
        self.assertEqual((normal.step, normal.label, normal.explicit), (0, "Normal", False))
        self.assertEqual((heroic.step, heroic.ilvl, int(heroic.quality), heroic.required_level, heroic.heroic_flag),
                         (1, 76, int(Quality.EPIC), 60, True))
        self.assertEqual((hard.step, hard.ilvl, int(hard.quality), hard.required_level, hard.heroic_flag, hard.label),
                         (2, 81, int(Quality.EPIC), 60, False, "Hard Mode"))
        self.assertTrue(all(t.sockets for t in ladder.tiers))

    def test_tier_names_match_the_dungeon_ladders(self):
        """A vendor prices a piece by the token of the same tier NAME (`lib/item_sets.py` `_expand_vendors`): the token
        ladder's three names are the dungeon ladders' and the raid ladders'."""
        path = TOOL_ROOT / "source" / "items" / "ladders.py"
        spec = importlib.util.spec_from_file_location("mc_tokens_ladders", path)
        ladders = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(ladders)

        def names(ladder):
            return {t.name for t in ladder.tiers}

        self.assertEqual(names(ladders.RAID_T1), {"normal", "heroic"})
        self.assertEqual(names(ladders.RAID_T1_HARD_MODE), {"heroic_hm"})
        self.assertLessEqual(set(TIERS), names(ladders.VANILLA_DUNGEON) | names(ladders.VANILLA_HARD_MODE))
        self.assertEqual(set(TIERS), names(ladders.RAID_T1) | names(ladders.RAID_T1_HARD_MODE))

    # --- ids ------------------------------------------------------------------------------------------------------

    def test_ids(self):
        blocks = id_blocks.IDS
        low, high = blocks["item_set_token"]["start"], blocks["item_set_token"]["end"]
        cost_low, cost_high = blocks["item_extended_cost"]["start"], blocks["item_extended_cost"]["end"]
        self.assertEqual((low, high), (70500, 70699))
        entries = [t.entry(tier) for t in self.tokens.values() for tier in TIERS]
        costs = [t.cost(tier) for t in self.tokens.values() for tier in TIERS]
        self.assertEqual(sorted(entries), list(range(70645, 70657)))
        self.assertEqual(sorted(costs), list(range(3107, 3119)))
        self.assertTrue(all(low <= e <= high for e in entries))
        self.assertTrue(all(cost_low <= c <= cost_high for c in costs))
        # slot-major: slot i (head 0 .. feet 3), tier n
        for i, token in enumerate(self.tokens.values()):
            self.assertEqual([token.entry(tier) for tier in TIERS], [70645 + 3 * i + n for n in range(3)])
            self.assertEqual([token.cost(tier) for tier in TIERS], [3107 + 3 * i + n for n in range(3)])
        self.assertEqual([self.tokens[k].entry("heroic_hm") for k in TOKENS], list(HARD_MODE_TOKENS))
        # the ember and the two ember prices sit past them
        self.assertNotIn(EMBER, entries)
        self.assertNotIn(PIECE_COST, costs)
        self.assertNotIn(TOKEN_COST, costs)
        # nothing else takes them: no live row except a deployed token itself, no items.csv row, no other declaration
        names = {t.entry(tier): t.name for t in self.tokens.values() for tier in TIERS}
        self.assertFalse({e for e in entries if e in self.rows and self.rows[e]["name"] != names[e]},
                         "a live item_template row of something else")
        self.assertFalse(set(entries) & set(self.csv))
        other_entries = {e for t in self.other_tokens for _, e in t.entries}
        self.assertFalse(set(entries) & other_entries)
        other_costs = {c for t in self.other_tokens for _, c in t.costs}
        self.assertFalse(set(costs) & other_costs)
        minted_or_base = {d.base for d in self.items if d.base is not None}
        self.assertFalse(set(entries) & minted_or_base)

    def test_the_item_sets_expansion_accepts_them(self):
        """`item_sets._expand_tokens` (the same code generate.py runs) has no error for the four tokens."""
        self.assertEqual(self.out.errors, [])
        self.assertEqual(len(self.out.token_rows), 12)
        self.assertEqual(len(self.out.cost_rows), 12)
        self.assertEqual(sorted(self.names), list(range(70645, 70657)))

    def test_the_rows(self):
        """Each tier's row: copied from the stock class 15 donor without its spells, with the declaration's name and
        description, the tier's level, Epic, required level 60, Bind on Pickup, no class or race restriction, the
        Heroic flag only on the Heroic tier; one extended cost row per tier of one token."""
        by_entry = {int(r["entry"]): r for r in self.out.token_rows}
        costs = {int(r["ID"]): r for r in self.out.cost_rows}
        for key, (name, _, donor, first, first_cost) in TOKENS.items():
            token = self.tokens[key]
            donor_row = self.rows[donor]
            self.assertEqual(int(donor_row["class"]), sets_dsl.TOKEN_ITEM_CLASS, key)
            for n, tier in enumerate(TIERS):
                row = by_entry[first + n]
                label = f"{key} {tier}"
                self.assertEqual(row["name"], name, label)
                self.assertEqual(row["description"], token.description, label)
                self.assertEqual((int(row["ItemLevel"]), int(row["Quality"]), int(row["RequiredLevel"])),
                                 (LEVELS[tier], int(Quality.EPIC), 60), label)
                self.assertEqual(int(row["bonding"]), 1, label)
                self.assertEqual((int(row["AllowableClass"]), int(row["AllowableRace"])), (-1, -1), label)
                self.assertEqual(bool(int(row["Flags"]) & HEROIC_TOOLTIP_FLAG), tier == "heroic", label)
                for column in ("class", "subclass", "displayid", "InventoryType", "stackable"):
                    self.assertEqual(int(row[column]), int(donor_row[column]), f"{label} {column}")
                self.assertEqual(int(row["stackable"]), 1, label)
                cost = costs[first_cost + n]
                self.assertEqual((int(cost["ItemID_1"]), int(cost["ItemCount_1"])), (first + n, 1), label)
                self.assertEqual(sum(int(cost[f"ItemCount_{i}"]) for i in range(2, 6)), 0, label)

    def test_no_token_carries_a_donor_spell(self):
        """G18 (ZGG-R B1): no tier of any token (these four and every other family's) keeps a donor's spell
        column or PLAYERCAST flag: a token with sets= carries Choose a Set (229000) alone, every other one nothing."""
        every = {d.key: d for d in (*self.tokens.values(), *self.other_tokens)}
        out = item_sets.SetExpansion()
        item_sets._expand_tokens(out, every, id_blocks.IDS, self.rows, SimpleNamespace(items=[]), set(self.csv))
        self.assertEqual(out.errors, [])
        defaults = id_blocks.spell_tables.ITEM_TEMPLATE_DEFAULTS
        mine = {int(r["entry"]) for r in out.token_rows} & set(range(70645, 70657))
        self.assertEqual(len(mine), 12)
        owner = {int(entry): key for key, d in every.items() for _, entry in d.entries}
        for row in out.token_rows:
            label = f"{row['entry']} {row['name']}"
            usable = every[owner[row["entry"]]].use_spell is not None
            for column in sets_dsl.TOKEN_SPELL_COLUMNS:
                if usable and column == "spellid_1":
                    continue
                self.assertEqual(float(row[column]), float(defaults[column]), f"{label} {column}")
            for n in range(1, 6):
                self.assertEqual(int(row[f"spellid_{n}"]), 229000 if usable and n == 1 else 0, label)
            self.assertEqual(bool(int(row["Flags"]) & 0x40), usable, f"{label} ITEM_FLAG_PLAYERCAST")

    def test_the_tier_labels(self):
        """Eight label rows (Normal and Hard Mode on each token, four of each), Heroic takes the flag."""
        labels = item_sets._token_labels(self.tokens)
        self.assertEqual(len(labels), 8)
        for token in self.tokens.values():
            self.assertEqual(labels[token.entry("normal")], "Normal")
            self.assertEqual(labels[token.entry("heroic_hm")], "Hard Mode")
            self.assertNotIn(token.entry("heroic"), labels)
        self.assertEqual(sorted(set(labels.values())), ["Hard Mode", "Normal"])

    # --- look donors and names ------------------------------------------------------------------------------------

    def test_donors_and_names(self):
        donors = [t.like for t in self.tokens.values()]
        self.assertEqual(len(donors), len(set(donors)))
        # free: no other token, no item declaration (like= or base=) and no crafted set look uses them
        self.assertFalse(set(donors) & {t.like for t in self.other_tokens}, "a donor another token looks like")
        taken = {entry for d in self.items for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(set(donors) & taken)
        crafted = (TOOL_ROOT / "lib" / "crafting_sets_data.py").read_text(encoding="utf-8")
        for donor in donors:
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)
            self.assertEqual(int(self.rows[donor]["class"]), 15, donor)
        # no donor is a stock Molten Core drop or another token family's look
        self.assertFalse(set(donors) & {70500 + n for n in range(200)})
        # an unbuilt design names none of the donors (when the docs are checked out)
        present = [DOC_DUNGEONS / name for name in UNBUILT_DESIGN_DOCS if (DOC_DUNGEONS / name).is_file()]
        if present:
            text = " ".join(path.read_text(encoding="utf-8") for path in present)
            for donor in donors:
                self.assertNotIn(self.rows[donor]["name"], text, f"donor {donor}")
                self.assertNotRegex(text, rf"\b{donor}\b", f"donor {donor}")
        # the names are free in the live item_template and in every other set token and item declaration
        own = set(range(70645, 70657))  # the tokens themselves, once deployed
        live = {row["name"] for entry, row in self.rows.items() if entry not in own}
        declared = {d.name for d in self.items if d.name} | {t.name for t in self.other_tokens}
        for key, (name, *_rest) in TOKENS.items():
            self.assertNotIn(name, live, key)
            self.assertNotIn(name, declared, key)
            self.assertTrue(re.fullmatch(r"[A-Z][A-Za-z' ]+", name), key)


class HydraxianEmberTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.csv = _items_csv()
        cls.sql = _insert(SQL_REV, "item_template")
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()

    def test_the_csv_row(self):
        """The Item.dbc row (source/items.csv): a plain bag item, class 15 subclass 4, no slot, Juju Ember's look."""
        row = self.csv[EMBER]
        self.assertEqual((int(row["class_id"]), int(row["subclass_id"]), int(row["inventory_type"])), (15, 4, 0))
        self.assertEqual(int(row["display_info_id"]), EMBER_DISPLAY)
        self.assertEqual((int(row["sound_override_subclass_id"]), int(row["material"]), int(row["sheathe_type"])),
                         (-1, -1, 0))
        self.assertIn("Hydraxian Ember", row["notes"])

    def test_the_sql_row_agrees_with_the_csv(self):
        """The server resets item_template to the Item.dbc attributes (DBC.EnforceItemAttributes): class, subclass,
        display, material, sheath and the sound override must match the csv row."""
        row, sql = self.csv[EMBER], self.sql
        self.assertEqual(sql["entry"], EMBER)
        self.assertEqual((sql["class"], sql["subclass"], sql["SoundOverrideSubclass"]),
                         (int(row["class_id"]), int(row["subclass_id"]), int(row["sound_override_subclass_id"])))
        self.assertEqual((sql["displayid"], sql["Material"], sql["sheath"], sql["InventoryType"]),
                         (int(row["display_info_id"]), int(row["material"]), int(row["sheathe_type"]),
                          int(row["inventory_type"])))

    def test_the_sql_row(self):
        """G2 A: Hydraxian Ember, Common, Bind on Pickup, stack 200, no price, no spell, no limit, no class or race
        restriction, item level 60 and no required level (a currency anybody who kills a brand boss holds)."""
        sql = self.sql
        self.assertEqual(sql["name"], EMBER_NAME)
        self.assertEqual(sql["Quality"], 1)  # Common
        self.assertEqual(sql["bonding"], 1)
        self.assertEqual((sql["stackable"], sql["maxcount"], sql["BuyCount"]), (200, 0, 1))
        self.assertEqual((sql["BuyPrice"], sql["SellPrice"]), (0, 0))
        self.assertEqual((sql["ItemLevel"], sql["RequiredLevel"]), (60, 0))
        self.assertEqual((sql["AllowableClass"], sql["AllowableRace"], sql["Flags"], sql["Map"]), (-1, -1, 0, 0))
        for column in ("spellid_1", "spelltrigger_1", "spellcharges_1", "spellppmRate_1", "spellcategory_1"):
            self.assertEqual(sql[column], 0, column)
        self.assertEqual((sql["spellcooldown_1"], sql["spellcategorycooldown_1"]), (-1, -1))
        self.assertLessEqual(len(sql["description"]), 255)
        self.assertEqual(sql["description"], "Duke Hydraxis trades for these.")
        self.assertNotRegex(" ".join(_statements(SQL_REV)), r"\bDELETE FROM `item_template`")  # never deleted

    def test_the_ember_is_outside_the_token_entries_and_free_or_ours(self):
        """70660 sits inside the item_set_token block as a non-token row (the Father Flame precedent): no token entry,
        no extended cost of a token, and live it is absent (before the db-import) or exactly the SQL's row."""
        block = id_blocks.IDS["item_set_token"]
        self.assertTrue(block["start"] <= EMBER <= block["end"])
        self.assertNotIn(EMBER, range(70645, 70657))
        live = self.rows.get(EMBER)
        if live is None:
            return  # before the db-import
        for column in ("class", "subclass", "name", "displayid", "Quality", "bonding", "stackable", "maxcount",
                       "ItemLevel", "RequiredLevel", "description", "Flags", "BuyPrice", "SellPrice"):
            self.assertEqual(str(live[column]), str(self.sql[column]), column)

    def test_the_name_is_free(self):
        others = {row["name"] for entry, row in self.rows.items() if entry != EMBER}
        self.assertNotIn(EMBER_NAME, others)


class HydraxisVendorTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        decls = [e["_decl"] for e in cls.reg.item_set_declarations]
        cls.costs = {d.cost_id: d for d in decls if isinstance(d, ItemCostDecl)}
        cls.vendors = [d for d in decls if isinstance(d, ItemVendorDecl) and d.entry == HYDRAXIS]
        cls.items = {e["_decl"].key: e["_decl"] for e in cls.reg.item_declarations}
        cls.csv = _items_csv()
        cls.npc = cls._load_npc()

    @staticmethod
    def _load_npc():
        """The `source/npcs/molten_core` package with only the vendor file (the siblings are other WPs')."""
        with tempfile.TemporaryDirectory() as tmp:
            package = Path(tmp) / "molten_core"
            package.mkdir()
            shutil.copy(NPC_FILE, package / NPC_FILE.name)
            t = id_blocks
            return registry.load_class_package(
                package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
                shapeshift_index={}, existing_creature_rows=t._AnyRows(),
                creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
                live_data=t.spell_tables.dsl_live_data(
                    {}, t.spell_tables.load_live_item_template_rows,
                    lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
                    lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
                    lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
                ),
            )

    # --- the costs ------------------------------------------------------------------------------------------------

    def test_the_two_ember_costs(self):
        """Cost 3119: 20 embers a piece; cost 3120: 30 embers a hard mode token; each one currency item, nothing
        else."""
        self.assertEqual(set(self.costs), {PIECE_COST, TOKEN_COST})
        self.assertEqual((self.costs[PIECE_COST].item, self.costs[PIECE_COST].count), (EMBER, 20))
        self.assertEqual((self.costs[TOKEN_COST].item, self.costs[TOKEN_COST].count), (EMBER, 30))
        block = id_blocks.IDS["item_extended_cost"]
        for cost in self.costs:
            self.assertTrue(block["start"] <= cost <= block["end"], cost)

    def test_the_cost_rows(self):
        out = item_sets.SetExpansion()
        item_sets._expand_item_costs(out, list(self.costs.values()), id_blocks.IDS, set(self.csv))
        self.assertEqual(out.errors, [])
        rows = {int(r["ID"]): r for r in out.cost_rows}
        self.assertEqual(sorted(rows), [PIECE_COST, TOKEN_COST])
        for cost, count in ((PIECE_COST, 20), (TOKEN_COST, 30)):
            row = rows[cost]
            self.assertEqual((int(row["ItemID_1"]), int(row["ItemCount_1"])), (EMBER, count), cost)
            self.assertEqual(sum(int(row[f"ItemCount_{i}"]) for i in range(2, 6)), 0, cost)  # one currency only
            self.assertEqual(sum(int(row[f"ItemID_{i}"]) for i in range(2, 6)), 0, cost)
            for column in ("HonorPoints", "ArenaPoints", "ArenaBracket"):
                if column in row:
                    self.assertEqual(int(row[column]), 0, f"{cost} {column}")

    # --- the vendor -----------------------------------------------------------------------------------------------

    def test_the_vendor_lines(self):
        """Ten rows, the designer's table order, each (key, "heroic_hm", 3119); no row for a hard mode token (Q3 A:
        cost 3120 stays unused until the T1 sets exist), none for a Ragnaros trinket (those drop)."""
        self.assertEqual(len(self.vendors), 1)
        lines = self.vendors[0].items
        self.assertEqual([(line.key, line.tier, line.cost) for line in lines],
                         [(key, "heroic_hm", PIECE_COST) for key in HYDRAXIAN_KEYS])
        self.assertTrue(all(line.entry is None for line in lines))  # no bare entry, so no token
        self.assertFalse({line.key for line in lines} & set(RAGNAROS_HM_KEYS))
        self.assertNotIn(TOKEN_COST, {line.cost for line in lines})
        self.assertEqual(len({line.key for line in lines}), 10)

    def test_the_vendor_keys_are_the_hard_mode_items(self):
        """Every vendor key is a declared `mchm_` item on the hard mode ladder's one tier (HM's file)."""
        for key in HYDRAXIAN_KEYS:
            self.assertIn(key, self.items, f"{key}: no such item() (molten_core_hard_mode.py)")
            self.assertEqual(self.items[key].ladder.name, "raid_t1_hard_mode", key)
            self.assertEqual([t.name for t in self.items[key].ladder.tiers], ["heroic_hm"], key)
        # the five Ragnaros trinkets exist and are not sold
        for key in RAGNAROS_HM_KEYS:
            self.assertIn(key, self.items, key)
        self.assertEqual(len({k for k in self.items if k.startswith("mchm_")}), 15)

    def test_the_expansion_accepts_the_vendor(self):
        """`item_sets._expand_item_vendors` (the code generate.py runs) turns the declaration into ten npc_vendor rows:
        slots 0-9, the entry's own item, ExtendedCost 3119, maxcount 0, incrtime 0, and no error or warning, with fake
        resolved entries (the real ones come from the write run): in-memory stand-ins 1-10, outside every ids.yaml
        block and the item_minted block, so they never read as a probe."""
        fake = range(1, 11)
        decls = list(self.costs.values())
        out = item_sets.SetExpansion()
        item_sets._expand_item_costs(out, decls, id_blocks.IDS, set(self.csv))
        items = {key: SimpleNamespace(tiers=[SimpleNamespace(tier="heroic_hm", entry=fake[n])])
                 for n, key in enumerate(HYDRAXIAN_KEYS)}
        dsl = {"creature_template_edits": self.npc.creature_template_edits}
        vendor = [(self.vendors[0], {"id": ("item_vendor", HYDRAXIS), "_decl": self.vendors[0]})]
        item_sets._expand_item_vendors(out, vendor, items, dsl, set(self.csv), {})
        self.assertEqual(out.errors, [])
        self.assertEqual(out.warnings, [])  # the flag edit is declared, so the run is quiet
        self.assertEqual([(r["entry"], r["slot"], r["item"], r["ExtendedCost"], r["maxcount"], r["incrtime"])
                          for r in out.vendor_rows],
                         [(HYDRAXIS, n, fake[n], PIECE_COST, 0, 0) for n in range(10)])

    def test_a_token_is_never_sold_yet(self):
        """No npc_vendor row of the run names one of the four hard mode tokens (Q3 A)."""
        for line in self.vendors[0].items:
            self.assertFalse(line.key.startswith("mc_token_"), line.key)

    # --- Duke Hydraxis --------------------------------------------------------------------------------------------

    def test_the_vendor_flag_edit(self):
        """`creature_template_columns(13278, npcflag=131)` is the only creature declaration of the file: it owns the
        flag column and nothing else (131 = gossip 1 + questgiver 2 + vendor 128), and the vendor-flag check reads
        it."""
        edits = [e for e in self.npc.creature_template_edits if int(e["entry"]) == HYDRAXIS]
        self.assertEqual(len(edits), 1)
        self.assertEqual(int(edits[0]["npcflag"]), 131)
        self.assertEqual(set(edits[0].get("_update_columns") or ()), {"npcflag"})
        self.assertEqual(len(self.npc.creature_template_edits), 1)
        self.assertEqual(len(self.npc.creature_templates), 0)  # a column edit, never a full creature row
        self.assertTrue(int(edits[0]["npcflag"]) & 128)
        self.assertIs(item_sets._vendor_flag({"creature_template_edits": self.npc.creature_template_edits}, HYDRAXIS),
                      True)

    def test_no_stray_vendor_rows(self):
        """The replayed npc_vendor rows of Duke Hydraxis (base dump, migrations, pending and generated revs): none
        before the write run, exactly the ten declared rows (slots 0-9, ExtendedCost 3119) after it. Either state."""
        rows = trainer_state.load_replayed_table_rows(
            "npc_vendor", ("entry", "slot", "item", "maxcount", "incrtime", "ExtendedCost", "VerifiedBuild"),
            ("entry", "slot"))
        mine = sorted((r for r in rows if r["entry"] == HYDRAXIS), key=lambda r: r["slot"])
        self.assertIn(len(mine), (0, 10))
        for n, row in enumerate(mine):
            self.assertEqual((row["slot"], row["ExtendedCost"], row["maxcount"], row["incrtime"]),
                             (n, PIECE_COST, 0, 0))


class HydraxisGossipOptionTest(unittest.TestCase):
    """The hand SQL's gossip_menu_option row and what it must leave alone."""

    @classmethod
    def setUpClass(cls):
        cls.option = _insert(SQL_REV, "gossip_menu_option")
        cls.statements = _statements(SQL_REV)

    def test_the_row(self):
        """Menu 5065, option 2: "I want to browse your goods." (the stock vendor option's text and broadcast text 3370),
        icon 1, GOSSIP_OPTION_VENDOR (3), OptionNpcFlag 128, no action menu (the creature's own list), no box."""
        option = self.option
        self.assertEqual((option["MenuID"], option["OptionID"]), (MENU, 2))
        self.assertEqual(option["OptionText"], "I want to browse your goods.")
        self.assertEqual((option["OptionIcon"], option["OptionBroadcastTextID"], option["OptionType"],
                          option["OptionNpcFlag"]), (1, 3370, 3, 128))
        self.assertEqual((option["ActionMenuID"], option["ActionPoiID"], option["BoxCoded"], option["BoxMoney"],
                          option["BoxText"], option["BoxBroadcastTextID"]), (0, 0, 0, 0, "", 0))

    def test_the_sql_touches_nothing_else_of_the_menu(self):
        """The only statements on gossip_menu_option are the DELETE and INSERT of (5065, 2); no conditions row (G4: no
        reputation gate); the two quintessence options (0 and 1) and their conditions are untouched."""
        for statement in self.statements:
            if "gossip_menu_option" in statement and statement.startswith("DELETE"):
                self.assertRegex(statement, r"WHERE `MenuID` = 5065 AND `OptionID` = 2$")
        self.assertFalse([s for s in self.statements if "`conditions`" in s])
        self.assertFalse([s for s in self.statements if s.startswith("UPDATE") or "smart_scripts" in s])
        self.assertEqual(len([s for s in self.statements if s.startswith("DELETE FROM `gossip_menu_option`")]), 1)
        inserts = [s for s in self.statements if s.startswith("INSERT INTO `gossip_menu_option`")]
        self.assertEqual(len(inserts), 1)
        self.assertEqual(len(re.findall(r"\(5065, \d+,", inserts[0])), 1)  # one row

    def test_the_replayed_menu(self):
        """The menu as the repo's SQL leaves it (base dump, migrations, pending): options 0 and 1 are the stock
        quintessence options exactly, option 2 is this rev's row, nothing else sits on the menu; the base dump alone
        has no option 2 (it is free, whichever write state the checkout is in)."""
        columns = ("MenuID", "OptionID", "OptionIcon", "OptionText", "OptionBroadcastTextID", "OptionType",
                   "OptionNpcFlag", "ActionMenuID", "ActionPoiID", "BoxCoded", "BoxMoney", "BoxText",
                   "BoxBroadcastTextID", "VerifiedBuild")
        rows = trainer_state.load_replayed_table_rows("gossip_menu_option", columns, ("MenuID", "OptionID"))
        menu = {r["OptionID"]: r for r in rows if r["MenuID"] == MENU}
        self.assertEqual(sorted(menu), [0, 1, 2])
        self.assertEqual((menu[0]["OptionBroadcastTextID"], menu[0]["OptionType"], menu[0]["OptionNpcFlag"]),
                         (8666, 1, 2))  # Create Aqual Quintessence (Honored)
        self.assertEqual((menu[1]["OptionBroadcastTextID"], menu[1]["OptionType"], menu[1]["OptionNpcFlag"]),
                         (12363, 1, 2))  # Create Eternal Quintessence (Revered)
        for column, value in self.option.items():
            self.assertEqual(menu[2][column], value, column)
        base = (trainer_state.BASE_SQL_DIR / "gossip_menu_option.sql").read_text(encoding="utf-8")
        self.assertIsNone(re.search(r"\(5065,\s*2,", base), "the base dump already has option 2 of menu 5065")

    def test_the_sql_file_style(self):
        text = SQL_REV.read_text(encoding="utf-8")
        self.assertTrue(text.endswith("\n") and not text.endswith("\n\n"))
        self.assertNotIn("\r", text)
        for number, line in enumerate(text.splitlines(), 1):
            self.assertLessEqual(len(line), 120, f"line {number}")
            self.assertEqual(line, line.rstrip(), f"line {number}")
            self.assertNotIn("\t", line, f"line {number}")


if __name__ == "__main__":
    unittest.main()
