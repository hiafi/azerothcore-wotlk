"""
Classless enchants W8, Cauterizing Flames: the spells `source/world/mystic_enchants_cauterizing_flames.py` declares
and the definition `lib/mystic_enchants_w8/cauterizing_flames.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import AuraType, EffectType, School, registry  # noqa: E402
from lib.mystic_enchants_types import all_of  # noqa: E402
from lib.mystic_enchants_w8 import cauterizing_flames as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_cauterizing_flames.py"
FIRST, LAST = 227780, 227799


class CauterizingFlamesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.typed = {s["id"]: s["_spell"] for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (79, FIRST, 79292))
        self.assertEqual(P.SPELL_CAUTERIZING_FLAMES_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def test_each_clause_needs_its_own_kit(self):
        holy_fire, cauterizing_fire = P.ENCHANTS[0].clauses
        self.assertEqual(holy_fire.requires, all_of(P.HOLY_FIRE))
        self.assertEqual(cauterizing_fire.requires, all_of(P.FIREBALL))
        self.assertEqual([(a.spell, a.taught, a.original) for a in P.ADDED_SPELLS],
                         [(P.SPELL_CAUTERIZING_FIRE, True, 0)])

    def test_no_class_rule_reaches_the_spells(self):
        # Class set 0 and no mask: not Holy Fire, not Fireball, not Atonement's proc row.
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))
        for spell_id in self.spells:
            raw = self.raw(spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertFalse(any(raw.get(f"SpellClassMask_{n}") for n in (1, 2, 3)), spell_id)
            if spell_id != FIRST:
                self.assertEqual(self.spells[spell_id]["school"], int(School.HOLY | School.FIRE), spell_id)

    def test_the_button_is_split_by_target(self):
        button, raw = self.typed[P.SPELL_CAUTERIZING_FIRE], self.raw(P.SPELL_CAUTERIZING_FIRE)
        (effect,) = button.effects
        self.assertEqual((int(effect.type), effect.implicit_target_a), (int(EffectType.DUMMY), 25))
        self.assertEqual((button.cast_time_ms, button.cooldown_ms), (2000, 8000))
        self.assertEqual(raw["RangeIndex"], 160)            # 30 yards to an enemy, 40 to an ally
        self.assertEqual(raw["DefenseType"], 1)             # haste shortens the cast
        self.assertFalse(raw.get("FacingCasterFlags"))      # an ally may stand behind
        self.assertFalse(raw.get("Speed"))                  # the half flies
        self.assertFalse(raw.get("AttributesEx2", 0) & kit.ATTR2_IGNORE_LINE_OF_SIGHT)
        self.assertEqual(raw["AttributesEx"], 0x80)         # a reflected button would heal the caster
        self.assertEqual(raw["AttributesEx2"], 0x20000)
        self.assertEqual(raw["AttributesEx3"], 0x70000)

    def test_the_halves(self):
        for spell_id, target, types, aura in (
                (P.SPELL_CAUTERIZING_FIRE_DAMAGE, 6, EffectType.SCHOOL_DAMAGE, AuraType.PERIODIC_DAMAGE),
                (P.SPELL_CAUTERIZING_FIRE_HEAL, 21, EffectType.HEAL, AuraType.PERIODIC_HEAL)):
            direct, periodic = self.typed[spell_id].effects
            self.assertEqual((int(direct.type), int(periodic.apply_aura)), (int(types), int(aura)))
            self.assertEqual((direct.implicit_target_a, periodic.implicit_target_a), (target, target))
            self.assertEqual((direct.time_basis_ms, periodic.amplitude), (P.CAST_MS, 2000))
            # Three ticks of 2 sec at 10 are the 30 over 6 sec.
            self.assertAlmostEqual(periodic.sp_potency * 3 * periodic.amplitude / P.CAST_MS, P.OVER_TIME_POTENCY)
            self.assertEqual(self.typed[spell_id].duration_ms, 6000)
            raw = self.raw(spell_id)
            self.assertEqual(raw["DefenseType"], 1)
            # SUPPRESS_CASTER_PROCS would silence the enchant's own row.
            self.assertFalse(raw["AttributesEx3"] & kit.ATTR3_SUPPRESS_CASTER_PROCS)
        damage, heal = (self.typed[i].effects[0].sp_potency
                        for i in (P.SPELL_CAUTERIZING_FIRE_DAMAGE, P.SPELL_CAUTERIZING_FIRE_HEAL))
        self.assertEqual((damage, heal), (60.0, 70.0))

    def test_the_proc_row(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SchoolMask"], row["SpellFamilyName"], row["ProcFlags"]),
                         (FIRST, 2, 0, 0x50000))
        self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"], row["AttributesMask"], row["Chance"]),
                         (1, 2, 2, 100))

    def test_the_percents_are_on_the_aura(self):
        aura = self.spells[FIRST]
        self.assertEqual([aura[f"effect{n}"]["base_points"] + aura[f"effect{n}"]["die_sides"] for n in (1, 2)],
                         [25, 30])
        for clause, pct in zip(P.ENCHANTS[0].clauses, (25, 30)):
            self.assertIn(f"{pct}%", clause.text)

    def test_the_scripts_and_the_core_ids(self):
        scripts = [(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names]
        self.assertEqual(sorted(scripts), [(P.SPELL_CAUTERIZING_FLAMES_AURA, "spell_custom_cauterizing_flames"),
                                           (P.SPELL_CAUTERIZING_FIRE, "spell_custom_cauterizing_fire")])
        src = TOOL_ROOT.parents[1] / "src" / "server"
        cpp = (src / "scripts" / "Custom" / "custom_enchant_cauterizing_flames.cpp").read_text(encoding="utf-8")
        for _, name in scripts:
            self.assertIn(f"RegisterSpellScript({name});", cpp)
        header = (src / "game" / "Entities" / "Player" / "EnchantCauterizingFlames.h").read_text(encoding="utf-8")
        for name in ("SPELL_CAUTERIZING_FIRE", "SPELL_CAUTERIZING_FIRE_DAMAGE", "SPELL_CAUTERIZING_FIRE_HEAL",
                     "SPELL_CAUTERIZING_FLAMES_HEAL"):
            self.assertRegex(header, rf"\b{name}\s*= {getattr(P, name)}\b")
        self.assertRegex(header, rf"\bHEAL_ALLIES = {P.HEAL_ALLIES}\b")


if __name__ == "__main__":
    unittest.main()
