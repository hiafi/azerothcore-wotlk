"""
Classless enchants W10, Forbidden Technique: the spells `source/world/mystic_enchants_forbidden_technique.py` declares
and the definition `lib/mystic_enchants_w10/forbidden_technique.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.

Also the hunter class bit of its shot, d2 b18 (census-w10/WP2-REPORT.md "Mask audit"): the Frost Trap object's spell
63487 that carried it is zeroed, and every built hunter row that reads it is an intended reader, so a Classic hunter
sees no change.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w10 import forbidden_technique as P  # noqa: E402
from lib.test_hunter_pet_data import _effect_mask, _u32, package_data  # noqa: E402
from source import gcd_haste  # noqa: E402
from source.classes.hunter import _masks as m  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_forbidden_technique.py"
SERVER = TOOL_ROOT.parent.parent / "src" / "server"
HEADER = SERVER / "game" / "Entities" / "Player" / "EnchantForbiddenTechnique.h"
SAFE_RETURN = HEADER.with_name("EnchantSafeReturn.h")
SCRIPT = SERVER / "scripts" / "Custom" / "custom_enchant_forbidden_technique.cpp"
HUNTER_DATA = HEADER.parent.parent / "Unit" / "Generated" / "HunterData.h"
NPC_CSV = TOOL_ROOT / "source" / "spells" / "npc.csv"
FIRST, LAST = 228200, 228219

EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_WEAPON_PERCENT_DAMAGE, EFFECT_NORMALIZED_WEAPON_DMG = 3, 6, 31, 121
AURA_ADD_FLAT_MODIFIER, SPELLMOD_COST = 107, 14
SCHOOL_SHADOW = 32
D2_SHOT = 0x40000
FROST_TRAP = 63487
# The built hunter rows that read the shot's bit: (id, effect)
INTENDED_READERS = {
    *((i, 1) for i in (19485, 19487, 19488)),     # Mortal Shots
    *((i, 1) for i in (19507, 19508, 19509)),     # Ranged Weapon Specialization
    *((i, 1) for i in (64418, 64419, 64420)),     # Sniper Training buffs
    (202058, 1),                                  # Point of No Escape, aura 271 on every bit
}


class ForbiddenTechniqueTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (94, FIRST, 79307))
        self.assertEqual(P.SPELL_FORBIDDEN_TECHNIQUE_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell_id: int) -> list[dict]:
        return [e for n in (1, 2, 3) if (e := self.spells[spell_id].get(f"effect{n}"))]

    def test_the_header_has_the_same_ids(self):
        header = HEADER.read_text()
        for name in ("SPELL_FORBIDDEN_TECHNIQUE_AURA", "SPELL_FORBIDDEN_TECHNIQUE", "SPELL_FORBIDDEN_DANCE",
                     "SPELL_DUSK_DAGGER"):
            self.assertRegex(header, rf"\b{name}\s*= {getattr(P, name)},")
        self.assertRegex(header, rf"SPELL_AMBUSH\s*= {P.AMBUSH},")
        self.assertRegex(header, rf"SPELL_SHADOW_DANCE\s*= {P.SHADOW_DANCE},")
        self.assertRegex(header, rf"CLAUSE_TECHNIQUE = {P.CLAUSE_TECHNIQUE},")
        self.assertIn(f"MAX_RANGE = {P.RETURN_YARDS}.0f;", SAFE_RETURN.read_text())

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual([[(need.kind, need.value) for need in group] for group in clause.requires], [[(0, P.AMBUSH)]])
        # The weapon is no requirement kind, so the text has to name it, and the limits of the way back
        for part in ("a bow, gun or crossbow", "250% ranged weapon damage", "45 sec cooldown", "25 less Energy",
                     "60% weapon damage", "for 10 sec", "60 yards away or out of sight"):
            self.assertIn(part, clause.text)

    def test_the_shot(self):
        shot = self.spells[P.SPELL_FORBIDDEN_TECHNIQUE]
        self.assertEqual((shot["school"], shot["cooldown_ms"], shot["mana_cost"], shot["mana_cost_pct"]),
                         (SCHOOL_SHADOW, 45000, 0, 0))
        normalized, percent = self.effects(shot["id"])
        self.assertEqual((normalized["type"], normalized["base_points"]), (EFFECT_NORMALIZED_WEAPON_DMG, -1))
        self.assertEqual(percent["type"], EFFECT_WEAPON_PERCENT_DAMAGE)
        self.assertEqual((percent["_potency"]["kind"], P.SHOT_WEAPON_PCT), ("weapon", 250))
        # Range row 34: 0-25 yd without the ranged flag, so it can be shot in melee
        self.assertEqual((shot["range_yards"], self.raw(shot["id"], "RangeIndex")), (25.0, 34))
        self.assertEqual((self.raw(shot["id"], "EquippedItemClass"), self.raw(shot["id"], "EquippedItemSubclass"),
                          self.raw(shot["id"], "DefenseType")), (2, 262156, 3))
        self.assertTrue(self.raw(shot["id"], "AttributesEx2") & 0x20000)    # DO_NOT_RESET_COMBAT_TIMERS
        # A hunter shot on its own bit; its GCD is hasted with the other shots' (201562), so no EXCLUDE entry
        own = tuple(self.raw(shot["id"], f"SpellClassMask_{n}") for n in (1, 2, 3))
        self.assertEqual((self.raw(shot["id"], "SpellClassSet"), own), (9, m.FORBIDDEN_TECHNIQUE_MASK))
        self.assertNotIn(shot["id"], gcd_haste.EXCLUDE)
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.taught, added.original, added.class_id), (shot["id"], True, 0, 3))

    def test_forbidden_dance(self):
        dance = self.spells[P.SPELL_FORBIDDEN_DANCE]
        (cost,) = self.effects(dance["id"])
        self.assertEqual((cost["type"], cost["apply_aura"], cost["misc_value"], cost["base_points"] + 1),
                         (EFFECT_APPLY_AURA, AURA_ADD_FLAT_MODIFIER, SPELLMOD_COST, -25))
        self.assertEqual(dance["duration_ms"], 10000)
        self.assertEqual(self.raw(dance["id"], "SpellClassSet"), 8)
        self.assertEqual([self.raw(dance["id"], f"EffectSpellClassMaskA_{n}") for n in (1, 2, 3)], [0x200, 0, 0])
        self.assertFalse(dance["attributes"] & 0x800000C0)      # visible and cancelable

    def test_the_dusk_dagger_is_weapon_damage_and_sets_nothing_off(self):
        dagger = self.spells[P.SPELL_DUSK_DAGGER]
        damage, *carriers = self.effects(dagger["id"])
        self.assertEqual((damage["type"], damage["_potency"]["kind"]), (EFFECT_WEAPON_PERCENT_DAMAGE, "weapon"))
        self.assertEqual([e["type"] for e in carriers], [EFFECT_DUMMY, EFFECT_DUMMY])
        self.assertEqual((dagger["school"], self.raw(dagger["id"], "DefenseType")), (SCHOOL_SHADOW, 2))
        self.assertEqual(self.raw(dagger["id"], "SpellClassSet"), 0)
        self.assertEqual(self.raw(dagger["id"], "AttributesEx3") & 0x50000, 0x50000)    # ALWAYS_HIT, no caster procs
        self.assertGreater(dagger["range_yards"], 100)

    def test_the_scripts(self):
        bound = {(int(row["spell_id"]), row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual(bound, {
            (P.SPELL_FORBIDDEN_TECHNIQUE_AURA, "spell_custom_forbidden_technique_enchant"),
            (P.SPELL_FORBIDDEN_TECHNIQUE, "spell_custom_forbidden_technique_shot"),
            (P.SPELL_FORBIDDEN_DANCE, "spell_custom_forbidden_dance"),
            (P.SPELL_DUSK_DAGGER, "spell_custom_enchant_strike_hit"),
            (P.AMBUSH, "spell_custom_forbidden_technique_ambush"),
        })
        script = SCRIPT.read_text()
        for _, name in bound - {(P.SPELL_DUSK_DAGGER, "spell_custom_enchant_strike_hit")}:
            self.assertIn(f"RegisterSpellScript({name});", script)


class HunterBitTest(unittest.TestCase):
    def test_the_bit_is_in_the_shot_masks_only(self):
        self.assertEqual((m.FORBIDDEN_TECHNIQUE, m.FORBIDDEN_TECHNIQUE_MASK), (D2_SHOT, (0, 0, D2_SHOT)))
        composites = {name: value for name, value in vars(m).items() if isinstance(value, tuple) and len(value) == 3}
        self.assertEqual({name for name, value in composites.items() if value[2] & D2_SHOT},
                         {"HUNTER_SHOTS", "RWS_SHOTS", "MORTAL_SHOTS_MASK", "FORBIDDEN_TECHNIQUE_MASK",
                          "PONE_ALL_EXCEPT_BURNING_TAR"})
        self.assertFalse(m.TRAP_ACTIVATION_KEYS[2] & D2_SHOT)
        self.assertIn(f"HUNTER_SHOTS_MASK_2 = {m.HUNTER_SHOTS[2]};", HUNTER_DATA.read_text())

    def test_the_frost_trap_carrier_is_zeroed(self):
        stock = {int(spell_id) for spell_id, row in package_data()["stock_spells"].items()
                 if int(row.get("SpellClassSet") or 0) == 9 and _u32(row.get("SpellClassMask_3")) & D2_SHOT}
        self.assertEqual(stock, {FROST_TRAP})
        row = {int(e["id"]): e for e in source.load_one_spell_file(NPC_CSV)}[FROST_TRAP]
        self.assertEqual((row["raw_overrides"]["SpellClassMask_3"], row["raw_overrides"]["SpellClassSet"]), (0, 9))

    def test_every_reader_is_intended(self):
        found, carriers = set(), set()
        for row in package_data()["rows"]:
            if int(row.get("SpellClassSet") or 0) != 9:
                continue
            if _u32(row.get("SpellClassMask_3")) & D2_SHOT:
                carriers.add(int(row["ID"]))
            found |= {(int(row["ID"]), n) for n in (1, 2, 3) if _effect_mask(row, n)[2] & D2_SHOT}
        self.assertEqual((carriers, found), (set(), INTENDED_READERS))
        for proc in package_data()["package"].spell_procs:
            self.assertFalse(_u32(proc.get("SpellFamilyMask2")) & D2_SHOT, proc["SpellId"])


if __name__ == "__main__":
    unittest.main()
