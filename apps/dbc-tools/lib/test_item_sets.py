"""
Dungeon sets (lib/dsl/sets.py, lib/item_sets.py): item sets, set tokens and token vendors.

Checks:
  - the DSL: item_set() / set_token() / set_vendor() refuse bad thresholds, duplicates, tiers the ladder does not
    have, non-armor slots, owned token columns, and register under their own ids (a duplicate is a DuplicateIdError);
  - item sets: a stock set keeps its stock name and gets the declared bonuses (stock bonuses gone), a new set needs
    a name and an id from the `item_set` block, the item list is each piece's first tier, every tier of a piece must
    carry the set's itemset, a piece sits in one set only, a piece is armor, a neck or a ring (Dire Maul's jewelry
    sets; trinkets and cloaks refused);
  - tokens: one row per non-deferred ladder tier, copied from the like= token, the tier's level and quality (the
    first tier: the token's own), the Heroic flag only on the heroic tier, the tier label on the others, one Item.dbc
    entry and one ItemExtendedCost row (one token of that tier) each, ids inside their blocks and never taken twice;
  - token choices: a token with sets= gets the Use spell, the PLAYERCAST flag and the item script on every tier and one
    set_token_choice row per tier and set in display order; a token without them keeps nothing of its donor's Use; a set
    needs exactly one piece in the slot, minted on every tier;
  - vendors: every tier of every piece of its sets at the token of the piece's slot and tier, ordered tier, slot,
    set; the 150 / 255 row limits; a slot no token buys is an error;
  - item costs and item vendors (Molten Core gear stage WP-0): `item_cost()` is one ItemExtendedCost row (the currency
    item and its count, no honor or arena), inside the block and never a token's id; `item_vendor()` lists keys at a
    tier or bare entries at a declared cost, in order, refuses an unknown cost, key, tier or item and a double listing,
    and accepts a stock vendor whose flag a `creature_template_columns()` edit sets (set vendors too);
  - rendering: the four tables are emitted as DELETE + INSERT of the rows that differ from live, silent on a rerun,
    and the ItemSet / ItemExtendedCost rows pack into their client files.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_item_sets.py
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfile, item_set_members, item_sets, spell_tables, state  # noqa: E402
from lib import test_item_emit as E  # noqa: E402
from lib import test_item_variants as F  # noqa: E402
from lib.dsl import items as D  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl import sets as S  # noqa: E402

IDS_CFG = {
    **F.IDS_CFG, "item_set_token": {"start": 70500, "end": 70599}, "item_set": {"start": 1000, "end": 1099},
    "item_extended_cost": {"start": 3000, "end": 3199},
}
TOKEN_LOOK = 22353
NECK = 1157  # a neck row (InventoryType 2): Zul'Gurub gear Z12 A


def live_rows() -> dict[int, dict]:
    rows = E.live_rows()
    rows[TOKEN_LOOK] = F._row(TOKEN_LOOK, name="Desecrated Helmet", Quality=4, ItemLevel=60, RequiredLevel=60,
                              bonding=1, stackable=1, AllowableClass=9,  # the Warrior/Rogue look
                              **{"class": 15, "subclass": 0, "InventoryType": 0, "displayid": 35336,
                                 "Material": -1})
    rows[NECK] = F._row(NECK, ItemLevel=22, **{"class": 4, "subclass": 0, "InventoryType": 2})
    return rows


def stock_set(set_id: int = 161, name: str = "Defias Leather") -> dict:
    row = item_sets._empty_row(item_sets.ITEMSET)
    row.update(ID=set_id, Name_Lang_enUS=name, Name_Lang_Mask=item_sets.NAME_LANG_MASK, ItemID_1=10403,
               ItemID_2=10399, SetSpellID_1=7516, SetThreshold_1=2, SetSpellID_2=7517, SetThreshold_2=3)
    return row


def belt(**kw) -> D.ItemDecl:
    args = dict(base=10403, primary="Agility (Solo)", secondary="Crit (Solo)", ladder=F.ladder_dungeon())
    args.update(kw)
    return D.item("set_belt", **args)


def girdle(**kw) -> D.ItemDecl:
    args = dict(itemset=1000)
    args.update(kw)
    return F.girdle(**args)


def neck(**kw) -> D.ItemDecl:
    args = dict(base=NECK, secondary="Crit (Solo)", ladder=F.ladder_dungeon(), itemset=1000)
    args.update(kw)
    return D.item("set_neck", **args)


def token(key: str = "tok_waist", slots=(6,), base: int = 70500, cost: int = 3000, **kw) -> S.SetTokenDecl:
    ladder = kw.pop("ladder", F.ladder_dungeon())
    names = [t.name for t in ladder.tiers if not t.deferred]
    args = dict(name="Haunted Belt", slots=slots, ladder=ladder, like=TOKEN_LOOK, ilvl=60,
                quality=D.Quality.RARE, required_level=0, description="Trade it.",
                entries={t: base + n for n, t in enumerate(names)}, costs={t: cost + n for n, t in enumerate(names)})
    args.update(kw)
    return S.set_token(key, **args)


def run(items, set_decls, rows=None, stock=None, creatures=(), edits=(), csv_ids=()):
    rows = rows if rows is not None else live_rows()
    tbl = E.tables()
    tbl["item_slot_mult"][(2,)] = {"mult": 0.5625}  # the neck slot, like the ring's (the fixture table has no neck)
    exp, em = E.run(items, rows=rows, tbl=tbl)
    assert not exp.errors and not em.errors, (exp.errors, em.errors)
    dsl = {"item_set_declarations": [{"id": ("x", n), "_decl": d} for n, d in enumerate(set_decls)],
           "spells": [{"id": 205700}, {"id": 205701}], "creature_templates": list(creatures),
           "creature_template_edits": list(edits)}
    out = item_sets.expand(dsl, exp, em, ids_cfg=IDS_CFG, live_item_rows=rows, base_dir=Path("/nonexistent"),
                           stock_sets={161: stock_set()} if stock is None else stock, items_csv_ids=csv_ids)
    return exp, em, out, dsl


VENDOR = {"entry": 300480, "npcflag": 128}


class DslTest(unittest.TestCase):
    def test_item_set_rules(self):
        S.item_set(1000, name="Ok", items=("a", "b", "c"), bonuses=((3, 205700),))
        with self.assertRaisesRegex(S.SetDeclarationError, "threshold"):
            S.item_set(1000, name="X", items=("a", "b"), bonuses=((3, 205700),))
        with self.assertRaisesRegex(S.SetDeclarationError, "twice"):
            S.item_set(1000, name="X", items=("a", "a"), bonuses=((1, 205700),))
        with self.assertRaisesRegex(S.SetDeclarationError, "bonuses"):
            S.item_set(1000, name="X", items=("a",), bonuses=())
        with self.assertRaisesRegex(S.SetDeclarationError, "bonus spell"):
            S.item_set(1000, name="X", items=("a", "b"), bonuses=((1, 205700), (2, 205700)))
        with self.assertRaisesRegex(S.SetDeclarationError, "17"):
            S.item_set(1000, name="X", items=tuple(f"i{n}" for n in range(18)), bonuses=((1, 205700),))

    def test_token_rules(self):
        token()
        with self.assertRaisesRegex(S.SetDeclarationError, "exactly the ladder's tiers"):
            token(entries={"normal": 70500})
        with self.assertRaisesRegex(S.SetDeclarationError, "armor InventoryTypes"):
            token(slots=(12,))
        with self.assertRaisesRegex(S.SetDeclarationError, "come from the declaration"):
            token(ItemLevel=60)
        with self.assertRaisesRegex(S.SetDeclarationError, "always -1"):
            token(AllowableClass=1)
        with self.assertRaisesRegex(S.SetDeclarationError, "only spell is use_spell="):
            token(spellid_1=24164)  # ZGG-R B1: never the donor's
        with self.assertRaisesRegex(S.SetDeclarationError, "come from the declaration"):
            token(ScriptName="item_other")
        with self.assertRaisesRegex(S.SetDeclarationError, "first tier"):
            token(ilvl=None)
        with self.assertRaisesRegex(S.SetDeclarationError, "distinct"):
            token(costs={"normal": 3000, "heroic": 3000, "empowered_1": 3002})

    def test_usable_token_rules(self):
        decl = token(sets=(1000, 161), use_spell=205700)
        self.assertEqual((decl.sets, decl.use_spell), ((1000, 161), 205700))
        self.assertEqual((token().sets, token().use_spell), ((), None))
        for bad in (dict(sets=(161, 161)), dict(sets=161), dict(sets=("161",)), dict(sets=(0,))):
            with self.assertRaisesRegex(S.SetDeclarationError, "distinct item_set"):
                token(use_spell=205700, **bad)
        for bad in (dict(sets=(161,)), dict(use_spell=205700)):
            with self.assertRaisesRegex(S.SetDeclarationError, "go together"):
                token(**bad)
        with self.assertRaisesRegex(S.SetDeclarationError, "not a spell id"):
            token(sets=(161,), use_spell="205700")

    def test_archetype_is_one_line(self):
        args = dict(items=("a",), bonuses=((1, 205700),))
        self.assertEqual(S.item_set(1000, archetype="Leather Tank", **args).archetype, "Leather Tank")
        self.assertIsNone(S.item_set(1000, **args).archetype)
        with self.assertRaisesRegex(S.SetDeclarationError, "archetype="):
            S.item_set(1000, archetype=" ", **args)

    def test_neck_token_accepted_ring_and_non_armor_refused(self):
        token(slots=(2,))  # Z12 A: a neck token
        self.assertEqual(S.ARMOR_SLOTS[2], "neck")
        for inventory_type in (11, 12, 16):  # ring, trinket, cloak
            with self.assertRaisesRegex(S.SetDeclarationError, "armor InventoryTypes"):
                token(slots=(inventory_type,))

    def test_vendor_rules(self):
        S.set_vendor(300480, sets=(181,), tokens=("tok",))
        with self.assertRaisesRegex(S.SetDeclarationError, "sets="):
            S.set_vendor(300480, sets=(), tokens=("tok",))
        with self.assertRaisesRegex(S.SetDeclarationError, "tokens="):
            S.set_vendor(300480, sets=(181,), tokens=("tok", "tok"))
        with self.assertRaisesRegex(S.SetDeclarationError, "tiers="):
            S.set_vendor(300480, sets=(181,), tokens=("tok",), tiers=("heroic", "heroic"))
        with self.assertRaisesRegex(S.SetDeclarationError, "tiers="):
            S.set_vendor(300480, sets=(181,), tokens=("tok",), tiers=())

    def test_registers_under_own_ids(self):
        reg = registry.Registry()
        previous = registry._active
        registry._active = reg
        try:
            S.item_set(1000, name="X", items=("a",), bonuses=((1, 205700),))
            token()
            S.set_vendor(300480, sets=(1000,), tokens=("tok_waist",))
            with self.assertRaises(registry.DuplicateIdError):
                S.item_set(1000, name="Y", items=("b",), bonuses=((1, 205701),))
            with self.assertRaises(registry.DuplicateIdError):
                token()
        finally:
            registry._active = previous
        self.assertEqual([e["id"] for e in reg.item_set_declarations],
                         [("set", 1000), ("token", "tok_waist"), ("vendor", 300480)])


class ItemSetTest(unittest.TestCase):
    def test_stock_set_keeps_name_and_gets_the_bonuses(self):
        exp, _, out, dsl = run([belt()], [S.item_set(161, items=("set_belt",), bonuses=((1, 205700),))])
        self.assertFalse(out.errors, out.errors)
        (row,) = out.set_rows
        self.assertEqual((row["ID"], row["Name_Lang_enUS"], row["ItemID_1"], row["ItemID_2"]),
                         (161, "Defias Leather", 10403, 0))
        self.assertEqual([(row[f"SetSpellID_{n}"], row[f"SetThreshold_{n}"]) for n in (1, 2, 3)],
                         [(205700, 1), (0, 0), (0, 0)])  # the stock 7516 / 7517 bonuses are gone
        self.assertEqual(dsl["item_set_rows"], out.set_rows)

    def test_new_set_from_its_block_lists_first_tiers(self):
        exp, _, out, _ = run([girdle()], [S.item_set(1000, name="Protector's", items=("dm_girdle",),
                                                     bonuses=((1, 205700),))])
        self.assertFalse(out.errors, out.errors)
        first = exp.items[0].tiers[0].entry
        self.assertEqual((out.set_rows[0]["Name_Lang_enUS"], out.set_rows[0]["ItemID_1"]), ("Protector's", first))

    def test_neck_piece_is_accepted(self):
        exp, _, out, _ = run([neck()], [S.item_set(1000, name="Zandalar", items=("set_neck",),
                                                   bonuses=((1, 205700),))])
        self.assertFalse(out.errors, out.errors)
        self.assertEqual(out.set_rows[0]["ItemID_1"], exp.items[0].tiers[0].entry)

    def test_ring_piece_is_accepted_beside_a_neck(self):
        """Dire Maul gear: a 2 piece jewelry set, a ring and a neck, one bonus at 2; every tier of both carries it."""
        exp, _, out, _ = run([E.ring(itemset=1000, unique_equip=True), neck()],
                             [S.item_set(1000, name="Jewelry", items=("dm_ring", "set_neck"),
                                         bonuses=((2, 205700),))])
        self.assertFalse(out.errors, out.errors)
        by_key = {item.decl.key: item for item in exp.items}
        self.assertEqual((out.set_rows[0]["ItemID_1"], out.set_rows[0]["ItemID_2"]),
                         (by_key["dm_ring"].tiers[0].entry, by_key["set_neck"].tiers[0].entry))
        self.assertEqual((out.set_rows[0]["SetSpellID_1"], out.set_rows[0]["SetThreshold_1"]), (205700, 2))
        self.assertEqual(out.members[1000]["pieces"][0], [t.entry for t in by_key["dm_ring"].tiers])
        self.assertEqual(S.PIECE_SLOTS[11], "finger")
        self.assertTrue(set(S.ARMOR_SLOTS) < set(S.PIECE_SLOTS))

    def test_ring_piece_must_still_carry_the_set_on_every_tier(self):
        _, _, out, _ = run([E.ring(itemset=0)], [S.item_set(1000, name="X", items=("dm_ring",),
                                                            bonuses=((1, 205700),))])
        self.assertIn("has itemset 0", " ".join(out.errors))
        self.assertNotIn("is not armor", " ".join(out.errors))

    def test_trinket_piece_still_refused(self):
        decl = D.item("set_odd", base=19147, secondary="Crit (Solo)", ladder=F.ladder_dungeon(), itemset=1000)
        _, _, out, _ = run([decl], [S.item_set(1000, name="X", items=("set_odd",), bonuses=((1, 205700),))])
        self.assertIn("is not armor or a ring (InventoryType 12)", " ".join(out.errors))
        self.assertNotIn(12, S.PIECE_SLOTS)
        self.assertNotIn(16, S.PIECE_SLOTS)  # a cloak

    def test_members_list_every_tier_of_every_piece(self):
        exp, _, out, _ = run([girdle()], [S.item_set(1000, name="Protector's", items=("dm_girdle",),
                                                     bonuses=((1, 205701), (1, 205700)))])
        self.assertFalse(out.errors, out.errors)
        entries = [t.entry for t in exp.items[0].tiers]
        self.assertGreater(len(entries), 1)
        self.assertEqual(out.members, {1000: {"name": "Protector's", "bonuses": [(1, 205700), (1, 205701)],
                                              "pieces": [entries]}})

    def test_members_name_and_archetype(self):
        """A stock set's name is the stock ItemSet.dbc row's; an archetype is there only when declared."""
        _, _, out, _ = run([belt(), girdle()], [
            S.item_set(161, items=("set_belt",), bonuses=((1, 205700),), archetype="Leather Agility"),
            S.item_set(1000, name="Protector's", items=("dm_girdle",), bonuses=((1, 205701),))])
        self.assertFalse(out.errors, out.errors)
        self.assertEqual((out.members[161]["name"], out.members[161]["archetype"]),
                         ("Defias Leather", "Leather Agility"))
        self.assertEqual(out.members[1000]["name"], "Protector's")
        self.assertNotIn("archetype", out.members[1000])

    def test_new_set_rules(self):
        _, _, out, _ = run([girdle()], [S.item_set(1000, items=("dm_girdle",), bonuses=((1, 205700),))])
        self.assertIn("needs name=", " ".join(out.errors))
        _, _, out, _ = run([girdle(itemset=500)], [S.item_set(500, name="X", items=("dm_girdle",),
                                                              bonuses=((1, 205700),))])
        self.assertIn("item_set block", " ".join(out.errors))

    def test_every_tier_must_carry_the_set(self):
        _, _, out, _ = run([belt(overrides={"heroic": {"itemset": 0}})],
                           [S.item_set(161, items=("set_belt",), bonuses=((1, 205700),))])
        self.assertIn("tier 'heroic'", " ".join(out.errors))
        _, _, out, _ = run([girdle(itemset=0)], [S.item_set(1000, name="X", items=("dm_girdle",),
                                                             bonuses=((1, 205700),))])
        self.assertIn("has itemset 0", " ".join(out.errors))

    def test_one_set_per_piece_and_known_keys(self):
        _, _, out, _ = run([belt()], [S.item_set(161, items=("set_belt",), bonuses=((1, 205700),)),
                                      S.item_set(1000, name="X", items=("set_belt",), bonuses=((1, 205701),))])
        self.assertIn("already in item_set(161)", " ".join(out.errors))
        _, _, out, _ = run([belt()], [S.item_set(161, items=("nope",), bonuses=((1, 205700),))])
        self.assertIn("not a resolved item() key", " ".join(out.errors))

    def test_undeclared_bonus_spell_warns(self):
        _, _, out, _ = run([belt()], [S.item_set(161, items=("set_belt",), bonuses=((1, 99999),))])
        self.assertFalse(out.errors)
        self.assertIn("99999", " ".join(out.warnings))


class TokenTest(unittest.TestCase):
    def test_rows_per_tier(self):
        _, em, out, _ = run([belt()], [token()])
        self.assertFalse(out.errors, out.errors)
        rows = {r["entry"]: r for r in out.token_rows}
        self.assertEqual(sorted(rows), [70500, 70501, 70502])
        self.assertEqual([(rows[e]["ItemLevel"], rows[e]["Quality"], rows[e]["RequiredLevel"], rows[e]["Flags"])
                          for e in sorted(rows)], [(60, 3, 0, 0), (66, 4, 60, 8), (76, 4, 60, 0)])
        for row in rows.values():
            self.assertEqual((row["name"], row["class"], row["displayid"], row["bonding"], row["description"]),
                             ("Haunted Belt", 15, 35336, 1, "Trade it."))
            # usable by every class and race, even when the like= token is class-restricted
            self.assertEqual((row["AllowableClass"], row["AllowableRace"]), (-1, -1))
        minted = {r["entry"] for r in em.template_rows}
        self.assertTrue(set(rows) <= minted)
        self.assertEqual({e["id"] for e in em.dbc_entries} & set(rows), set(rows))
        self.assertEqual({k: v for k, v in em.labels.items() if k in rows},
                         {70500: "Normal", 70502: "Molten Empowered"})  # Heroic is the flag's own line
        self.assertEqual([(c["ID"], c["ItemID_1"], c["ItemCount_1"]) for c in out.cost_rows],
                         [(3000, 70500, 1), (3001, 70501, 1), (3002, 70502, 1)])

    def test_deferred_tier_is_skipped(self):
        ladder = F.ladder_dungeon(deferred=True)
        _, _, out, _ = run([belt()], [token(ladder=ladder)])
        self.assertFalse(out.errors, out.errors)
        self.assertEqual(sorted(r["entry"] for r in out.token_rows), [70500, 70501])

    def test_ids_in_their_blocks_and_free(self):
        _, _, out, _ = run([belt()], [token(base=71000)])
        self.assertIn("item_set_token block", " ".join(out.errors))
        _, _, out, _ = run([belt()], [token(cost=2990)])
        self.assertIn("item_extended_cost block", " ".join(out.errors))
        _, _, out, _ = run([belt()], [token(), token(key="tok_other", cost=3010)])
        self.assertIn("already taken", " ".join(out.errors))
        _, _, out, _ = run([belt()], [token(), token(key="tok_other", base=70510)])
        self.assertIn("is also", " ".join(out.errors))

    def test_like_must_be_a_token(self):
        _, _, out, _ = run([belt()], [token(like=10403)])
        self.assertIn("not a class 15 token", " ".join(out.errors))


class TokenChoiceTest(unittest.TestCase):
    """set_token(sets=, use_spell=): the token's Use and its set_token_choice rows."""

    SETS = (S.item_set(161, items=("set_belt",), bonuses=((1, 205700),)),
            S.item_set(1000, name="X", items=("dm_girdle",), bonuses=((1, 205701),)))

    def go(self, items=None, set_decls=None, rows=None, **kw):
        kw = {"sets": (1000, 161), "use_spell": 205700, **kw}
        return run(items or [belt(), girdle()], [*(set_decls or self.SETS), token(**kw)], rows=rows)

    def test_every_tier_gets_the_use(self):
        rows = live_rows()
        rows[TOKEN_LOOK].update(spellid_1=24164, spelltrigger_1=0, spellcharges_1=-1, spellid_2=5, Flags=0x40,
                                ScriptName="item_donor")
        _, _, out, _ = self.go(rows=rows)
        self.assertFalse(out.errors, out.errors)
        self.assertEqual([r["Flags"] for r in out.token_rows], [0x800040, 0x800048, 0x800040])
        defaults = spell_tables.ITEM_TEMPLATE_DEFAULTS
        for row in out.token_rows:
            self.assertEqual((row["spellid_1"], row["ScriptName"]), (205700, "item_set_token"))
            self.assertEqual((float(row["spelltrigger_1"]), float(row["spellcharges_1"])), (0.0, 0.0))
            for column in S.TOKEN_SPELL_COLUMNS:
                if column != "spellid_1":
                    self.assertEqual(float(row[column]), float(defaults[column]), column)

    def test_an_inert_token_keeps_nothing_of_a_usable_donor(self):
        rows = live_rows()
        rows[TOKEN_LOOK].update(spellid_1=24164, spellcharges_1=-1, Flags=0x40, ScriptName="item_donor")
        _, _, out, dsl = self.go(rows=rows, sets=(), use_spell=None)
        self.assertFalse(out.errors, out.errors)
        self.assertEqual([(r["spellid_1"], r["Flags"], r["ScriptName"]) for r in out.token_rows],
                         [(0, 0, ""), (0, 8, ""), (0, 0, "")])
        self.assertEqual((out.choice_rows, dsl["set_token_choice_rows"]), ([], []))

    def test_bought_pieces_are_refundable(self):
        """R1 M1: ITEM_FLAG_ITEM_PURCHASE_RECORD on every piece a usable token buys (the stock base entry's edit
        too), its other flags kept; nothing else changes, and an inert token marks nothing."""
        rows = live_rows()
        rows[10403]["Flags"] = 0x10
        items = [belt(), girdle()]
        _, plain, out, _ = self.go(items=items, rows=rows, sets=(), use_spell=None)
        self.assertFalse(out.errors, out.errors)
        _, marked, out, _ = self.go(items=items, rows=rows)
        self.assertFalse(out.errors, out.errors)
        bought = {r["item"] for r in out.choice_rows}
        self.assertIn(10403, bought)
        before, after = plain.by_entry(), marked.by_entry()
        self.assertEqual(set(after), bought)
        for entry, tier in after.items():
            self.assertEqual(tier.row, {**before[entry].row, "Flags": before[entry].row["Flags"] | 0x1000}, entry)
        self.assertEqual(after[10403].row["Flags"], 0x1010)
        minted = {r["entry"]: r["Flags"] for r in marked.template_rows}
        for r in plain.template_rows:
            if r["entry"] in bought:
                self.assertEqual(minted[r["entry"]], r["Flags"] | 0x1000)
        (edit,) = marked.template_edits
        (old,) = plain.template_edits
        self.assertEqual((edit["id"], edit["Flags"]), (10403, 0x1010))
        self.assertEqual(set(edit["_update_columns"]), {*old["_update_columns"], "Flags"})

    def test_rows_per_tier_and_set_in_display_order(self):
        exp, _, out, dsl = self.go()
        self.assertFalse(out.errors, out.errors)
        by_key = {item.decl.key: [t.entry for t in item.tiers] for item in exp.items}
        expected = []
        for n in range(3):
            expected += [(70500 + n, 1000, by_key["dm_girdle"][n], 3000 + n, 0),
                         (70500 + n, 161, by_key["set_belt"][n], 3000 + n, 1)]
        self.assertEqual([tuple(r[c] for c in item_sets.SET_TOKEN_CHOICE_COLUMNS) for r in out.choice_rows], expected)
        self.assertEqual(dsl["set_token_choice_rows"], out.choice_rows)

    def test_problems(self):
        _, _, out, _ = self.go(sets=(161, 999))
        self.assertIn("999 is not an item_set() id", " ".join(out.errors))
        _, _, out, _ = self.go(use_spell=99999)
        self.assertIn("use_spell 99999 is not declared", " ".join(out.errors))
        _, _, out, _ = self.go(slots=(1,))  # no piece in the slot
        self.assertIn("needs exactly one piece in InventoryType [1], it has 0 (none)", " ".join(out.errors))
        both = [S.item_set(1000, name="X", items=("dm_girdle", "set_belt"), bonuses=((1, 205701),))]
        _, _, out, _ = self.go(items=[belt(itemset=1000), girdle()], set_decls=both, sets=(1000,))
        self.assertIn("it has 2 ('dm_girdle', 'set_belt')", " ".join(out.errors))
        short = F.ladder_dungeon(deferred=True)
        _, _, out, _ = self.go(items=[belt(ladder=short), girdle(ladder=short)])
        self.assertIn("piece 'set_belt' has no minted tier 'empowered_1'", " ".join(out.errors))


class VendorTest(unittest.TestCase):
    def decls(self, **vendor):
        return [S.item_set(161, items=("set_belt",), bonuses=((1, 205700),)),
                S.item_set(1000, name="X", items=("dm_girdle",), bonuses=((1, 205701),)),
                token(), S.set_vendor(300480, **{"sets": (1000, 161), "tokens": ("tok_waist",), **vendor})]

    def test_rows_tier_then_slot_then_set(self):
        exp, _, out, dsl = run([belt(), girdle()], self.decls(), creatures=[VENDOR])
        self.assertFalse(out.errors, out.errors)
        by_key = {item.decl.key: [t.entry for t in item.tiers] for item in exp.items}
        expected = []
        for n in range(3):
            expected += [(by_key["dm_girdle"][n], 3000 + n), (by_key["set_belt"][n], 3000 + n)]
        self.assertEqual([(r["item"], r["ExtendedCost"]) for r in out.vendor_rows], expected)
        self.assertEqual([r["slot"] for r in out.vendor_rows], list(range(6)))
        self.assertEqual({r["entry"] for r in out.vendor_rows}, {300480})
        self.assertEqual(dsl["npc_vendor_rows"], out.vendor_rows)
        self.assertEqual(len(dsl["item_extended_cost_rows"]), 3)

    def test_neck_piece_prices_from_a_neck_token(self):
        decls = [S.item_set(1000, name="Zandalar", items=("set_neck",), bonuses=((1, 205700),)),
                 token("tok_neck", slots=(2,), base=70510, cost=3100),
                 S.set_vendor(300480, sets=(1000,), tokens=("tok_neck",))]
        exp, _, out, _ = run([neck()], decls, creatures=[VENDOR])
        self.assertFalse(out.errors, out.errors)
        entries = [t.entry for t in exp.items[0].tiers]
        self.assertEqual([(r["item"], r["ExtendedCost"]) for r in out.vendor_rows],
                         [(entry, 3100 + n) for n, entry in enumerate(entries)])
        # a waist token does not buy a neck piece
        decls[1] = token("tok_neck", slots=(6,), base=70510, cost=3100)
        _, _, out, _ = run([neck()], decls, creatures=[VENDOR])
        self.assertIn("no token buys 'set_neck' (InventoryType 2)", " ".join(out.errors))

    def test_vendor_problems(self):
        _, _, out, _ = run([belt(), girdle()], self.decls(), creatures=[{"entry": 300480, "npcflag": 1}])
        self.assertIn("no vendor flag", " ".join(out.errors))
        _, _, out, _ = run([belt(), girdle()], self.decls())
        self.assertIn("no creature_template()", " ".join(out.warnings))
        decls = self.decls()
        decls[2] = token(slots=(8,))
        _, _, out, _ = run([belt(), girdle()], decls, creatures=[VENDOR])
        self.assertIn("no token buys", " ".join(out.errors))
        _, _, out, _ = run([belt(), girdle()], self.decls(sets=(1000, 777)), creatures=[VENDOR])
        self.assertIn("777 is not an item_set() id", " ".join(out.errors))

    def test_tier_split(self):
        exp, _, out, _ = run([belt(), girdle()], self.decls(tiers=("normal", "heroic")), creatures=[VENDOR])
        self.assertFalse(out.errors, out.errors)
        self.assertEqual([r["ExtendedCost"] for r in out.vendor_rows], [3000, 3000, 3001, 3001])
        self.assertEqual([r["slot"] for r in out.vendor_rows], [0, 1, 2, 3])
        decls = self.decls(tiers=("empowered_1",))
        decls.append(S.set_vendor(300481, sets=(1000, 161), tokens=("tok_waist",), tiers=("normal", "heroic")))
        _, _, out, _ = run([belt(), girdle()], decls, creatures=[VENDOR, {"entry": 300481, "npcflag": 128}])
        self.assertFalse(out.errors, out.errors)
        rows = {(r["entry"], r["ExtendedCost"]) for r in out.vendor_rows}
        self.assertEqual(rows, {(300480, 3002), (300481, 3000), (300481, 3001)})
        self.assertEqual(len(out.vendor_rows), 6)  # every tier sold once across the two vendors
        _, _, out, _ = run([belt(), girdle()], self.decls(tiers=("mythic",)), creatures=[VENDOR])
        self.assertIn("on no token's ladder", " ".join(out.errors))
        self.assertIn("sells nothing", " ".join(out.errors))

    def test_row_limits(self):
        old = item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS
        try:
            item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS = 4, 10
            _, _, out, _ = run([belt(), girdle()], self.decls(), creatures=[VENDOR])
            self.assertIn("first 4", " ".join(out.warnings))
            item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS = 2, 5
            _, _, out, _ = run([belt(), girdle()], self.decls(), creatures=[VENDOR])
            self.assertIn("keeps 5", " ".join(out.errors))
        finally:
            item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS = old

    def test_no_declarations_no_rows(self):
        _, em, out, dsl = run([belt()], [])
        self.assertFalse(out.declared)
        self.assertNotIn("item_set_rows", dsl)


EMBER = 70560  # a hand-picked bag item (source/items.csv), the currency of the item costs below
STOCK_VENDOR = 13278  # a stock creature: its vendor flag comes from a creature_template_columns() edit


def flag_edit(entry: int = STOCK_VENDOR, npcflag: int = 131) -> dict:
    return {"entry": entry, "id": entry, "npcflag": npcflag, "_update_columns": ("npcflag",)}


class ItemCostTest(unittest.TestCase):
    def test_rules(self):
        S.item_cost(3150, item=EMBER, count=20)
        for kwargs, message in (({"item": 0, "count": 1}, "item="), ({"item": EMBER, "count": 0}, "count="),
                                ({"item": EMBER, "count": 1001}, "count="), ({"item": EMBER, "count": True}, "count="),
                                ({"item": "ember", "count": 1}, "item=")):
            with self.assertRaisesRegex(S.SetDeclarationError, message):
                S.item_cost(3150, **kwargs)
        with self.assertRaisesRegex(S.SetDeclarationError, "cost id"):
            S.item_cost(0, item=EMBER, count=1)

    def test_the_row_asks_only_for_the_currency(self):
        _, _, out, dsl = run([belt()], [S.item_cost(3150, item=EMBER, count=20)], csv_ids=[EMBER])
        self.assertFalse(out.errors, out.errors)
        (row,) = out.cost_rows
        self.assertEqual({k: v for k, v in row.items() if v}, {"ID": 3150, "ItemID_1": EMBER, "ItemCount_1": 20})
        self.assertEqual(sorted(row), sorted(item_sets.ITEMEXTENDEDCOST.columns))
        self.assertEqual(dsl["item_extended_cost_rows"], out.cost_rows)
        self.assertEqual(out.client_rows()[item_sets.ITEMEXTENDEDCOST][3150]["ItemCount_1"], 20)
        self.assertTrue(out.declared)

    def test_alongside_a_token_cost_sorted_and_never_the_same_id(self):
        _, _, out, _ = run([belt()], [S.item_cost(3050, item=EMBER, count=30), token()], csv_ids=[EMBER])
        self.assertFalse(out.errors, out.errors)
        self.assertEqual([r["ID"] for r in out.cost_rows], [3000, 3001, 3002, 3050])
        _, _, out, _ = run([belt()], [token(), S.item_cost(3001, item=EMBER, count=30)], csv_ids=[EMBER])
        self.assertIn("already taken", " ".join(out.errors))

    def test_block_and_currency_checks(self):
        _, _, out, _ = run([belt()], [S.item_cost(2990, item=EMBER, count=1)], csv_ids=[EMBER])
        self.assertIn("item_extended_cost block", " ".join(out.errors))
        _, _, out, _ = run([belt()], [S.item_cost(3150, item=EMBER, count=1)])  # no csv row, no live row
        self.assertIn(f"item {EMBER} is no live", " ".join(out.errors))
        _, _, out, _ = run([belt()], [S.item_cost(3150, item=TOKEN_LOOK, count=1)])  # a live entry is a currency too
        self.assertFalse(out.errors, out.errors)
        _, _, out, _ = run([belt()], [S.item_cost(3150, item=10403, count=1)])
        self.assertFalse(out.errors, out.errors)  # a base entry of this run's items is known

    def test_a_token_entry_is_a_currency(self):
        _, _, out, _ = run([belt()], [token(), S.item_cost(3150, item=70501, count=2)])
        self.assertFalse(out.errors, out.errors)


class ItemVendorTest(unittest.TestCase):
    def decls(self, lines=None, **cost):
        costs = [S.item_cost(3150, item=EMBER, count=20), S.item_cost(3151, item=EMBER, count=30)]
        lines = lines if lines is not None else (("set_belt", "normal", 3150), ("set_belt", "heroic", 3151),
                                                 (TOKEN_LOOK, 3150))
        return [*costs, S.item_vendor(STOCK_VENDOR, items=lines)]

    def go(self, lines=None, edits=(flag_edit(),), **kwargs):
        return run([belt()], self.decls(lines), edits=edits, csv_ids=[EMBER], **kwargs)

    def test_rules(self):
        S.item_vendor(STOCK_VENDOR, items=(("a", "normal", 3150), (10403, 3150)))
        for items, message in ((None, "items="), ((), "items="), ("abc", "items="), ((5,), "must be"),
                               ((("a", "normal"),), "must be"), ((("a", "Normal", 3150),), "snake_case"),
                               (((10403, 0),), "cost id"), ((("a", "normal", True),), "cost id"),
                               (((0, 3150),), "item_template entry"),
                               ((("a", "normal", 3150), ("a", "normal", 3151)), "twice"),
                               (((10403, 3150), (10403, 3151)), "twice")):
            with self.subTest(items=items), self.assertRaisesRegex(S.SetDeclarationError, message):
                S.item_vendor(STOCK_VENDOR, items=items)
        with self.assertRaisesRegex(S.SetDeclarationError, "entry"):
            S.item_vendor(0, items=((10403, 3150),))

    def test_registers_under_own_ids(self):
        reg = registry.Registry()
        previous = registry._active
        registry._active = reg
        try:
            S.item_cost(3150, item=EMBER, count=20)
            S.item_vendor(STOCK_VENDOR, items=((10403, 3150),))
            S.set_vendor(STOCK_VENDOR, sets=(1000,), tokens=("tok_waist",))  # the same creature may have both
            with self.assertRaises(registry.DuplicateIdError):
                S.item_cost(3150, item=EMBER, count=21)
            with self.assertRaises(registry.DuplicateIdError):
                S.item_vendor(STOCK_VENDOR, items=((10399, 3150),))
        finally:
            registry._active = previous
        self.assertEqual([e["id"] for e in reg.item_set_declarations],
                         [("cost", 3150), ("item_vendor", STOCK_VENDOR), ("vendor", STOCK_VENDOR)])

    def test_rows_in_the_order_given_at_the_declared_cost(self):
        exp, _, out, dsl = self.go()
        self.assertFalse(out.errors, out.errors)
        tiers = {t.tier: t.entry for t in exp.items[0].tiers}
        self.assertEqual(tiers["normal"], 10403)  # a base= item's first tier is its stock entry
        self.assertEqual([(r["slot"], r["item"], r["ExtendedCost"]) for r in out.vendor_rows],
                         [(0, tiers["normal"], 3150), (1, tiers["heroic"], 3151), (2, TOKEN_LOOK, 3150)])
        for row in out.vendor_rows:
            self.assertEqual((row["entry"], row["maxcount"], row["incrtime"], row["VerifiedBuild"]),
                             (STOCK_VENDOR, 0, 0, None))
        self.assertEqual(dsl["npc_vendor_rows"], out.vendor_rows)
        self.assertEqual(out.warnings, [])

    def test_a_token_cost_is_a_valid_price(self):
        _, _, out, _ = run([belt()], [token(), S.item_vendor(STOCK_VENDOR, items=(("set_belt", "normal", 3000),))],
                           edits=[flag_edit()])
        self.assertFalse(out.errors, out.errors)

    def test_refusals(self):
        _, _, out, _ = self.go((("set_belt", "normal", 3199),))
        self.assertIn("cost 3199 is no token cost or item_cost()", " ".join(out.errors))
        _, _, out, _ = self.go((("no_such_key", "normal", 3150),))
        self.assertIn("'no_such_key' is not a resolved item() key", " ".join(out.errors))
        _, _, out, _ = self.go((("set_belt", "mythic", 3150),))
        self.assertIn("no minted tier 'mythic'", " ".join(out.errors))
        _, _, out, _ = self.go(((99999, 3150),))
        self.assertIn("item 99999 is no live", " ".join(out.errors))
        _, _, out, _ = self.go((("set_belt", "normal", 3150), (10403, 3151)))  # the same entry by two spellings
        self.assertIn("item 10403 is listed twice", " ".join(out.errors))

    def test_the_vendor_flag_comes_from_a_declared_column_edit(self):
        _, _, out, _ = self.go(edits=())
        self.assertFalse(out.errors, out.errors)
        self.assertIn("nothing in source/ names creature 13278's vendor flag", " ".join(out.warnings))
        _, _, out, _ = self.go(edits=[flag_edit(npcflag=1)])
        self.assertIn("no vendor flag", " ".join(out.errors))
        _, _, out, _ = self.go(edits=[flag_edit()])
        self.assertEqual((out.errors, out.warnings), ([], []))
        # an edit that names other columns says nothing about the flag
        other = {"entry": STOCK_VENDOR, "id": STOCK_VENDOR, "npcflag": 1, "_update_columns": ("minlevel",)}
        _, _, out, _ = self.go(edits=[other])
        self.assertEqual(out.errors, [])
        # a declared row without the flag, with an edit that sets it: the edit applies on top
        _, _, out, _ = self.go(edits=[flag_edit()], creatures=[{"entry": STOCK_VENDOR, "npcflag": 1}])
        self.assertEqual(out.errors, [])

    def test_a_set_vendor_accepts_the_same_edit(self):
        decls = VendorTest().decls()
        decls[3] = S.set_vendor(STOCK_VENDOR, sets=(1000, 161), tokens=("tok_waist",))
        _, _, out, _ = run([belt(), girdle()], decls, edits=[flag_edit()])
        self.assertEqual((out.errors, out.warnings), ([], []))
        _, _, out, _ = run([belt(), girdle()], decls, edits=[flag_edit(npcflag=1)])
        self.assertIn("no vendor flag", " ".join(out.errors))
        _, _, out, _ = run([belt(), girdle()], decls)
        self.assertIn("no creature_template() declares", " ".join(out.warnings))

    def test_slots_continue_after_a_set_vendor_on_the_same_creature(self):
        decls = [*VendorTest().decls(), S.item_cost(3150, item=EMBER, count=20),
                 S.item_vendor(300480, items=((TOKEN_LOOK, 3150),))]
        _, _, out, _ = run([belt(), girdle()], decls, creatures=[VENDOR], csv_ids=[EMBER])
        self.assertFalse(out.errors, out.errors)
        self.assertEqual([r["slot"] for r in out.vendor_rows], list(range(7)))

    def test_row_limits(self):
        old = item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS
        try:
            item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS = 2, 5
            _, _, out, _ = self.go()
            self.assertIn("first 2", " ".join(out.warnings))
            item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS = 1, 2
            _, _, out, _ = self.go()
            self.assertIn("keeps 2", " ".join(out.errors))
        finally:
            item_sets.MAX_VENDOR_ITEMS, item_sets.MAX_VENDOR_ROWS = old

    def test_render_silent_on_a_rerun_and_prunes_a_dropped_row(self):
        _, _, out, dsl = self.go()
        empty = spell_tables.SpellTableIndex({}, tables=item_sets.SET_TABLES)
        blocks, report = item_sets.render_blocks(empty, dsl)
        text = "\n".join(blocks)
        self.assertEqual(report, [])
        self.assertIn("INSERT INTO `itemextendedcost_dbc`", text)
        self.assertIn("INSERT INTO `npc_vendor`", text)
        live = {spec.name: [dict(r) for r in dsl[spec.registry_key]] for spec in item_sets.SET_TABLES}
        rerun = spell_tables.SpellTableIndex(live, emitted=live, tables=item_sets.SET_TABLES)
        self.assertEqual(item_sets.render_blocks(rerun, dsl), ([], []))
        dsl["npc_vendor_rows"] = dsl["npc_vendor_rows"][1:]
        dsl["item_extended_cost_rows"] = dsl["item_extended_cost_rows"][:1]
        blocks, report = item_sets.render_blocks(rerun, dsl)
        self.assertEqual(len(report), 2, report)
        self.assertTrue(any("removing npc_vendor" in line for line in report))
        self.assertTrue(any("removing itemextendedcost_dbc" in line for line in report))

    def test_only_items_ships_no_cost_or_vendor_row(self):
        _, _, out, dsl = self.go()
        empty = spell_tables.SpellTableIndex({}, tables=item_sets.SET_TABLES)
        self.assertIn("npc_vendor / set_token_choice row(s) are not live", item_sets.not_live_warning(empty, dsl))
        self.assertIn("2 itemextendedcost_dbc", item_sets.differ_notes(empty, dsl)[0])
        self.assertEqual(out.token_rows, [])  # costs and vendors add no item row, so `--only items` ships none

    def test_no_declarations_no_rows_with_only_a_cost(self):
        _, _, out, dsl = run([belt()], [S.item_cost(3150, item=EMBER, count=20)], csv_ids=[EMBER])
        self.assertEqual((out.set_rows, out.vendor_rows, out.token_rows), ([], [], []))
        self.assertEqual(len(dsl["item_extended_cost_rows"]), 1)


class MembersTableTest(unittest.TestCase):
    """lib/item_set_members.py: the client set member table (ItemSetMembers.lua)."""

    MEMBERS = {
        182: {"name": "Devout", "bonuses": [(3, 205710), (5, 205712)],
              "pieces": [[16693, 71847], [16695, 71851, 71852]]},
        181: {"name": "Magister's Regalia", "archetype": "Cloth Intellect", "bonuses": [(2, 205700)],
              "pieces": [[16686, 71815, 71816]]},
    }

    def test_sorted_deterministic_lf(self):
        text = item_set_members.render_lua(self.MEMBERS)
        self.assertEqual(text, item_set_members.render_lua(dict(reversed(list(self.MEMBERS.items())))))
        body = text.split("ITEM_SET_MEMBERS = {\n")[1]
        want = (
            "    [181] = {\n        name = \"Magister's Regalia\",\n        archetype = \"Cloth Intellect\",\n"
            "        bonuses = { { 2, 205700 } },\n        pieces = {\n"
            "            { 16686, 71815, 71816 },\n        },\n    },\n"
            "    [182] = {\n        name = \"Devout\",\n        bonuses = { { 3, 205710 }, { 5, 205712 } },\n"
            "        pieces = {\n"
            "            { 16693, 71847 },\n            { 16695, 71851, 71852 },\n        },\n    },\n}\n"
        )
        self.assertEqual(body, want)
        self.assertNotIn("\r", text)
        self.assertTrue(all(len(line) <= 120 for line in text.splitlines()))

    def test_empty_table(self):
        self.assertTrue(item_set_members.render_lua({}).endswith("ITEM_SET_MEMBERS = {\n}\n"))

    def test_bad_ids_rejected(self):
        good = {"name": "X", "bonuses": [(3, 5)], "pieces": [[1]]}
        item_set_members.render_lua({1: good})
        for set_id, change in ((0, {}), (1, {"bonuses": [(0, 5)]}), (1, {"bonuses": [(3, -5)]}),
                               (1, {"pieces": [[0]]}), (1, {"pieces": [[]]}), (1, {"name": ""}),
                               (1, {"name": 'A "B"'}), (1, {"name": "|cffff0000X"}), (1, {"archetype": "a\\"})):
            with self.assertRaises(ValueError, msg=repr((set_id, change))):
                item_set_members.render_lua({set_id: {**good, **change}})
        text, errors = item_set_members.prepare({1: {"name": "X", "bonuses": [], "pieces": [[]]}})
        self.assertIsNone(text)
        self.assertEqual(len(errors), 1)

    def test_write_only_when_changed(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "Interface" / "FrameXML" / "ItemSetMembers.lua"
            text = item_set_members.render_lua(self.MEMBERS)
            self.assertIn("stale", item_set_members.finish(text, check=True, path=path))
            self.assertFalse(path.exists())  # a check never writes
            self.assertIn("wrote", item_set_members.finish(text, path=path))
            self.assertIsNone(item_set_members.finish(text, path=path))
            self.assertIsNone(item_set_members.finish(text, check=True, path=path))
            self.assertEqual(path.read_text(encoding="utf-8"), text)


class RenderTest(unittest.TestCase):
    DECLS = [token(sets=(1000, 161), use_spell=205700) if isinstance(d, S.SetTokenDecl) else d
             for d in VendorTest().decls()]

    def test_emit_then_silent(self):
        _, _, out, dsl = run([belt(), girdle()], self.DECLS, creatures=[VENDOR])
        empty = spell_tables.SpellTableIndex({}, tables=item_sets.SET_TABLES)
        blocks, report = item_sets.render_blocks(empty, dsl)
        text = "\n".join(blocks)
        self.assertEqual(report, [])
        for table in ("itemset_dbc", "itemextendedcost_dbc", "npc_vendor", "set_token_choice"):
            self.assertIn(f"DELETE FROM `{table}`", text)
            self.assertIn(f"INSERT INTO `{table}`", text)
        live = {spec.name: [dict(r) for r in dsl[spec.registry_key]] for spec in item_sets.SET_TABLES}
        rerun = spell_tables.SpellTableIndex(live, emitted={k: v for k, v in live.items()},
                                             tables=item_sets.SET_TABLES)
        self.assertEqual(item_sets.render_blocks(rerun, dsl), ([], []))
        self.assertEqual(item_sets.differ_notes(rerun, dsl)[0],
                         "item sets: differ from live: 0 of 2 itemset_dbc, 0 of 3 itemextendedcost_dbc, "
                         "0 of 6 npc_vendor, 0 of 6 set_token_choice")
        self.assertIsNone(item_sets.not_live_warning(rerun, dsl))
        self.assertIn("17 itemset_dbc", item_sets.not_live_warning(empty, dsl))

    def test_choice_rows_update_and_prune(self):
        _, _, out, dsl = run([belt(), girdle()], self.DECLS, creatures=[VENDOR])
        live = {spec.name: [dict(r) for r in dsl[spec.registry_key]] for spec in item_sets.SET_TABLES}
        index = spell_tables.SpellTableIndex(live, emitted=live, tables=item_sets.SET_TABLES)
        dropped, *kept = dsl["set_token_choice_rows"]
        kept[0] = {**kept[0], "item": 12345}
        dsl["set_token_choice_rows"] = kept
        blocks, report = item_sets.render_blocks(index, dsl)
        self.assertEqual(report, [f"prune: removing set_token_choice ({float(dropped['token'])}, "
                                  f"{float(dropped['set_id'])}) - no longer declared"])
        self.assertEqual(len(blocks), 2)
        self.assertIn("DELETE FROM `set_token_choice`", blocks[0])
        self.assertIn("INSERT INTO `set_token_choice` (`token`, `set_id`, `item`, `cost`, `position`)", blocks[1])
        self.assertIn(f"({kept[0]['token']}, {kept[0]['set_id']}, 12345, 3000, 1)", blocks[1])

    def test_prune_a_dropped_vendor_row(self):
        _, _, out, dsl = run([belt(), girdle()], VendorTest().decls(), creatures=[VENDOR])
        live = {spec.name: [dict(r) for r in dsl[spec.registry_key]] for spec in item_sets.SET_TABLES}
        index = spell_tables.SpellTableIndex(live, emitted=live, tables=item_sets.SET_TABLES)
        dsl["npc_vendor_rows"] = dsl["npc_vendor_rows"][1:]
        blocks, report = item_sets.render_blocks(index, dsl)
        self.assertEqual(len(report), 1)
        self.assertIn("removing npc_vendor", report[0])
        self.assertIn("DELETE FROM `npc_vendor`", blocks[0])

    @unittest.skipUnless((state.BASE_DBC_DIR / item_sets.ITEMSET.dbc_filename).is_file(), "no stock ItemSet.dbc")
    def test_client_rows_pack_into_the_stock_files(self):
        stock = item_sets.stock_set_rows(state.BASE_DBC_DIR)
        self.assertEqual(stock[181]["Name_Lang_enUS"], "Magister's Regalia")
        self.assertEqual(stock[181]["ItemID_1"], 16685)
        _, _, out, _ = run([girdle()], [S.item_set(1000, name="X", items=("dm_girdle",), bonuses=((1, 205700),)),
                                        token()], stock=stock)
        for table, rows in out.client_rows().items():
            base = dbcfile.read_dbc(state.BASE_DBC_DIR / table.dbc_filename, table)
            merged = {r["ID"]: r for r in base}
            merged.update(rows)
            packed = dbcfile.pack_client_dbc(table, list(merged.values()), base)
            path = Path(self.id().replace(".", "_") + table.dbc_filename)
            try:
                path.write_bytes(packed)
                back = {r["ID"]: r for r in dbcfile.read_dbc(path, table)}
            finally:
                path.unlink(missing_ok=True)
            for row_id, row in rows.items():
                self.assertEqual({c: back[row_id][c] for c in table.columns if c != "Name_Lang_Mask"},
                                 {c: row[c] for c in table.columns if c != "Name_Lang_Mask"})


if __name__ == "__main__":
    unittest.main()
