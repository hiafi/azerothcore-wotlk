"""
Classless enchants W3, Demonic Persistence: the spells `source/world/mystic_enchants_demonic_persistence.py` declares
and the definition `lib/mystic_enchants_w3/demonic_persistence.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint, source  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w3 import demonic_persistence as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_demonic_persistence.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantDemonicPersistence.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp"
FIRST, LAST = 226860, 226879

ATTR3_SUPPRESS_CASTER_PROCS = 0x10000
AURA_MOD_DAMAGE_PERCENT_DONE = 79


def header_value(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", HEADER.read_text())
    assert match, name
    return int(match.group(1))


class DemonicPersistenceTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.procs = {row["SpellId"]: row for row in cls.reg.spell_procs}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (45, FIRST, 79232))
        self.assertEqual(P.SPELL_DEMONIC_PERSISTENCE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_ids_match_the_header(self):
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                self.assertEqual(header_value(name), value, name)
        for name, value in (("SPELL_HAND_OF_GULDAN", P.HAND_OF_GULDAN), ("SPELL_INCINERATE", P.INCINERATE),
                            ("SPELL_MIND_BLAST", P.MIND_BLAST), ("SPELL_FEL_FIREBOLT", P.FEL_FIREBOLT),
                            ("CUT_MS", P.CUT_MS), ("CUT_LIMIT_MS", P.CUT_LIMIT_MS), ("MAX_STACKS", P.MAX_STACKS)):
            self.assertEqual(header_value(name), value, name)

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        cut, sacrifice = enchant.clauses
        self.assertEqual(cut.requires, T.all_of(200820))
        # The trigger first, then the imps' summon.
        self.assertEqual(sacrifice.requires, T.all_of(T.any_of(29722, 8092), 200820))
        self.assertEqual((cut.aura, sacrifice.aura), (0, 0))
        self.assertEqual((header_value("CLAUSE_CUT"), header_value("CLAUSE_SACRIFICE")), (1, 2))

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", code)), {name for _, name in self.scripts})
        # Only the enchant aura is bound: no stock spell gets a second script.
        self.assertEqual({spell_id for spell_id, _ in self.scripts}, {P.SPELL_DEMONIC_PERSISTENCE_AURA})
        self.assertIn("UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL", code)

    def test_the_row_is_every_direct_hit_of_any_family(self):
        (row,) = self.procs.values()
        self.assertEqual(row["SpellId"], P.SPELL_DEMONIC_PERSISTENCE_AURA)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"], row["SchoolMask"]), (0, 0, 0, 0, 0))
        # Direct hits, phase HIT, triggered casts kept out (the sacrifice's own hit, any copy).
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["AttributesMask"]), (0x10000, 1, 2, 0, 0))

    def test_the_sacrifice_is_a_copy_like_fire_hit(self):
        hit = self.spells[P.SPELL_DEMONIC_SACRIFICE]
        raw = hit["raw_overrides"]
        self.assertEqual(hit["school"], 4)
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertTrue(raw["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS)
        (effect,) = hit["_spell"].effects
        self.assertEqual((effect.sp_potency, effect.implicit_target_a), (40.0, 6))

    def test_the_demon_buff_stacks_to_four_for_fifteen_seconds(self):
        buff = self.spells[P.SPELL_DEMONIC_PERSISTENCE_BUFF]
        raw = buff["raw_overrides"]
        self.assertEqual(buff["duration_ms"], 15000)
        self.assertEqual(raw["CumulativeAura"], 4)
        self.assertEqual(raw["SpellClassSet"], 0)
        (effect,) = buff["_spell"].effects
        self.assertEqual((int(effect.apply_aura), effect.base_points + 1, effect.misc_value),
                         (AURA_MOD_DAMAGE_PERCENT_DONE, 5, 127))

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])
        self.assertEqual(lint.check_potency_defense_type(built, set()), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_nothing_is_an_added_spell(self):
        self.assertEqual(P.ADDED_SPELLS, ())


if __name__ == "__main__":
    unittest.main()
