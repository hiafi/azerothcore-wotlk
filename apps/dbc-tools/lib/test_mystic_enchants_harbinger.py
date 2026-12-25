"""
Classless enchants P1, Harbinger of Pestilence: the spells `source/world/mystic_enchants_harbinger.py` declares, the
definition `lib/mystic_enchants_p1/harbinger.py`, and what they must share with Insect Swarm
(`source/classes/druid/`) and Haunt.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_p1 import harbinger as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantHarbinger.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_harbinger.cpp"

SHADOW, NATURE = 32, 8
PLAGUE = SHADOW | NATURE
PERIODIC_DAMAGE = 3
SCHOOL_DAMAGE = 2
EXCLUSIVE_FROM_SAME_CASTER = 2


class HarbingerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(TOOL_ROOT / "source" / "world" / "mystic_enchants_harbinger.py",
                                           ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        druid = {s["id"]: s for s in registry.load_class_package(
            CLASSES / "druid", ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
            shapeshift_index=id_blocks.state.load_stock_rows(id_blocks.dbcfmt.SPELLSHAPESHIFTFORM),
            creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}
        cls.swarm, cls.swarm_copy = druid[P.INSECT_SWARM], druid[P.INSECT_SWARM_COPY]

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids_stay_in_the_block(self):
        self.assertEqual(sorted(self.spells), list(range(226340, 226349)))

    def test_plague_is_insect_swarm_but_for_school_look_and_text(self):
        plague = self.spells[P.SPELL_PLAGUE]
        self.assertEqual((plague["school"], self.swarm["school"]), (PLAGUE, NATURE))
        for column in ("attributes", "dispel", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost",
                       "mana_cost_pct", "range_yards", "duration_ms", "effect1"):
            self.assertEqual(plague[column], self.swarm[column], column)
        for column in ("AttributesEx", "AttributesEx2", "AttributesEx3", "AttributesEx4", "AttributesEx5",
                       "AttributesEx6", "DefenseType", "PreventionType", "InterruptFlags", "ShapeshiftMask",
                       "SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "SpellLevel",
                       "SpellVisualID_1", "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.raw(P.SPELL_PLAGUE, column), self.swarm["raw_overrides"].get(column, 0), column)
        self.assertNotEqual(plague["spell_icon_id"], self.swarm["spell_icon_id"])

    def test_the_copy_is_the_insect_swarm_copy(self):
        copy = self.spells[P.SPELL_PLAGUE_COPY]
        self.assertEqual((copy["school"], self.swarm_copy["school"]), (PLAGUE, NATURE))
        for column in ("attributes", "dispel", "mana_cost_pct", "range_yards", "duration_ms", "effect1"):
            self.assertEqual(copy[column], self.swarm_copy[column], column)
        for column in ("DefenseType", "SpellClassSet", "SpellClassMask_1", "SpellLevel"):
            self.assertEqual(self.raw(P.SPELL_PLAGUE_COPY, column), self.swarm_copy["raw_overrides"][column], column)
        self.assertFalse([s for s in self.scripts if s[0] == P.SPELL_PLAGUE_COPY])      # a copy never spreads

    def test_one_place_on_the_target_per_caster(self):
        members = {row["spell_id"] for row in self.reg.spell_groups if row["id"] == P.GROUP_SWARM}
        self.assertEqual(members, {P.INSECT_SWARM, P.INSECT_SWARM_COPY, P.SPELL_PLAGUE, P.SPELL_PLAGUE_COPY})
        self.assertEqual(len(self.reg.spell_groups), 4)
        self.assertEqual([(r["group_id"], r["stack_rule"]) for r in self.reg.spell_group_rules],
                         [(P.GROUP_SWARM, EXCLUSIVE_FROM_SAME_CASTER)])
        block = IDS["reservations"]["mystic_enchants_2"]["spell_group"]
        self.assertTrue(block["start"] <= P.GROUP_SWARM <= block["end"])

    def test_the_stack_buff(self):
        buff = self.spells[P.SPELL_HARBINGER_STACK]
        self.assertFalse(buff["attributes"] & kit.ATTR0_PASSIVE)                        # a passive aura is never sent
        self.assertEqual(buff["duration_ms"], 15000)
        self.assertEqual(self.raw(P.SPELL_HARBINGER_STACK, "CumulativeAura"), 5)
        unsaved = {r["spell_id"] for r in self.reg.custom_attrs if r["attributes"] & kit.ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertEqual(unsaved, {P.SPELL_HARBINGER_AURA, P.SPELL_HARBINGER_STACK})

    def test_the_burst_and_the_swarm(self):
        burst, swarm = self.spells[P.SPELL_BILE_BURST], self.spells[P.SPELL_BILE_SWARM]
        self.assertEqual((burst["school"], swarm["school"]), (PLAGUE, PLAGUE))
        self.assertEqual((burst["effect1"]["type"], burst["effect1"]["_potency"]["total_potency"]),
                         (SCHOOL_DAMAGE, 20.0))
        # read raw by the script: no die, or the cast value would be one lower
        self.assertEqual(burst["effect2"]["die_sides"], 0)
        effect = swarm["effect1"]
        self.assertEqual((effect["apply_aura"], swarm["duration_ms"]), (PERIODIC_DAMAGE, 6000))
        self.assertEqual(effect["_potency"]["total_potency"] * effect["_potency"]["ticks"], 60.0)
        for spell_id in (P.SPELL_PLAGUE_COPY, P.SPELL_BILE_BURST, P.SPELL_BILE_SWARM):
            self.assertGreater(self.spells[spell_id]["range_yards"], 0, spell_id)       # else its cast fails silently
            self.assertEqual(self.raw(spell_id, "DefenseType"), 1, spell_id)            # else no spell power

    def test_a_probe_has_the_class_set_and_mask_of_its_spells(self):
        def reads(spell_id: int):
            return tuple(self.raw(spell_id, c) for c in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2",
                                                         "SpellClassMask_3", "DefenseType", "EquippedItemClass",
                                                         "AttributesEx3", "AttributesEx6"))

        self.assertEqual(reads(P.SPELL_PLAGUE_SHADOW_PROBE), reads(P.SPELL_PLAGUE_COPY))
        for spell_id in (P.SPELL_BILE_SHADOW_PROBE, P.SPELL_BILE_NATURE_PROBE):
            self.assertEqual(reads(spell_id), reads(P.SPELL_BILE_BURST))
            self.assertEqual(reads(spell_id), reads(P.SPELL_BILE_SWARM))
        self.assertEqual([self.spells[s]["school"] for s in (P.SPELL_PLAGUE_SHADOW_PROBE, P.SPELL_BILE_SHADOW_PROBE,
                                                             P.SPELL_BILE_NATURE_PROBE)], [SHADOW, SHADOW, NATURE])

    def test_no_spell_modifies_or_procs_off_other_spells(self):
        self.assertEqual(self.reg.spell_procs, [])
        for spell_id, spell in self.spells.items():
            self.assertFalse(self.raw(spell_id, "ProcTypeMask"), spell_id)
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_PLAGUE, "spell_dru_insect_swarm"), (P.SPELL_PLAGUE, "spell_dru_insect_swarm_cast"),
            (P.SPELL_HARBINGER_AURA, "spell_enchant_harbinger_aura"),
            (P.WRATH, "spell_enchant_harbinger_wrath"), (P.HAUNT, "spell_enchant_harbinger_haunt"),
            (P.SPELL_BILE_BURST, "spell_enchant_harbinger_burst")})
        script = SCRIPT.read_text()
        for _, name in self.scripts:
            if name.startswith("spell_enchant_"):
                self.assertIn(f"RegisterSpellScript({name});", script)

    def test_the_clauses(self):
        enchant, = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses],
                         [(), T.all_of(P.HAUNT), T.all_of(P.HAUNT, P.WRATH)])
        self.assertIn("not spent", enchant.clauses[1].text)
        plague, copy = P.ADDED_SPELLS
        self.assertEqual((plague.spell, plague.original, plague.taught, plague.class_id), (226341, 5570, True, 11))
        self.assertEqual((copy.spell, copy.original, copy.taught), (226342, 200352, False))

    def test_the_core_names_the_same_ids(self):
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertRegex(header, rf"\b{name}\s*=\s*{value},")
        self.assertRegex(header, rf"MAX_STACKS = {P.MAX_STACKS};")
        self.assertRegex(header, rf"BURST_NEARBY = {P.BURST_NEARBY};")
        self.assertEqual(len(re.findall(r"\bCLAUSE_[A-Z]+\s*=", header)), len(P.ENCHANTS[0].clauses))


if __name__ == "__main__":
    unittest.main()
