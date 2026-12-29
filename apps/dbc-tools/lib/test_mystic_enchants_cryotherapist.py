"""
Classless enchants W8, Cryotherapist: the spells `source/world/mystic_enchants_cryotherapist.py` declares and the
definition `lib/mystic_enchants_w8/cryotherapist.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import lint, source  # noqa: E402
from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib.dsl import AuraType, registry  # noqa: E402
from lib.mystic_enchants_w8 import cryotherapist as P  # noqa: E402

CORE = TOOL_ROOT.parent.parent / "src" / "server"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_cryotherapist.py"
HEADER = CORE / "game" / "Entities" / "Player" / "EnchantCryotherapist.h"
SCRIPT = CORE / "scripts" / "Custom" / "custom_enchant_cryotherapist.cpp"
FIRST, LAST = 227800, 227819
HOLY_FROST, FROST = 18, 16
ICE_LANCE_ICON = 186                # the Frost triple damage is keyed on it
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_NOT_A_PROC = 0x200
ATTR5_TICK_AT_ONCE, ATTR5_HASTED = 0x200, 0x2000


class CryotherapistTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.channel = cls.spells[P.SPELL_ICY_PENANCE]
        cls.bolt = cls.spells[P.SPELL_ICY_PENANCE_BOLT]

    def raw(self, spell: dict, column: str):
        return spell["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (80, FIRST, 79293))
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2, FIRST + 3])
        self.assertLessEqual(max(self.spells), LAST)
        header = HEADER.read_text()
        for name in ("CRYOTHERAPIST_AURA", "ICY_PENANCE", "ICY_PENANCE_BOLT", "CRYOTHERAPY"):
            self.assertRegex(header, rf"SPELL_{name}\s+= {getattr(P, 'SPELL_' + name)},")

    def test_the_aura_holds_the_numbers(self):
        effects = self.spells[FIRST]["_spell"].effects
        self.assertEqual([(int(e.apply_aura), e.base_points + 1) for e in effects],
                         [(int(AuraType.DUMMY), n) for n in (20, 5, 45)])
        text = self.raw(self.spells[FIRST], "Description_Lang_enUS")
        for part in ("up to $s2 injured allies", "$s1% of the damage", "$s3% of an ally's", "within 15 yards"):
            self.assertIn(part, text)

    def test_the_proc_row_is_every_direct_frost_hit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(
            {k: row[k] for k in ("SpellId", "SchoolMask", "SpellFamilyName", "SpellFamilyMask0", "SpellFamilyMask1",
                                 "SpellFamilyMask2", "ProcFlags", "SpellTypeMask", "SpellPhaseMask", "HitMask",
                                 "AttributesMask", "Chance", "Cooldown")},
            dict(SpellId=FIRST, SchoolMask=FROST, SpellFamilyName=0, SpellFamilyMask0=0, SpellFamilyMask1=0,
                 SpellFamilyMask2=0, ProcFlags=0x10000, SpellTypeMask=1, SpellPhaseMask=2, HitMask=0,
                 AttributesMask=2, Chance=100, Cooldown=0))

    def test_icy_penance_is_three_hasted_bolts(self):
        dummy, trigger = self.channel["_spell"].effects
        self.assertEqual((int(dummy.apply_aura), dummy.implicit_target_a), (int(AuraType.DUMMY), 6))
        self.assertEqual((int(trigger.apply_aura), trigger.implicit_target_a, trigger.amplitude, trigger.trigger_spell),
                         (int(AuraType.PERIODIC_TRIGGER_SPELL), 1, 1000, P.SPELL_ICY_PENANCE_BOLT))
        self.assertEqual((self.channel["duration_ms"], self.channel["cooldown_ms"], self.channel["school"]),
                         (3000, 12000, HOLY_FROST))
        ex5 = self.raw(self.channel, "AttributesEx5")
        self.assertTrue(ex5 & ATTR5_HASTED)
        self.assertFalse(ex5 & ATTR5_TICK_AT_ONCE)      # Penance's: a fourth bolt
        self.assertTrue(self.raw(self.channel, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)

    def test_the_bolt(self):
        (effect,) = self.bolt["_spell"].effects
        self.assertEqual((effect.sp_potency, effect.ap_potency, effect.implicit_target_a), (40.0, 0.0, 77))
        self.assertEqual((self.bolt["school"], self.raw(self.bolt, "DefenseType")), (HOLY_FROST, 1))
        # It must raise the caster's proc events, or it never heals.
        self.assertTrue(self.raw(self.bolt, "AttributesEx3") & ATTR3_NOT_A_PROC)
        self.assertFalse(self.raw(self.bolt, "AttributesEx3") & kit.ATTR3_SUPPRESS_CASTER_PROCS)

    def test_icy_penance_is_not_a_penance(self):
        for spell_id, spell in self.spells.items():
            for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
                self.assertEqual(self.raw(spell, column), 0, (spell_id, column))
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.original, added.taught, added.class_id),
                         (P.SPELL_ICY_PENANCE, 0, True, kit.PRIEST))

    def test_no_spell_has_the_ice_lance_icon(self):
        for spell in self.spells.values():
            self.assertNotEqual(spell["_spell"].spell_icon_id, ICE_LANCE_ICON, spell["id"])

    def test_the_buff_text_names_no_amount(self):
        # The client reads $s1 from Spell.dbc, where the amount of a scripted heal is 0.
        self.assertNotIn("$s", self.raw(self.spells[P.SPELL_CRYOTHERAPY], "AuraDescription_Lang_enUS"))

    def test_the_bindings(self):
        bound = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual(bound, {(FIRST, "spell_custom_cryotherapist"),
                                 (P.SPELL_ICY_PENANCE, "spell_custom_cryotherapist_icy_penance"),
                                 (P.SPELL_CRYOTHERAPY, kit.ALLY_HOT_SCRIPT)})
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text())),
                         {name for _, name in bound} - {kit.ALLY_HOT_SCRIPT})

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        heal, penance = enchant.clauses
        self.assertEqual(heal.requires, T.all_of(T.any_of(P.FROSTBOLT, P.ICE_LANCE)))
        self.assertEqual(penance.requires, T.all_of(T.any_of(P.FLASH_HEAL, P.GREATER_HEAL)))
        header = HEADER.read_text()
        self.assertIn("CLAUSE_CRYOTHERAPY = 1;", header)
        self.assertIn("CLAUSE_ICY_PENANCE = 2;", header)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
