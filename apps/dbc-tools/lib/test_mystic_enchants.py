"""
The enchants (Class Advancement UI H4's Evoker and the classless enchants P1): the spells
`source/world/mystic_enchants*.py` declare, the one table `lib/mystic_enchants_data.py`, its copies (the items.csv rows,
the writer's world SQL and client Lua) and the ids the core names (`MysticEnchants.h`, `Enchant<Pilot>.h`, the scroll's
script binding in `custom_mystic_enchants.cpp`). The generic P1 rules are here; a pilot's own numbers are its own test.
"""

from __future__ import annotations

import csv
import dataclasses
import re
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

import write_mystic_enchants as W  # noqa: E402
from lib import mystic_enchants_data as M  # noqa: E402
from lib import hero_abilities, scope, source  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "MysticEnchants.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_mystic_enchants.cpp"

APPLY_AURA = 6
SCRIPT_EFFECT = 77
AURA_DUMMY = 4
AURA_HASTE_ALL = 193
AURA_MOD_CRIT_PCT = 290
ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000

RESERVATIONS = ("mystic_enchants", "mystic_enchants_2", "mystic_enchants_3", "mystic_enchants_4")
# The stock spell groups an enchant adds a member to (generate.py passes every live group id): Immolate's place, 1099
# (Elemental Destruction's Elemental Immolation), and Rip's, 1306 (Serpent Form's Serpent Venom).
STOCK_GROUPS = {1099, 1306}
PLAYER_DIR = HEADER.parent


def header_constant(test: unittest.TestCase, header: str, name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
    test.assertIsNotNone(match, name)
    return int(match.group(1))


def in_reservation(kind: str, entry: int) -> bool:
    blocks = [IDS["reservations"][name][kind] for name in RESERVATIONS if kind in IDS["reservations"][name]]
    return any(block["start"] <= entry <= block["end"] for block in blocks)


def pilot_name(module) -> str:
    """`pure_shadow` for `lib/mystic_enchants_p1/pure_shadow.py`."""
    return module.__name__.rsplit(".", 1)[1]


class MysticEnchantSpellsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in reg.spells}
        cls.scripts = [(row["spell_id"], row["ScriptName"]) for row in reg.spell_script_names]
        cls.custom_attrs = reg.custom_attrs

    def test_every_spell_is_inside_the_reservation(self):
        block = IDS["reservations"]["mystic_enchants"]["spell"]
        self.assertEqual(sorted(self.spells), [M.SPELL_EVOKER_AURA, M.SPELL_EVOKER_CRIT, M.SPELL_EVOKER_HASTE,
                                               M.SPELL_MYSTIC_SCROLL])
        for spell_id in self.spells:
            self.assertTrue(block["start"] <= spell_id <= block["end"], spell_id)

    def test_the_enchant_aura_is_a_hidden_unsaved_passive_holding_the_bonus(self):
        aura = self.spells[M.SPELL_EVOKER_AURA]
        self.assertTrue(aura["attributes"] & ATTR0_PASSIVE)
        effect = aura["effect1"]
        self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
        self.assertEqual(effect["base_points"] + effect["die_sides"], M.EVOKER_PROC_BONUS_PCT)  # read as EFFECT_0
        self.assertIsNone(aura["effect2"])
        attrs = [row for row in self.custom_attrs if row["spell_id"] == M.SPELL_EVOKER_AURA]
        self.assertEqual(len(attrs), 1)
        self.assertTrue(attrs[0]["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED)

    def test_the_buffs_are_visible_stacks(self):
        for spell_id, aura_type in ((M.SPELL_EVOKER_CRIT, AURA_MOD_CRIT_PCT), (M.SPELL_EVOKER_HASTE, AURA_HASTE_ALL)):
            buff = self.spells[spell_id]
            self.assertFalse(buff["attributes"] & ATTR0_PASSIVE, spell_id)  # a passive aura is never sent
            effect = buff["effect1"]
            self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, aura_type))
            self.assertEqual(effect["base_points"] + effect["die_sides"], M.EVOKER_STACK_PCT)
            self.assertEqual(buff["duration_ms"], M.EVOKER_STACK_DURATION_S * 1000)
            self.assertEqual(buff["raw_overrides"]["CumulativeAura"], M.EVOKER_MAX_STACKS)
            self.assertIn("$s1%", buff["raw_overrides"]["AuraDescription_Lang_enUS"])

    def test_the_scroll_use_is_a_scripted_effect_on_self(self):
        use = self.spells[M.SPELL_MYSTIC_SCROLL]
        self.assertEqual(use["effect1"]["type"], SCRIPT_EFFECT)
        self.assertEqual(use["effect1"]["implicit_target_a"], 1)
        self.assertEqual([row for row in self.scripts if row[0] == M.SPELL_MYSTIC_SCROLL],
                         [(M.SPELL_MYSTIC_SCROLL, "spell_custom_mystic_scroll")])
        self.assertIn('RegisterSpellScript(spell_custom_mystic_scroll)', SCRIPT.read_text())

    def test_the_overload_copies_scale_for_a_twin(self):
        # Stage W3 (EnchantTwins.h): a second binding on the three Lightning Overload copies, nothing else.
        name = "spell_custom_enchant_twin_overload_copy"
        other = (M.SPELL_MYSTIC_SCROLL, *kit.BEAR_FORMS)
        self.assertEqual([row for row in self.scripts if row[0] not in other],
                         [(202591, name), (202592, name), (202593, name)])
        cpp = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_twins.cpp"
        self.assertIn(f"RegisterSpellScript({name})", cpp.read_text())

    def test_the_bear_forms_open_the_bear_gate(self):
        # Stage W7 (EnchantBearGate.h): a second binding on Bear Form and Dire Bear Form, form 8 both.
        self.assertEqual([row for row in self.scripts if row[0] in kit.BEAR_FORMS],
                         [(5487, kit.BEAR_GATE_FORM_SCRIPT), (9634, kit.BEAR_GATE_FORM_SCRIPT)])

    def test_the_scope_owns_the_file_and_the_reservation(self):
        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.source_scope("world/mystic_enchants.py"), "mystic_enchants")
        self.assertIn("mystic_enchants", scope.scope_reservations(scopes, IDS)["mystic_enchants"])


class MysticEnchantTableTest(unittest.TestCase):
    def test_the_table_ships(self):
        self.assertEqual(W.check(), [])

    def test_every_enchant_texture_is_unique(self):
        textures = [e.icon.lower() for e in M.ENCHANTS]
        self.assertEqual(sorted({t for t in textures if textures.count(t) > 1}), [])

    def test_check_finds_a_missing_scroll_and_duplicates(self):
        evoker = M.ENCHANTS[0]
        self.assertTrue(W.check((evoker, evoker)))
        self.assertTrue(W.check(M.ENCHANTS, ()))

    def test_evoker_is_the_contract(self):
        evoker = M.ENCHANTS[0]
        self.assertEqual((evoker.id, evoker.name, evoker.item, evoker.aura), (1, "Evoker", 70930, 222220))
        self.assertEqual([c.requires for c in evoker.clauses],
                         [M.all_of(M.any_of(M.MISSILE_BARRAGE, M.BRAIN_FREEZE)), M.all_of(M.BRAIN_FREEZE),
                          M.all_of(M.MISSILE_BARRAGE)])
        self.assertIn("by 15%", evoker.clauses[0].text)

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()

        def constant(name: str) -> int:
            return header_constant(self, header, name)

        self.assertEqual(constant("ENCHANT_EVOKER"), M.ENCHANT_EVOKER)
        self.assertEqual(constant("SPELL_EVOKER_AURA"), M.SPELL_EVOKER_AURA)
        self.assertEqual(constant("SPELL_EVOKER_CRIT"), M.SPELL_EVOKER_CRIT)
        self.assertEqual(constant("SPELL_EVOKER_HASTE"), M.SPELL_EVOKER_HASTE)
        self.assertEqual(constant("SPELL_MYSTIC_SCROLL"), M.SPELL_MYSTIC_SCROLL)
        self.assertEqual(constant("SPELL_MISSILE_BARRAGE_R1"), M.MISSILE_BARRAGE)
        self.assertEqual(constant("SPELL_BRAIN_FREEZE_R1"), M.BRAIN_FREEZE)
        self.assertEqual(constant("EVOKER_CLAUSE_PROC_CHANCE"), 1)
        self.assertEqual(constant("EVOKER_CLAUSE_CRIT"), 2)
        self.assertEqual(constant("EVOKER_CLAUSE_HASTE"), 3)

    def test_the_scroll_is_in_the_item_reservation_and_items_csv(self):
        with (TOOL_ROOT / "source" / "items.csv").open(newline="") as f:
            rows = {int(row["id"]): row for row in csv.DictReader(f)}
        for scroll in M.SCROLLS:
            self.assertTrue(in_reservation("item", scroll["entry"]), scroll["entry"])
            row = rows[scroll["entry"]]
            self.assertEqual(
                (int(row["class_id"]), int(row["subclass_id"]), int(row["material"]), int(row["display_info_id"]),
                 int(row["inventory_type"]), int(row["sheathe_type"])),
                (scroll["class"], scroll["subclass"], scroll["material"], scroll["display"],
                 scroll["inventory_type"], scroll["sheath"]))
            self.assertEqual((scroll["quality"], scroll["bonding"], scroll["spell"]), (4, 1, M.SPELL_MYSTIC_SCROLL))
            self.assertGreater(scroll["sell_price"], 0)

    def test_the_world_sql_is_current(self):
        self.assertEqual(W.SQL_PATH.read_text(encoding="utf-8"), W.render_sql())

    def test_the_sql_rows(self):
        sql = W.render_sql()
        self.assertIn("(1, 'Evoker', 70930, 222220, 3),", sql)
        for row in ("(1, 1, 1, 0, 44404),", "(1, 1, 1, 0, 44546),", "(1, 2, 1, 0, 44546),", "(1, 3, 1, 0, 44404)"):
            self.assertIn(row, sql)
        self.assertIn("(70930, 0, 4, -1, 'Mystic Scroll: Evoker', 3331, 4,", sql)
        self.assertTrue(all(len(line) <= 120 for line in sql.splitlines()))

    def test_the_lua(self):
        lua = W.render_lua()
        self.assertIn("MYSTIC_ENCHANTS = {", lua)
        self.assertIn("    [1] = {", lua)
        self.assertIn('name = "Evoker",', lua)
        self.assertIn("item = 70930,", lua)
        self.assertIn('icon = "Interface\\\\Icons\\\\Ability_Mage_MissileBarrage",', lua)
        self.assertIn("            { { 44404, 44546 } },\n            { { 44546 } },\n            { { 44404 } },\n",
                      lua)
        self.assertEqual(W.lua_string('a"b\\c'), '"a\\"b\\\\c"')


    def test_the_sql_sorts_after_the_first_table_files(self):
        # The updater applies pending files in name order: on a new database the last file that creates the tables wins.
        # Each file rewrites every enchant (write_mystic_enchants.py), so the newest one must sort last.
        self.assertEqual(W.SQL_PATH.name, "rev_classless_ui_x11_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_h4_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_p1_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w1_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w2_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w3_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w4_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w5_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w6_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w7_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w8_enchants.sql")
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_w9_enchants.sql")     # so not "w10": it sorts before w1_
        self.assertGreater(W.SQL_PATH.name, "rev_classless_ui_x10_enchants.sql")
        pending = [f.name for f in W.SQL_PATH.parent.glob("*.sql")
                   if "CREATE TABLE `mystic_enchant` " in f.read_text(encoding="utf-8", errors="replace")]
        self.assertIn("rev_classless_ui_p1_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w1_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w2_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w3_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w4_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w5_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w6_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w7_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w8_enchants.sql", pending)
        self.assertIn("rev_classless_ui_w9_enchants.sql", pending)
        self.assertIn("rev_classless_ui_x10_enchants.sql", pending)
        self.assertTrue(all(name <= W.SQL_PATH.name for name in pending), pending)

    def test_the_applied_p1_file_is_kept(self):
        # Applied on the live database, so never edited again: the default moved on to a newer file.
        p1 = W.SQL_PATH.parent / "rev_classless_ui_p1_enchants.sql"
        self.assertTrue(p1.is_file())
        self.assertNotEqual(W.SQL_PATH, p1)

    def test_the_applied_w1_file_is_kept(self):
        # Applied on the live database 2026-12-25 (stage W1), so never edited again.
        w1 = W.SQL_PATH.parent / "rev_classless_ui_w1_enchants.sql"
        self.assertTrue(w1.is_file())
        self.assertNotEqual(W.SQL_PATH, w1)

    def test_the_applied_w2_file_is_kept(self):
        # Applied on the live database 2026-12-26 (stage W2), so never edited again.
        w2 = W.SQL_PATH.parent / "rev_classless_ui_w2_enchants.sql"
        self.assertTrue(w2.is_file())
        self.assertNotEqual(W.SQL_PATH, w2)

    def test_the_applied_w3_file_is_kept(self):
        # Applied on the live database 2026-12-26 (stage W3), so never edited again.
        w3 = W.SQL_PATH.parent / "rev_classless_ui_w3_enchants.sql"
        self.assertTrue(w3.is_file())
        self.assertNotEqual(W.SQL_PATH, w3)

    def test_the_applied_w4_file_is_kept(self):
        # Applied on the live database 2026-12-27 (stage W4), so never edited again.
        w4 = W.SQL_PATH.parent / "rev_classless_ui_w4_enchants.sql"
        self.assertTrue(w4.is_file())
        self.assertNotEqual(W.SQL_PATH, w4)

    def test_the_applied_w5_file_is_kept(self):
        # Applied on the live database 2026-12-27 (stage W5), so never edited again.
        w5 = W.SQL_PATH.parent / "rev_classless_ui_w5_enchants.sql"
        self.assertTrue(w5.is_file())
        self.assertNotEqual(W.SQL_PATH, w5)

    def test_the_applied_w6_file_is_kept(self):
        # Applied on the live database 2026-12-28 (stage W6), so never edited again.
        w6 = W.SQL_PATH.parent / "rev_classless_ui_w6_enchants.sql"
        self.assertTrue(w6.is_file())
        self.assertNotEqual(W.SQL_PATH, w6)

    def test_the_applied_w7_file_is_kept(self):
        # Applied on the live database 2026-12-28 (stage W7), so never edited again.
        w7 = W.SQL_PATH.parent / "rev_classless_ui_w7_enchants.sql"
        self.assertTrue(w7.is_file())
        self.assertNotEqual(W.SQL_PATH, w7)

    def test_the_applied_w8_file_is_kept(self):
        # Applied on the live database 2026-12-29 (stage W8), so never edited again.
        w8 = W.SQL_PATH.parent / "rev_classless_ui_w8_enchants.sql"
        self.assertTrue(w8.is_file())
        self.assertNotEqual(W.SQL_PATH, w8)

    def test_the_applied_w9_file_is_kept(self):
        # Applied on the live database 2026-12-29 (stage W9), so never edited again.
        w9 = W.SQL_PATH.parent / "rev_classless_ui_w9_enchants.sql"
        self.assertTrue(w9.is_file())
        self.assertNotEqual(W.SQL_PATH, w9)

    def test_the_applied_x10_file_is_kept(self):
        # Applied on the live database 2026-12-29 (stage W10), so never edited again.
        x10 = W.SQL_PATH.parent / "rev_classless_ui_x10_enchants.sql"
        self.assertTrue(x10.is_file())
        self.assertNotEqual(W.SQL_PATH, x10)

    def test_every_requirement_kind_and_added_spells_are_written(self):
        enchants = (dataclasses.replace(M.ENCHANTS[0], clauses=(
            M.Clause("a", M.all_of(100, M.any_of(200, 300)), aura=226201),
            M.Clause("b", M.all_of(M.OFFHAND_WEAPON, M.enchant_on(2), M.SHIELD, M.POLEARM, M.CLOTH_CHEST)),
            M.Clause("c"), M.Clause("d", M.all_of(M.SPIRIT_FOCUS), aura=226204))),
                    dataclasses.replace(M.ENCHANTS[1], clauses=(M.Clause("a"),)))
        added = (M.taught_spell(1, 226202, kit.PRIEST, original=589), M.helper_spell(1, 226203, 8092))
        self.assertEqual(W.check(enchants, added=added), [])
        sql = W.render_sql(enchants, added=added)
        self.assertIn("(1, 1, 1, 0, 100),\n(1, 1, 2, 0, 200),\n(1, 1, 2, 0, 300),\n(1, 2, 1, 1, 0),\n(1, 2, 2, 2, 2),\n"
                      "(1, 2, 3, 3, 0),\n(1, 2, 4, 5, 0),\n(1, 2, 5, 6, 0),\n(1, 4, 1, 4, 222203);", sql)
        self.assertIn("(`enchant`, `clause`, `aura`) VALUES\n(1, 1, 226201),\n(1, 4, 226204);", sql)
        self.assertIn("(1, 226202, 589, 1, 5),\n(1, 226203, 8092, 0, 0);", sql)
        lua = W.render_lua(enchants)
        self.assertIn('{ { 100 }, { 200, 300 } },', lua)
        self.assertIn('{ { "offhand" }, { "enchant:2" }, { "shield" }, { "polearm" }, { "clothchest" } },', lua)
        self.assertIn('{ { "focus:222203" } },', lua)
        self.assertIn("            {},\n", lua)

    def test_the_kinds_are_the_servers(self):
        header = HEADER.read_text()
        for name, kind in (("Spell", M.KIND_SPELL), ("OffhandWeapon", M.KIND_OFFHAND), ("Enchant", M.KIND_ENCHANT),
                           ("Shield", M.KIND_SHIELD), ("StatFocus", M.KIND_FOCUS), ("Polearm", M.KIND_POLEARM),
                           ("ClothChest", M.KIND_CLOTH_CHEST)):
            self.assertRegex(header, rf"        {name}\s+= {kind},")

    def test_the_focus_auras_are_the_servers(self):
        header = (TOOL_ROOT.parents[1] / "src/server/game/Entities/Unit/HeroMechanics.h").read_text(encoding="utf-8")
        for name, aura in zip(("STRENGTH", "AGILITY", "INTELLECT", "SPIRIT", "HYBRID"), M.FOCUS_AURAS, strict=True):
            self.assertRegex(header, rf"SPELL_FOCUS_{name}\s+= {aura},")
        self.assertEqual(M.SPIRIT_FOCUS, M.Requirement(M.KIND_FOCUS, 222203))

    def test_a_stat_conversion_names_its_stat_or_schools(self):
        # MiscValue 0 reads Strength (175, 212) or no school at all (238).
        for effect, aura, misc in ((kit.healing_from_agility(50), 175, 1), (kit.ranged_ap_from_agility(10), 212, 1),
                                   (kit.healing_from_attack_power(25), 238, 127)):
            self.assertEqual((int(effect.apply_aura), effect.misc_value), (aura, misc))

    def test_empty_tables_have_no_insert(self):
        bare = dataclasses.replace(M.ENCHANTS[1], clauses=(M.Clause("a"),))
        sql = W.render_sql((bare,), added=())
        for table in ("mystic_enchant_clause", "mystic_enchant_clause_aura", "mystic_enchant_spell"):
            self.assertIn(f"DELETE FROM `{table}`;", sql)
            self.assertNotIn(f"INSERT INTO `{table}`", sql)

    def test_check_finds_bad_requirements_and_added_spells(self):
        def problems(requires=(), added=(), aura=0):
            enchants = (dataclasses.replace(M.ENCHANTS[0], clauses=(M.Clause("a", requires, aura=aura),)),
                        M.ENCHANTS[1])
            return W.check(enchants, added=added)

        self.assertEqual(problems(), [])
        self.assertTrue(problems(requires=((),)))                                       # an empty group
        self.assertTrue(problems(requires=M.all_of(M.enchant_on(99))))                  # no such enchant
        self.assertTrue(problems(requires=M.all_of(M.enchant_on(1))))                   # itself
        self.assertTrue(problems(requires=M.all_of(0)))                                 # no spell
        self.assertTrue(problems(requires=M.all_of(M.Requirement(M.KIND_SHIELD, 1))))   # takes no value
        self.assertTrue(problems(requires=M.all_of(M.Requirement(M.KIND_POLEARM, 1))))
        self.assertTrue(problems(requires=M.all_of(M.Requirement(M.KIND_CLOTH_CHEST, 1))))
        self.assertTrue(problems(requires=M.all_of(M.Requirement(9, 1))))               # no such kind
        self.assertEqual(problems(requires=M.all_of(M.SPIRIT_FOCUS), aura=226202), [])
        self.assertEqual(problems(requires=M.all_of(M.SPIRIT_FOCUS, 686)), [])          # no aura: a script asks both
        self.assertTrue(problems(requires=M.all_of(M.SPIRIT_FOCUS, 686), aura=226202))  # the aura asks the focus only
        self.assertTrue(problems(requires=M.all_of(M.Requirement(M.KIND_FOCUS, 686))))  # not a focus
        self.assertTrue(problems(aura=M.ENCHANTS[1].aura))                              # an aura used twice
        self.assertTrue(problems(added=(M.taught_spell(1, 226202, 10),)))               # no class 10
        self.assertTrue(problems(added=(M.taught_spell(99, 226202, 5),)))               # no such enchant
        self.assertTrue(problems(added=(M.helper_spell(1, 226202, 0),)))                # a helper of nothing
        self.assertTrue(problems(added=(M.helper_spell(1, 226202, 5),) * 2))            # twice
        self.assertTrue(problems(added=(M.helper_spell(1, 226202, 226202),)))           # its own original


class PilotTest(unittest.TestCase):
    """What every P1 pilot must keep: its spell file loads inside the reservation, its auras are hidden and unsaved, its
    taught spells are on their tabs, and its header names the same ids."""

    @classmethod
    def setUpClass(cls):
        cls.registries = {
            pilot_name(module): registry.load_class_file(
                SOURCE.with_name(f"mystic_enchants_{pilot_name(module)}.py"), ids_cfg=IDS,
                existing_group_ids=STOCK_GROUPS)
            for module in M.PILOTS}

    def test_ids_follow_the_blocks(self):
        # Ids 2-20: 20 spells each from 226220, scrolls from 79200. The spell amplifiers 21-28: 10 spells each from
        # 226900, scrolls from 79234 (the caster wave keeps 226400-226899 and 79209-79233 for its 25 enchants). Stage
        # W2 goes on in both blocks: the caster enchants 29-35 from 226600 and 79219, the amplifiers 36-38 from 226980
        # and 79242. Stage W3 too: the caster enchants 39-46 from 226740 and 79226 (the caster wave's block ends at
        # 226899 and 79233), the amplifiers 47-48 from 227010 and 79245. Stage W4 opens the melee wave: enchants 49-57
        # from 227030 and 79247, 20 spells each; stage W5 goes on with enchants 58-64 from 227210 and 79256, stage W6
        # with enchants 65-74 from 227350 and 79263. Stage W7 opens the tank and healer wave (reservation
        # mystic_enchants_3): enchants 75-78 from 227700 and 79288, past the ids of the melee wave's amplifiers;
        # stage W8 goes on with enchants 79-85 from 227780 and 79292, stage W9 with enchants 86-93 from
        # 227920 and 79299. Stage W10 opens the hard seven (reservation mystic_enchants_4): enchants 94-96 from 228200
        # and 79307, past the ids of the tank and healer wave's shared rows and amplifiers; stage W11 ends it with
        # enchants 97-100 from 228260 and 79310.
        for index, enchant in enumerate(M.ENCHANTS[1:]):
            enchant_id = 2 + index
            if enchant_id <= 20:
                expected = (enchant_id, 226220 + 20 * index, 79200 + index)
            elif enchant_id <= 28:
                expected = (enchant_id, 226900 + 10 * (enchant_id - 21), 79234 + (enchant_id - 21))
            elif enchant_id <= 35:
                expected = (enchant_id, 226600 + 20 * (enchant_id - 29), 79219 + (enchant_id - 29))
            elif enchant_id <= 38:
                expected = (enchant_id, 226980 + 10 * (enchant_id - 36), 79242 + (enchant_id - 36))
            elif enchant_id <= 46:
                expected = (enchant_id, 226740 + 20 * (enchant_id - 39), 79226 + (enchant_id - 39))
            elif enchant_id <= 48:
                expected = (enchant_id, 227010 + 10 * (enchant_id - 47), 79245 + (enchant_id - 47))
            elif enchant_id <= 57:
                expected = (enchant_id, 227030 + 20 * (enchant_id - 49), 79247 + (enchant_id - 49))
            elif enchant_id <= 64:
                expected = (enchant_id, 227210 + 20 * (enchant_id - 58), 79256 + (enchant_id - 58))
            elif enchant_id <= 74:
                expected = (enchant_id, 227350 + 20 * (enchant_id - 65), 79263 + (enchant_id - 65))
            elif enchant_id <= 93:
                expected = (enchant_id, 227700 + 20 * (enchant_id - 75), 79288 + (enchant_id - 75))
            else:
                expected = (enchant_id, 228200 + 20 * (enchant_id - 94), 79307 + (enchant_id - 94))
            self.assertEqual((enchant.id, enchant.aura, enchant.item), expected)

    def test_the_spells_are_in_the_reservation_and_the_scope(self):
        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        for name, reg in self.registries.items():
            self.assertEqual(scopes.source_scope(f"world/mystic_enchants_{name}.py"), "mystic_enchants")
            for spell in reg.spells:
                self.assertTrue(in_reservation("spell", spell["id"]), (name, spell["id"]))

    def test_the_enchant_and_clause_auras_are_hidden_and_never_saved(self):
        for module in M.PILOTS:
            reg = self.registries[pilot_name(module)]
            spells = {s["id"]: s for s in reg.spells}
            unsaved = {row["spell_id"] for row in reg.custom_attrs
                       if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}
            for enchant in module.ENCHANTS:
                for aura in (enchant.aura, *(c.aura for c in enchant.clauses if c.aura)):
                    self.assertTrue(spells[aura]["attributes"] & ATTR0_PASSIVE, aura)
                    self.assertIn(aura, unsaved)

    def test_the_aura_texts_fit_the_database_column(self):
        # spell_dbc.AuraDescription_Lang_enUS is varchar(550), so a longer text fails the import. The descriptions are
        # a TEXT column. Potency formulas are already written out here.
        for name, reg in self.registries.items():
            for spell in reg.spells:
                text = spell["raw_overrides"].get("AuraDescription_Lang_enUS") or ""
                self.assertLessEqual(len(text), 550, (name, spell["id"]))

    def test_added_spells_exist_and_taught_ones_have_their_tab_rows(self):
        for module in M.PILOTS:
            reg = self.registries[pilot_name(module)]
            spells = {s["id"] for s in reg.spells}
            rows = {(row["spell_id"], row["skill_line"]) for row in reg.skill_line_abilities}
            for added in module.ADDED_SPELLS:
                self.assertIn(added.spell, spells)
                if added.taught:
                    self.assertIn((added.spell, hero_abilities.skill_line_id(added.class_id)), rows)

    def test_the_core_names_the_same_ids(self):
        shared = HEADER.read_text()
        for module in M.PILOTS:
            name = pilot_name(module)
            header = (PLAYER_DIR / f"Enchant{''.join(p.capitalize() for p in name.split('_'))}.h").read_text()
            for key, value in vars(module).items():
                if re.fullmatch(r"ENCHANT_[A-Z_]+", key):
                    self.assertEqual(header_constant(self, shared, key), value, key)
                elif re.fullmatch(r"SPELL_[A-Z_]+_AURA", key):
                    self.assertEqual(header_constant(self, header, key), value, key)


class KitTest(unittest.TestCase):
    def test_a_taught_spell_gets_a_stock_and_a_hero_row(self):
        with tempfile.TemporaryDirectory() as folder:
            source_file = Path(folder) / "taught.py"
            source_file.write_text(
                "from lib import mystic_enchants_kit as kit, mystic_enchants_types as T\n"
                "kit.enchant_aura(226341, 'Taught', 'Taught.')\n"
                "kit.taught_spell_rows(T.taught_spell(8, 226341, kit.DRUID), kit.LINE_DRUID_BALANCE)\n")
            reg = registry.load_class_file(source_file, ids_cfg=IDS)
        rows = [(r["id"], r["skill_line"], r["class_mask"], r["acquire_method"]) for r in reg.skill_line_abilities]
        self.assertEqual(rows, [
            (33282, 574, 1 << 10, 0),
            (33283, hero_abilities.skill_line_id(11), hero_abilities.HERO_CLASS_MASK, 0)])

    def test_the_row_ids_stay_in_the_reservation(self):
        blocks = [IDS["reservations"][name] for name in RESERVATIONS[1:]]
        self.assertEqual(kit.SPELL_BLOCKS, tuple((b["spell"]["start"], b["spell"]["end"]) for b in blocks))
        self.assertEqual(kit.SLA_BLOCK_START, blocks[0]["skilllineability"]["start"])
        for (first, last), block in zip(kit.SPELL_BLOCKS, blocks):
            rows = block["skilllineability"]
            self.assertEqual((kit.sla_row_id(first), kit.sla_row_id(last) + 1), (rows["start"], rows["end"]))

    def test_a_spell_outside_the_blocks_has_no_row_id(self):
        # Both blocks and nothing else: the blocks touch today, so the ids around and between them are checked from
        # the table itself.
        inside = {i for start, end in kit.SPELL_BLOCKS for i in range(start, end + 1)}
        first, last = min(inside), max(inside)
        for spell_id in range(first - 5, last + 6):
            if spell_id in inside:
                kit.sla_row_id(spell_id)
            else:
                with self.assertRaises(ValueError):
                    kit.sla_row_id(spell_id)

    def test_only_a_taught_spell_of_the_block_gets_rows(self):
        with self.assertRaises(ValueError):
            kit.taught_spell_rows(M.helper_spell(8, 226341, 5570), kit.LINE_DRUID_BALANCE)
        with self.assertRaises(ValueError):
            kit.taught_spell_rows(M.taught_spell(8, 5570, kit.DRUID), kit.LINE_DRUID_BALANCE)

    def test_every_clause_constant_of_an_enchant_header_is_a_clause(self):
        """IsClauseActive counts from 1 and refuses anything else, so a constant of 0 turns its clause off silently."""
        seen = 0
        for header in sorted(HEADER.parent.glob("Enchant*.h")):
            for name, value in re.findall(r"\b(CLAUSE_\w+)\s*=\s*(\d+)", header.read_text(encoding="utf-8")):
                seen += 1
                self.assertGreaterEqual(int(value), 1, f"{header.name}: {name}")
        self.assertGreater(seen, 50)


if __name__ == "__main__":
    unittest.main()
