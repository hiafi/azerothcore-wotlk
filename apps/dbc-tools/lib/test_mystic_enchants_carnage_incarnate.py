"""
Classless enchants W7, Carnage Incarnate: the spells `source/world/mystic_enchants_carnage_incarnate.py` declares and
the definition `lib/mystic_enchants_w7/carnage_incarnate.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, lint, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w7 import carnage_incarnate as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_carnage_incarnate.py"
CLASSES = TOOL_ROOT / "source" / "classes"
CORE = REPO_ROOT / "src" / "server"
HEADER = CORE / "game" / "Entities" / "Player" / "EnchantCarnageIncarnate.h"
SCRIPT = CORE / "scripts" / "Custom" / "custom_enchant_carnage_incarnate.cpp"
WARRIOR_MECHANICS = CORE / "game" / "Entities" / "Unit" / "WarriorMechanics.cpp"
SPELL_DBC = REPO_ROOT / "var" / "extractors" / "dbc" / "Spell.dbc"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227760, 227779

NOT_SHAPESHIFTED = 0x10000
REQUIRES_MAIN_HAND_WEAPON = 0x400
DO_NOT_RESET_COMBAT_TIMERS = 0x20000
AREA = (22, 15)
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def load_package(name: str):
    return registry.load_class_package(
        CLASSES / name, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
        existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
        shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM), live_data=LIVE,
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class CarnageIncarnateTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS, existing_group_ids=id_blocks._AnySet())
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        warrior, druid = load_package("warrior"), load_package("druid")
        cls.rend = next(s for s in warrior.spells if s["id"] == P.REND)
        cls.rend_scripts = {row["ScriptName"] for row in warrior.spell_script_names if row["spell_id"] == P.REND}
        cls.swipe = next(s for s in druid.spells if s["id"] == P.SWIPE_BEAR)

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def value(self, effect: dict) -> int:
        return effect["base_points"] + effect["die_sides"]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (78, FIRST, 79291))
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 7)))
        header = HEADER.read_text()
        for name in ("SPELL_CARNAGE_INCARNATE_AURA", "SPELL_REND_CARNAGE", "SPELL_EMPOWERED_SWIPE", "SPELL_BLOOD",
                     "SPELL_CARNAGE_INCARNATE", "SPELL_CARNAGE_PULSE", "SPELL_CARNAGE_HEAL"):
            self.assertRegex(header, rf"\b{name}\s*=\s*{getattr(P, name)},", name)
        self.assertIn(f"MAX_BLOOD = {P.MAX_BLOOD};", header)

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_rend_carnage_is_rend_for_a_bear(self):
        twin, rend = self.spells[P.SPELL_REND_CARNAGE], self.rend
        for column in ("mana_cost", "power_type", "range_yards", "school", "mechanic", "duration_ms", "cooldown_ms"):
            self.assertEqual(twin[column], rend[column], column)
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "AttributesEx",
                       "AttributesEx6", "SpellLevel", "BaseLevel", "DefenseType", "PreventionType", "RangeIndex",
                       "SpellDescriptionVariableID", "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.raw(P.SPELL_REND_CARNAGE, column), rend["raw_overrides"].get(column, 0), column)
        self.assertEqual(twin["effect1"], rend["effect1"])      # the potency and the bleed mechanic too
        self.assertFalse(twin.get("effect2"))
        # What differs: the forms and no weapon.
        self.assertEqual(twin["attributes"], rend["attributes"] & ~NOT_SHAPESHIFTED)
        self.assertEqual(self.raw(P.SPELL_REND_CARNAGE, "ShapeshiftMask"),
                         self.swipe["raw_overrides"]["ShapeshiftMask"])
        self.assertEqual(self.raw(P.SPELL_REND_CARNAGE, "EquippedItemClass"), -1)
        self.assertFalse(self.raw(P.SPELL_REND_CARNAGE, "AttributesEx3") & REQUIRES_MAIN_HAND_WEAPON)
        self.assertTrue(self.raw(P.SPELL_REND_CARNAGE, "AttributesEx2") & DO_NOT_RESET_COMBAT_TIMERS)

    def test_rend_carnage_counts_as_rend(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(78, P.SPELL_REND_CARNAGE, 11, P.REND),))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_REND_CARNAGE, kit.LINE_DRUID_FERAL), lines)
        self.assertLessEqual(self.rend_scripts, {name for spell_id, name in self.scripts
                                                 if spell_id == P.SPELL_REND_CARNAGE})

    def test_rend_and_its_twins_share_one_place(self):
        from lib import mystic_enchants_data as M
        twins = {a.spell for a in M.ADDED_SPELLS if a.original == P.REND}
        members = {row["spell_id"] for row in self.reg.spell_groups if row["id"] == P.GROUP_REND}
        self.assertEqual(members, set(P.REND_RANKS) | twins)
        self.assertEqual([(r["group_id"], r["stack_rule"]) for r in self.reg.spell_group_rules], [(1323, 2)])

    @unittest.skipUnless(SPELL_DBC.exists(), "the stock Spell.dbc is in var/extractors/dbc")
    def test_every_rank_is_named(self):
        from lib.dbcfile import read_dbc
        rows = list(read_dbc(SPELL_DBC, dbcfmt.SPELL))
        self.assertEqual({r["ID"] for r in rows if r["SpellClassSet"] == 4 and r["SpellClassMask_1"] & 0x20},
                         set(P.REND_RANKS))
        self.assertEqual({r["ID"] for r in rows if r["SpellClassSet"] == 7 and r["SpellClassMask_2"] & 0x100000},
                         set(P.SWIPE_BEAR_RANKS))

    def test_the_rend_sites_accept_the_twin(self):
        # Juggernaut (a Mortal Strike) casts Rend itself: the only place that may name 772 alone.
        text = WARRIOR_MECHANICS.read_text()
        checks = re.findall(r"MysticEnchants::OriginalOf\(\w+->Id\) [!=]= WarriorData::SPELL_REND\b", text)
        self.assertEqual(len(checks), 3)
        self.assertEqual(len(re.findall(r"OwnAuraIdCountingAs\([^;]*?WarriorData::SPELL_REND\)", text)), 2)
        self.assertEqual(re.findall(r"(\w+)\((?:\w+, )?WarriorData::SPELL_REND,", text), ["CastSpell"])

    def test_the_empowered_swipe_raises_only_swipes_threat(self):
        window = self.spells[P.SPELL_EMPOWERED_SWIPE]
        effect = window["effect1"]
        self.assertEqual((effect["apply_aura"], effect["misc_value"], self.value(effect)), (108, 2, 100))
        swipe = self.swipe["raw_overrides"]
        self.assertEqual(self.raw(P.SPELL_EMPOWERED_SWIPE, "SpellClassSet"), swipe["SpellClassSet"])
        self.assertEqual([self.raw(P.SPELL_EMPOWERED_SWIPE, f"EffectSpellClassMaskA_{n}") for n in (1, 2, 3)],
                         [swipe.get(f"SpellClassMask_{n}", 0) for n in (1, 2, 3)])
        self.assertFalse(self.raw(P.SPELL_EMPOWERED_SWIPE, "ProcCharges"))

    def test_the_state(self):
        state_ = self.spells[P.SPELL_CARNAGE_INCARNATE]
        taken, tick = state_["effect1"], state_["effect2"]
        self.assertEqual((taken["apply_aura"], taken["misc_value"], self.value(taken)), (87, 1, -15))
        self.assertEqual((tick["apply_aura"], tick["amplitude"], self.value(tick)), (226, 1000, 1))
        self.assertEqual(state_["duration_ms"], 10000)
        self.assertEqual(self.raw(P.SPELL_BLOOD, "CumulativeAura"), 12)

    def test_the_pulse(self):
        pulse = self.spells[P.SPELL_CARNAGE_PULSE]
        effect = pulse["effect1"]
        self.assertEqual((effect["implicit_target_a"], effect["implicit_target_b"]), AREA)
        self.assertEqual((pulse["range_yards"], effect["radius_yards"]), (8.0, 8.0))
        self.assertTrue(self.raw(P.SPELL_CARNAGE_PULSE, "AttributesEx3") & kit.ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertFalse(self.raw(P.SPELL_CARNAGE_PULSE, "SpellClassSet"))
        (threat,) = self.reg.spell_threats
        self.assertEqual((threat["entry"], threat["flatMod"], threat["pctMod"]), (P.SPELL_CARNAGE_PULSE, 0, 1.5))

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (FIRST, kit.BEAR_GATE_SCRIPT),
            (P.SPELL_REND_CARNAGE, "spell_warr_rend_arms"),
            (P.SPELL_REND_CARNAGE, "spell_custom_carnage_incarnate_rend"),
            (P.OVERPOWER_CHARGE, "spell_custom_carnage_incarnate_taste"),
            (P.SPELL_CARNAGE_INCARNATE, "spell_custom_carnage_incarnate_state"),
            (P.SPELL_CARNAGE_PULSE, "spell_custom_carnage_incarnate_pulse"),
            *((rank, "spell_custom_carnage_incarnate_swipe") for rank in P.SWIPE_BEAR_RANKS),
        })
        text = SCRIPT.read_text()
        for name in {name for _id, name in self.scripts if name.startswith("spell_custom_carnage_incarnate")}:
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_only_the_twin_and_the_window_carry_class_bits(self):
        self.assertFalse(self.reg.spell_procs)
        for spell_id in self.spells:
            for word in "123":
                if spell_id != P.SPELL_REND_CARNAGE:
                    self.assertFalse(self.raw(spell_id, f"SpellClassMask_{word}"), spell_id)
                for slot in "ABC":
                    if spell_id != P.SPELL_EMPOWERED_SWIPE:
                        self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_buffs_are_never_saved(self):
        attrs = {row["spell_id"]: row["attributes"] for row in self.reg.custom_attrs}
        for spell_id in (P.SPELL_EMPOWERED_SWIPE, P.SPELL_BLOOD, P.SPELL_CARNAGE_INCARNATE):
            self.assertTrue(attrs[spell_id] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED, spell_id)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        rend, swipe, state_ = enchant.clauses
        self.assertEqual(rend.requires, T.all_of(P.SWIPE_BEAR))
        self.assertEqual(swipe.requires, T.all_of(P.TASTE_FOR_BLOOD, P.SWIPE_BEAR))
        self.assertEqual(state_.requires, swipe.requires)
        self.assertRegex(HEADER.read_text(), r"CLAUSE_REND = 1;[\s\S]*CLAUSE_SWIPE = 2;[\s\S]*CLAUSE_STATE = 3;")

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON].lower(), P.TEXTURE.lower())
        for spell in self.spells.values():
            self.assertIn(spell["spell_icon_id"], names, spell["id"])

    def test_the_texts_fit(self):
        for spell_id in self.spells:
            self.assertLessEqual(len(self.raw(spell_id, "AuraDescription_Lang_enUS") or ""), 550, spell_id)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
