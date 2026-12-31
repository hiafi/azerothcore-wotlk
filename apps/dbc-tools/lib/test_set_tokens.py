"""
The usable set tokens (.agents/plans/set-tokens/set-tokens.PLAN.md): source/items/set_tokens.py and what the Haunted,
Molten and Zealot's tokens become with it (the families' own numbers are in test_haunted_set.py and its siblings).

Checks:
  - the spell 229000 Choose a Set: in its reservation, instant, no visual, not usable in combat, the approved text;
  - the archetype order: every family's window lists the ten archetypes in one order;
  - the choices: 92 token tiers (Haunted 40, Molten 40, Zealot's 12) x 10 sets = 920 rows, each the set's piece of
    the token's slot at the token's tier, with the token's own cost id;
  - the 27 Tier 1 tokens stay inert;
  - the table's CREATE TABLE names exactly the emitted columns and key, in a file DBUpdater applies before the rows,
    and the cache id only ever goes up.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_set_tokens.py
"""

from __future__ import annotations

import re
import sys
import unittest
from collections import Counter
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import item_ids, item_sets  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import sets as S  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

SPELL = 229000
FAMILIES = {"haunted": (8, 5), "molten": (8, 5), "zealot": (3, 4)}  # token prefix -> (slots, tiers)
SQL_DIRS = [TOOL_ROOT.parents[1] / "data" / "sql" / "updates" / d for d in ("db_world", "pending_db_world")]
NOT_IN_COMBAT = 0x10000000


class SetTokensTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load_items_registry()
        cls.spell = next(e for e in reg.spells if int(e["id"]) == SPELL)
        cls.scripts = [r for r in reg.spell_script_names if int(r["spell_id"]) == SPELL]
        decls = [e["_decl"] for e in reg.item_set_declarations]
        cls.sets = {d.set_id: d for d in decls if isinstance(d, S.ItemSetDecl)}
        cls.tokens = {d.key: d for d in decls if isinstance(d, S.SetTokenDecl)}
        cls.live = id_blocks.spell_tables.load_live_item_template_rows()
        # The pieces as the lock mints them: item key -> its tier entries, the slot from the base or like= row.
        tiers: dict[str, list] = {}
        for line in item_ids.load_lock().lines:
            tiers.setdefault(line.key, []).append(SimpleNamespace(tier=line.tier, entry=line.entry))
        cls.items = {}
        for entry in reg.item_declarations:
            decl = entry["_decl"]
            source = cls.live[decl.base if decl.base is not None else decl.like]
            cls.items[decl.key] = SimpleNamespace(decl=decl, inventory_type=int(source["InventoryType"]),
                                                  tiers=tiers.get(decl.key, []))

    def test_the_spell(self):
        self.assertEqual(id_blocks.out_of_reservation("set_tokens", {"spell": [SPELL]}), [])
        spell = self.spell["_spell"]
        self.assertEqual((spell.name, spell.cast_time_ms, spell.cooldown_ms, spell.duration_ms),
                         ("Choose a Set", 0, 0, 0))
        self.assertTrue(spell.attributes & NOT_IN_COMBAT)
        raw = spell.raw_overrides
        self.assertEqual(raw["Description_Lang_enUS"], "Choose a set and receive its piece for this slot.")
        self.assertEqual((raw["CastingTimeIndex"], raw.get("SpellVisualID_1", 0)), (1, 0))
        self.assertEqual(self.scripts, [])  # the item script answers the click, no SpellScript

    def test_every_family_lists_the_archetypes_in_one_order(self):
        orders = {}
        for key, token in self.tokens.items():
            if token.sets:
                orders.setdefault(tuple(self.sets[s].archetype for s in token.sets), []).append(key)
        self.assertEqual(len(orders), 1, orders)
        (order,) = orders
        self.assertEqual((len(set(order)), order[0], order[-1]), (10, "Cloth Intellect", "Plate Intellect"))

    def test_choices(self):
        out = item_sets.SetExpansion()
        item_sets._expand_token_choices(out, self.tokens, self.sets, self.items, {SPELL})
        self.assertEqual(out.errors, [])
        self.assertEqual(len(out.choice_rows), 920)
        self.assertEqual(len({(r["token"], r["set_id"]) for r in out.choice_rows}), 920)
        self.assertEqual(set(Counter(r["token"] for r in out.choice_rows).values()), {10})
        by_token = {entry: (token, tier) for token in self.tokens.values() for tier, entry in token.entries}
        tier_of = {t.entry: (item, t.tier) for item in self.items.values() for t in item.tiers}
        for row in out.choice_rows:
            token, tier = by_token[row["token"]]
            item, item_tier = tier_of[row["item"]]
            self.assertEqual(item_tier, tier, row)
            self.assertIn(item.inventory_type, token.slots, row)
            self.assertIn(item.decl.key, self.sets[row["set_id"]].items, row)
            self.assertEqual((row["cost"], row["position"]), (token.cost(tier), token.sets.index(row["set_id"])), row)

    def test_which_tokens_are_usable(self):
        usable = {k for k, t in self.tokens.items() if t.sets}
        for prefix, (slots, tiers) in FAMILIES.items():
            mine = [t for k, t in self.tokens.items() if k.startswith(f"{prefix}_token_")]
            self.assertEqual((len(mine), {len(t.entries) for t in mine}), (slots, {tiers}))
            self.assertTrue(all(t.use_spell == SPELL and t.key in usable for t in mine))
        inert = [t for k, t in self.tokens.items() if k not in usable]
        self.assertEqual(sum(len(t.entries) for t in inert), 27)
        self.assertTrue(all(t.key.startswith(("zg_token_", "mc_token_")) and t.use_spell is None for t in inert))

    def test_the_hand_sql(self):
        files = [p for d in SQL_DIRS for p in d.glob("*.sql")
                 if "EXISTS `set_token_choice`" in p.read_text(encoding="utf-8")]
        self.assertEqual(len(files), 1, files)
        text = files[0].read_text(encoding="utf-8")
        body = text[text.index("EXISTS `set_token_choice`"):]
        self.assertEqual(tuple(re.findall(r"^  `(\w+)` \w", body, re.MULTILINE)), item_sets.SET_TOKEN_CHOICE_COLUMNS)
        spec = next(s for s in item_sets.SET_TABLES if s.name == "set_token_choice")
        self.assertIn("PRIMARY KEY (" + ", ".join(f"`{c}`" for c in spec.key_columns) + ")", text)
        self.assertNotIn("DROP TABLE", text)  # a re-applied file must not empty the generated rows
        new, guard = re.search(r"UPDATE `version` SET `cache_id` = (\d+) WHERE `cache_id` < (\d+);", text).groups()
        self.assertEqual(new, guard)
        for d in SQL_DIRS:  # the rows' files come after the table's in DBUpdater's order
            for path in d.glob("*.sql"):
                if "INSERT INTO `set_token_choice`" in path.read_text(encoding="utf-8"):
                    self.assertTrue(d.name == "pending_db_world" and files[0].parent.name == "db_world"
                                    or d == files[0].parent and path.name > files[0].name, path)


if __name__ == "__main__":
    unittest.main()
