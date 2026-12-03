"""Guard for the client patch (docs/bugs-and-fixes.md, 2026-10-02, the TalentTab entry).

Every table generate.py can put into patch-Z.mpq must repack its own stock file byte-identically
through dbcfile.pack_client_dbc, the function generate.py uses. A failure means one of two things,
and both have shipped broken client data before:

- a string column read as an int (its value is a string-block offset, and a repack points it at
  the wrong string): TalentTab.BackgroundFile blanked every talent background, SpellRange's
  DisplayName would have garbled range text
- a table whose physical row order the client depends on: TalentTab reordered every class's
  talent tabs

Needs the stock files in var/extractors/dbc/ (skipped per table when one is missing).
"""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from lib import dbcfile, dbcfmt, lint, state  # noqa: E402

CLIENT_TABLES = (
    *dbcfmt.ALL_TABLES, dbcfmt.SPELLDESCRIPTIONVARIABLES, dbcfmt.MAPDIFFICULTY, dbcfmt.DUNGEONENCOUNTER,
    dbcfmt.LFGDUNGEONS, dbcfmt.LFGDUNGEONGROUP,
    # Crafting rework C1: the four enchant / suffix / gem tables (SpellItemEnchantmentCondition has byte columns).
    dbcfmt.SPELLITEMENCHANTMENT, dbcfmt.ITEMRANDOMSUFFIX, dbcfmt.GEMPROPERTIES, dbcfmt.SPELLITEMENCHANTMENTCONDITION,
    dbcfmt.CHARTITLES,  # Zul'Gurub DT-T
)

# Stock SkillLineAbility.dbc isn't ID-sorted and pack_client_dbc sorts it by ID. It has shipped
# that way in every patch-Z without spellbook problems, so its order isn't load-bearing. Rows must
# still read and write back losslessly.
ID_SORTED_ON_PURPOSE = {"SkillLineAbility"}


class ClientDbcRoundTripTest(unittest.TestCase):
    def test_every_client_table_repacks_stock_byte_identical(self):
        for table in CLIENT_TABLES:
            path = state.BASE_DBC_DIR / table.dbc_filename
            with self.subTest(table=table.dbc_filename):
                if not path.is_file():
                    self.skipTest(f"{path} not extracted")
                raw = path.read_bytes()
                rows = dbcfile.read_dbc(path, table)
                if table.name in ID_SORTED_ON_PURPOSE:
                    self.assertEqual(dbcfile.pack_dbc_bytes(table, rows, sort=False), raw)
                    continue
                self.assertEqual(
                    dbcfile.pack_client_dbc(table, rows, rows), raw,
                    f"{table.dbc_filename} doesn't survive a repack - a string column read as an int "
                    f"(add it to read_as_string) or a load-bearing row order (see pack_client_dbc)",
                )


class TalentTabOrderTest(unittest.TestCase):
    def test_tabs_pack_by_order_index_then_id(self):
        table = dbcfmt.TALENTTAB
        rows = []
        for tab_id, order in ((41, 1), (61, 2), (81, 0), (161, 0)):
            row = dbcfile.empty_row(table)
            row.update(ID=tab_id, OrderIndex=order, BackgroundFile=f"Tab{tab_id}")
            rows.append(row)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / table.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(table, rows, rows))
            back = dbcfile.read_dbc(path, table)
        self.assertEqual([r["ID"] for r in back], [81, 161, 41, 61])
        self.assertEqual(back[0]["BackgroundFile"], "Tab81")



class ClientPatchLintTest(unittest.TestCase):
    STOCK = {"TalentTab": {398: {"ID": 398, "RaceMask": -260097, "OrderIndex": 0}}}

    def test_talenttab_shipping_names_rows_and_columns(self):
        shipping = {"TalentTab": {398: {"ID": 398, "RaceMask": 4294707199, "OrderIndex": 0}}}
        warnings = lint.check_client_patch(shipping, self.STOCK, {"TalentTab.dbc"})
        self.assertEqual(len(warnings), 1)
        self.assertIn("talent frame", warnings[0])
        self.assertIn("398 (RaceMask: -260097 -> 4294707199)", warnings[0])

    def test_an_inert_new_tab_is_a_note_once_the_last_build_carried_talenttab(self):
        retired = {"TalentTab": {60800: {"ID": 60800, "ClassMask": 0, "PetTalentMask": 0, "OrderIndex": 3}}}
        notes: list[str] = []
        self.assertEqual(lint.check_client_patch(retired, self.STOCK, {"TalentTab.dbc"}, notes), [])
        self.assertEqual(len(notes), 1)
        self.assertIn("60800", notes[0])

    def test_the_first_build_that_ships_an_inert_tab_still_warns_twice(self):
        retired = {"TalentTab": {60800: {"ID": 60800, "ClassMask": 0, "PetTalentMask": 0, "OrderIndex": 3}}}
        notes: list[str] = []
        warnings = lint.check_client_patch(retired, self.STOCK, set(), notes)
        self.assertEqual(notes, [])
        self.assertEqual(len(warnings), 2)
        self.assertIn("talent frame", warnings[0])
        self.assertIn("TalentTab.dbc is new in the client patch", warnings[1])

    def test_an_inert_tab_beside_an_edited_stock_row_still_warns(self):
        shipping = {"TalentTab": {60800: {"ID": 60800, "ClassMask": 0, "PetTalentMask": 0},
                                  398: {"ID": 398, "RaceMask": 1, "OrderIndex": 0}}}
        notes: list[str] = []
        self.assertEqual(len(lint.check_client_patch(shipping, self.STOCK, {"TalentTab.dbc"}, notes)), 1)
        self.assertEqual(notes, [])

    def test_a_new_tab_with_a_class_mask_is_not_inert(self):
        shipping = {"TalentTab": {60801: {"ID": 60801, "ClassMask": 4, "PetTalentMask": 0}}}
        self.assertEqual(len(lint.check_client_patch(shipping, self.STOCK, {"TalentTab.dbc"}, [])), 1)

    def test_new_and_dropped_tables_vs_last_build(self):
        shipping = {"Spell": {1: {}}, "SpellRange": {30200: {}}}
        warnings = lint.check_client_patch(shipping, {}, {"Spell.dbc", "Item.dbc"})
        self.assertEqual(len(warnings), 2)
        self.assertIn("SpellRange.dbc is new in the client patch", warnings[0])
        self.assertIn("Item.dbc was in the last client patch build", warnings[1])

    def test_unchanged_file_set_and_first_build_are_quiet(self):
        shipping = {"Spell": {1: {}}, "Item": {70001: {}}}
        self.assertEqual(lint.check_client_patch(shipping, {}, {"Spell.dbc", "Item.dbc"}), [])
        self.assertEqual(lint.check_client_patch(shipping, {}, None), [])



class PotencyBonusOverrideLintTest(unittest.TestCase):
    def test_only_live_undeclared_unremoved_rows_are_errors(self):
        potency = {1: "Overridden", 2: "Generated row", 3: "Unbound", 4: "No row"}
        live = {1: {"direct_bonus": 0.5, "dot_bonus": 0}, 2: {}, 3: {}, 99: {}}
        errors = lint.check_potency_bonus_overrides(potency, {2}, {3}, live)
        self.assertEqual(len(errors), 1)
        self.assertIn("spell 1 (Overridden)", errors[0])
        self.assertIn("unbind_bonus_coefficients", errors[0])
    def test_row_pruned_in_the_same_run_is_not_an_error(self):
        potency = {1: "Pruned", 2: "Stays live"}
        live = {1: {"direct_bonus": 0.5}, 2: {"direct_bonus": 0.4}}
        errors = lint.check_potency_bonus_overrides(potency, set(), set(), live, {1})
        self.assertEqual(len(errors), 1)
        self.assertIn("spell 2 (Stays live)", errors[0])
        self.assertEqual(len(lint.check_potency_bonus_overrides(potency, set(), set(), live)), 2)


if __name__ == "__main__":
    unittest.main()
