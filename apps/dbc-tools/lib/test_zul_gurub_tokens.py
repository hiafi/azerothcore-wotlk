"""
The Zul'Gurub tier set tokens (the gear stage): source/items/zul_gurub_tokens.py, five `set_token()` declarations on
the `raid_t1_set` ladder, fifteen item_template rows.

Checks:
  - the five tokens: names (Z11 A), slots (wrist 9, waist 6, shoulders 3, legs 7, neck 2: the neck token is accepted
    because `ARMOR_SLOTS` has a neck, Z12 A), the description, the look donors (free stock class 15 tokens, none shared
    with another token or another declaration, none a crafting look donor);
  - the ladder and the tier names: `normal`, `heroic`, `heroic_hm` (Normal 66, Heroic 76 with the flag, Hard Mode 81),
    Epic on every tier (Z11 A with Z1 B: the tokens follow the piece), required level 60, no class restriction, the
    tier names equal the dungeon ladders' so a vendor prices a piece by the token of its tier name;
  - the ids: entries 70630-70644 inside the widened `item_set_token` block, costs 3092-3106 inside
    `item_extended_cost`, slot-major over the tiers, none taken by another entry;
  - the rows `item_sets` builds: 15 rows, the right level, quality, flags, name and description, and 15 extended cost
    rows of one token each;
  - the tier labels: 10 rows (5 Normal, 5 Hard Mode), Heroic takes the flag.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_tokens.py
"""

from __future__ import annotations

import csv
import importlib.util
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import item_sets  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import sets as sets_dsl  # noqa: E402
from lib.dsl.items import Quality  # noqa: E402
from lib.dsl.sets import SetTokenDecl  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

TIERS = ("normal", "heroic", "heroic_hm")
LEVELS = {"normal": 66, "heroic": 76, "heroic_hm": 81}
HEROIC_TOOLTIP_FLAG = 0x8
# key -> (name, InventoryType, look donor, first entry, first cost): slot-major over the tiers.
TOKENS = {
    "zg_token_wrist": ("Wristband of the Gurubashi", 9, 22369, 70630, 3092),
    "zg_token_waist": ("Waistcord of the Gurubashi", 6, 22370, 70633, 3095),
    "zg_token_shoulders": ("Mantle of the Gurubashi", 3, 29762, 70636, 3098),
    "zg_token_legs": ("Legwraps of the Gurubashi", 7, 22366, 70639, 3101),
    "zg_token_neck": ("Pendant of the Zandalar Tribe", 2, 19787, 70642, 3104),
}
DESCRIPTION = "Turn it in at a tier set quartermaster for the matching piece of any T1 set."
NECK_DESCRIPTION = "Turn it in at a tier set quartermaster for the matching Zandalar neck."


def _items_csv_ids() -> set[int]:
    with (TOOL_ROOT / "source" / "items.csv").open(encoding="utf-8", newline="") as handle:
        return {int(row["id"]) for row in csv.DictReader(handle)}


class ZulGurubTokensTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        decls = [e["_decl"] for e in cls.reg.item_set_declarations]
        cls.tokens = {d.key: d for d in decls if isinstance(d, SetTokenDecl) and d.key.startswith("zg_token_")}
        cls.other_tokens = [d for d in decls if isinstance(d, SetTokenDecl) and not d.key.startswith("zg_token_")]
        cls.rows = id_blocks.spell_tables.load_live_item_template_rows()
        cls.items = [e["_decl"] for e in cls.reg.item_declarations]
        cls.out = item_sets.SetExpansion()
        cls.names = item_sets._expand_tokens(cls.out, cls.tokens, id_blocks.IDS, cls.rows,
                                             SimpleNamespace(items=[]), _items_csv_ids())

    # --- the tokens -----------------------------------------------------------------------------------------------

    def test_the_tokens(self):
        self.assertEqual(set(self.tokens), set(TOKENS))
        self.assertEqual(len(self.tokens), 5)
        for key, (name, inv_type, donor, entry, cost) in TOKENS.items():
            token = self.tokens[key]
            self.assertEqual(token.name, name, key)
            self.assertEqual(token.slots, (inv_type,), key)
            self.assertEqual(token.like, donor, key)
            self.assertEqual(token.description, NECK_DESCRIPTION if key == "zg_token_neck" else DESCRIPTION, key)
            self.assertNotRegex(token.description, r"[\"'\\]", key)
            self.assertEqual(token.columns, (), key)  # nothing beyond the declaration and the tier
            self.assertEqual(token.ladder.name, "raid_t1_set", key)
            self.assertEqual([t for t, _ in token.entries], list(TIERS), key)
            self.assertEqual([t for t, _ in token.costs], list(TIERS), key)
            for n, tier in enumerate(TIERS):
                self.assertEqual(token.entry(tier), entry + n, f"{key} {tier}")
                self.assertEqual(token.cost(tier), cost + n, f"{key} {tier}")
            self.assertEqual((token.ilvl, int(token.quality), token.required_level), (66, int(Quality.EPIC), 60), key)

    def test_the_ladder(self):
        """Normal 66, Heroic 76 (flag 0x8, no label), Hard Mode 81 (label "Hard Mode"), steps 0, 1, 2, Epic on every
        tier (the token follows its piece, a confirm question for the user)."""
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
        ladder's three names are the dungeon ladders' and the list ladder's."""
        path = TOOL_ROOT / "source" / "items" / "ladders.py"
        spec = importlib.util.spec_from_file_location("zg_tokens_ladders", path)
        ladders = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(ladders)

        def names(ladder):
            return {t.name for t in ladder.tiers}

        self.assertEqual(names(ladders.RAID_T1), {"normal", "heroic"})
        self.assertEqual(names(ladders.RAID_T1_HARD_MODE), {"heroic_hm"})
        self.assertLessEqual(set(TIERS), names(ladders.VANILLA_DUNGEON) | names(ladders.VANILLA_HARD_MODE))
        self.assertEqual(set(TIERS), names(ladders.RAID_T1) | names(ladders.RAID_T1_HARD_MODE))

    def test_the_neck_token_is_accepted(self):
        """Z12 A: `ARMOR_SLOTS` has a neck (WP-0), so a neck token declares; a ring still does not."""
        self.assertEqual(sets_dsl.ARMOR_SLOTS[2], "neck")
        self.assertNotIn(11, sets_dsl.ARMOR_SLOTS)
        self.assertEqual(self.tokens["zg_token_neck"].slots, (2,))
        self.assertEqual({s for t in self.tokens.values() for s in t.slots}, {9, 6, 3, 7, 2})
        self.assertTrue({9, 6, 3, 7, 2} <= set(sets_dsl.ARMOR_SLOTS))

    # --- ids -------------------------------------------------------------------------------------------------------

    def test_ids(self):
        blocks = id_blocks.IDS
        low, high = blocks["item_set_token"]["start"], blocks["item_set_token"]["end"]
        cost_low, cost_high = blocks["item_extended_cost"]["start"], blocks["item_extended_cost"]["end"]
        self.assertEqual((low, high), (70500, 70699))
        entries = [t.entry(tier) for t in self.tokens.values() for tier in TIERS]
        costs = [t.cost(tier) for t in self.tokens.values() for tier in TIERS]
        self.assertEqual(sorted(entries), list(range(70630, 70645)))
        self.assertEqual(sorted(costs), list(range(3092, 3107)))
        self.assertTrue(all(low <= e <= high for e in entries))
        self.assertTrue(all(cost_low <= c <= cost_high for c in costs))
        # slot-major: slot i (wrist 0 .. neck 4), tier n
        for i, token in enumerate(self.tokens.values()):
            self.assertEqual([token.entry(tier) for tier in TIERS], [70630 + 3 * i + n for n in range(3)])
        # nothing else takes them: no live row, no items.csv row, no other declaration, no other token
        # a live row there is only the deployed token itself (ZG went live 2026-12-05)
        names = {t.entry(tier): t.name for t in self.tokens.values() for tier in TIERS}
        self.assertFalse({e for e in entries if e in self.rows and self.rows[e]["name"] != names[e]},
                         "a live item_template row")
        self.assertFalse(set(entries) & _items_csv_ids())
        other_entries = {e for t in self.other_tokens for _, e in t.entries}
        self.assertFalse(set(entries) & other_entries)
        other_costs = {c for t in self.other_tokens for _, c in t.costs}
        self.assertFalse(set(costs) & other_costs)

    def test_the_item_sets_expansion_accepts_them(self):
        """`item_sets._expand_tokens` (the same code generate.py runs) has no error for the five tokens."""
        self.assertEqual(self.out.errors, [])
        self.assertEqual(len(self.out.token_rows), 15)
        self.assertEqual(len(self.out.cost_rows), 15)
        self.assertEqual(sorted(self.names), list(range(70630, 70645)))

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
                cost = costs[first_cost + n]
                self.assertEqual((int(cost["ItemID_1"]), int(cost["ItemCount_1"])), (first + n, 1), label)
                self.assertEqual(sum(int(cost[f"ItemCount_{i}"]) for i in range(2, 6)), 0, label)

    def test_no_token_carries_a_donor_spell(self):
        """ZGG-R B1: the neck's donor 19787 (Presence of Sight) has a Use that enchants the head or legs and is
        consumed. No tier of any token (these five and every other family's) keeps a donor's spell column or
        PLAYERCAST flag: a token with sets= carries Choose a Set (229000) alone, every other one nothing."""
        donor = self.rows[TOKENS["zg_token_neck"][2]]
        self.assertNotEqual(int(donor["spellid_1"]), 0, "the neck donor no longer has a spell; the test lost its case")
        every = {d.key: d for d in (*self.tokens.values(), *self.other_tokens)}
        out = item_sets.SetExpansion()
        item_sets._expand_tokens(out, every, id_blocks.IDS, self.rows, SimpleNamespace(items=[]), _items_csv_ids())
        self.assertEqual(out.errors, [])
        self.assertEqual(len(out.token_rows), sum(len([s for s in d.ladder.tiers if not s.deferred])
                                                  for d in every.values()))
        defaults = id_blocks.spell_tables.ITEM_TEMPLATE_DEFAULTS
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
        """Ten label rows (Normal and Hard Mode on each token, five of each), Heroic takes the flag."""
        labels = item_sets._token_labels(self.tokens)
        self.assertEqual(len(labels), 10)
        for token in self.tokens.values():
            self.assertEqual(labels[token.entry("normal")], "Normal")
            self.assertEqual(labels[token.entry("heroic_hm")], "Hard Mode")
            self.assertNotIn(token.entry("heroic"), labels)
        self.assertEqual(sorted(set(labels.values())), ["Hard Mode", "Normal"])

    # --- look donors and names --------------------------------------------------------------------------------------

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
        # the names are free in the live item_template and in every other set token and item declaration
        own = set(range(70630, 70645))  # the deployed tokens themselves
        live = {row["name"] for entry, row in self.rows.items() if entry not in own}
        declared = {d.name for d in self.items if d.name} | {t.name for t in self.other_tokens}
        for key, (name, *_rest) in TOKENS.items():
            self.assertNotIn(name, live, key)
            self.assertNotIn(name, declared, key)
            self.assertTrue(re.fullmatch(r"[A-Z][A-Za-z' ]+", name), key)


if __name__ == "__main__":
    unittest.main()
