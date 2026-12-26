"""
Classless enchants W3, Forked Bolt (the Lightning Bolt amplifier; working name): the spells
`source/world/mystic_enchants_amp_lightning_bolt.py` declares, the proc row, the bindings and the definition
`lib/mystic_enchants_w3/amp_lightning_bolt.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib import mystic_enchants_data as M  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w3 import amp_lightning_bolt as P  # noqa: E402
from lib.mystic_enchants_w3 import elemental_destruction as ED  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_amp_lightning_bolt.py"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantAmpLightningBolt.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_amp_lightning_bolt.cpp"
FIRST, LAST = 227010, 227019
OVERLOAD_COPIES = (202591, 202592, 202593)


class AmpLightningBoltTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (47, FIRST, 79245))
        self.assertEqual(P.ENCHANT_ELEMENTAL_DESTRUCTION, ED.ENCHANT_ELEMENTAL_DESTRUCTION)

    def test_every_spell_is_in_the_block_and_matches_the_header(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        header = HEADER.read_text()
        for name, value in vars(P).items():
            if name.startswith("SPELL_"):
                self.assertIn(value, self.spells, name)
                match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
                self.assertTrue(match and int(match.group(1)) == value, name)
        self.assertEqual(int(re.search(r"\bCOPY_PCT\s*=\s*(\d+)", header).group(1)), P.COPY_PCT)
        self.assertEqual(float(re.search(r"\bFORK_RADIUS\s*=\s*([\d.]+)f", header).group(1)), P.FORK_RADIUS)

    def test_every_binding_has_its_script(self):
        code = SCRIPT.read_text()
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", code))
        self.assertEqual(registered, {name for _, name in self.scripts})

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_the_clause_needs_only_lightning_bolt(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        # Lightning Bolt, or Elemental Destruction on (it teaches Energy Bolt, a twin of Lightning Bolt).
        self.assertEqual(clause.requires, T.all_of(T.any_of(P.LIGHTNING_BOLT, T.enchant_on(41))))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)
        self.assertIn(f"{P.COPY_PCT}%", clause.text)

    def test_nothing_is_taught_or_a_helper(self):
        # A copy registered with an original would count as Lightning Bolt for every OriginalOf site.
        self.assertEqual(P.ADDED_SPELLS, ())
        self.assertNotIn(P.SPELL_FORK, {added.spell for added in M.ADDED_SPELLS})

    def test_the_proc_row_is_family_0_and_never_sees_triggered_casts(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SchoolMask"], row["AttributesMask"]), (0, 0, 0))
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"]), (1, 2, 3))
        self.assertEqual((row["ProcFlags"], row["Chance"]), (0x10000, 100))

    def test_the_fallback_is_thirty_percent_of_a_lightning_bolt(self):
        shaman = (TOOL_ROOT / "source" / "classes" / "shaman" / "shaman_spells.py").read_text()
        block = shaman[shaman.index("lightning_bolt_403 = spell("):]
        block = block[:block.index("\n)\n")]
        (potency,) = re.findall(r"SCHOOL_DAMAGE, sp_potency=([\d.]+)", block)
        self.assertEqual(float(potency), P.LIGHTNING_BOLT_SP_POTENCY)
        self.assertEqual(P.COPY_PCT, 30)
        self.assertAlmostEqual(P.FORK_POTENCY, P.LIGHTNING_BOLT_SP_POTENCY * 0.3, places=4)

    def test_the_fork_spends_and_grants_nothing(self):
        fork = self.spells[P.SPELL_FORK]
        raw = fork.get("raw_overrides") or fork
        # Family 0 and no class bits: Lightning Overload's row -30675 (family 11 d0 0x3), Clearcasting, Elemental
        # Mastery, Maelstrom Weapon and Mental Quickness 30814 (family 11, TRIGGERED_CAN_PROC) never match it.
        self.assertEqual(raw.get("SpellClassSet", 0), 0)
        for col in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
            self.assertEqual(raw.get(col, 0), 0, col)
        self.assertTrue(raw["AttributesEx3"] & 0x00010000)     # SUPPRESS_CASTER_PROCS: it feeds no engine
        self.assertEqual(raw["SpellVisualID_1"], 173)          # Lightning Bolt's missile
        self.assertIn((P.SPELL_FORK, "spell_custom_amp_lightning_bolt_fork"), self.scripts)

    def test_the_bolt_and_its_twins_are_bound_but_not_the_overload_copies(self):
        bolts = {spell for spell, name in self.scripts if name == "spell_custom_amp_lightning_bolt_bolt"}
        twins = {added.spell for added in M.ADDED_SPELLS if added.taught and added.original == P.LIGHTNING_BOLT}
        self.assertEqual(bolts, {P.LIGHTNING_BOLT} | twins)
        self.assertFalse(bolts & set(OVERLOAD_COPIES))


if __name__ == "__main__":
    unittest.main()
