"""
Classless enchants W8, Grove Ranger: the spells `source/world/mystic_enchants_grove_ranger.py` declares and the
definition `lib/mystic_enchants_w8/grove_ranger.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.

Also the two hunter class bits it takes (census-w8/WP5-REPORT.md "Mask audit"): the hidden pet passives that carried
them are zeroed, and every built hunter row that reads one is an intended reader or a retired talent, so a Classic
hunter sees no change.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w8 import grove_ranger as P  # noqa: E402
from lib.test_hunter_pet_data import _effect_mask, _u32, package_data  # noqa: E402
from source.classes.hunter import _masks as m  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_grove_ranger.py"
PLAYER = TOOL_ROOT.parent.parent / "src" / "server" / "game" / "Entities" / "Player"
HEADER = PLAYER / "EnchantGroveRanger.h"
HUNTER_DATA = PLAYER.parent / "Unit" / "Generated" / "HunterData.h"
NPC_CSV = TOOL_ROOT / "source" / "spells" / "npc.csv"
FIRST, LAST = 227840, 227859

D0_STING, D1_BLOOMING = 0x4000000, 0x10
BITS = (D0_STING, D1_BLOOMING, 0)
STOCK_CARRIERS = {19580: "SpellClassMask_1", 34675: "SpellClassMask_2"}
# The built hunter rows that read Blooming Shot's bit: (id, effect)
INTENDED_READERS = {
    *((i, 1) for i in (19485, 19487, 19488)),     # Mortal Shots
    *((i, 1) for i in (19507, 19508, 19509)),     # Ranged Weapon Specialization
    *((i, 1) for i in (64418, 64419, 64420)),     # Sniper Training buffs
    (202058, 1),                                  # Point of No Escape, aura 271 on every bit (Medicinal Sting too)
}
# No talent row, not trainable, no Hero ability
DEAD_READERS = {
    *((i, 1) for i in (19609, 19610, 19612)),     # Thick Hide
    *((i, n) for i in (34469, 34470) for n in (1, 2)),  # Serpent's Swiftness
    *((i, 1) for i in (53397, 53398, 53412)),     # Invigoration
    *((i, 1) for i in (75446, 75447, 75593)),     # Ferocious Inspiration: the aura ignores the mask
}


def _touches(mask) -> bool:
    return any(int(got) & bit for got, bit in zip(mask, BITS))


class GroveRangerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (82, FIRST, 79295))
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 8)))
        header = HEADER.read_text()
        for name in ("SPELL_GROVE_RANGER_AURA", "SPELL_RANGED_POWER", "SPELL_HEALING_POWER",
                     "SPELL_BLOOMING_SHOT", "SPELL_BLOOMING_SHOT_HEAL", "SPELL_MEDICINAL_STING",
                     "SPELL_MEDICINAL_STING_HEAL", "SPELL_GROVE_MEDICINE"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        heals = [[P.HEALING_TOUCH, P.REGROWTH]]
        self.assertEqual([[[need.value for need in group] for group in clause.requires] for clause in enchant.clauses],
                         [heals, [[222203]], heals, heals])
        self.assertEqual([clause.aura for clause in enchant.clauses],
                         [P.SPELL_RANGED_POWER, P.SPELL_HEALING_POWER, 0, 0])
        self.assertIn("needs Healing Touch or Regrowth", enchant.clauses[1].text)     # its script asks for it

    def test_the_numbers_of_the_header(self):
        header = HEADER.read_text()
        self.assertIn(f"BLOOMING_BONUS_AFTER_MS = {P.BLOOMING_BONUS_AFTER_S * 1000};", header)
        self.assertIn(f"STING_ALLIES = {P.STING_ALLIES};", header)
        self.assertIn(f"GROVE_MEDICINE_SECONDS = {P.GROVE_MEDICINE_DURATION_MS // 1000};", header)
        self.assertIn(f"RANGE_NEAR_TARGET = {P.STING_RANGE_YARDS}.0f;", (PLAYER / "EnchantAllyHeal.h").read_text())

    def test_the_auras(self):
        aura = self.spells[FIRST]
        self.assertEqual([aura[f"effect{i}"]["base_points"] + 1 for i in (1, 2, 3)],
                         [P.STING_HEAL_PCT, P.GROVE_MEDICINE_PCT, P.BLOOMING_BONUS_PCT])
        for spell_id, kind, amount in ((P.SPELL_RANGED_POWER, 212, 10), (P.SPELL_HEALING_POWER, 175, 50)):
            effect = self.spells[spell_id]["effect1"]
            self.assertEqual((effect["apply_aura"], effect["misc_value"], effect["base_points"] + 1),
                             (kind, 1, amount))     # of Agility
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["SpellFamilyName"], row["SpellFamilyMask0"], row["SpellFamilyMask1"],
                          row["SpellFamilyMask2"]), (FIRST, 9, D0_STING, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["Chance"]),
                         (0x40000, 1, 2, 100))

    def test_the_scripts(self):
        self.assertEqual({(r["spell_id"], r["ScriptName"]) for r in self.reg.spell_script_names},
                         {(FIRST, "spell_custom_grove_ranger"),
                          (P.SPELL_RANGED_POWER, "spell_custom_grove_ranger_power"),
                          (P.SPELL_HEALING_POWER, "spell_custom_grove_ranger_healing"),
                          (P.SPELL_BLOOMING_SHOT, "spell_custom_blooming_shot"),
                          (P.SPELL_BLOOMING_SHOT_HEAL, "spell_custom_blooming_shot_heal"),
                          (P.SPELL_MEDICINAL_STING, "spell_custom_medicinal_sting"),
                          (P.SPELL_GROVE_MEDICINE, "spell_custom_enchant_ally_hot")})

    def test_both_shots_are_instant_ranged_and_leave_auto_shot_alone(self):
        for spell_id in (P.SPELL_BLOOMING_SHOT, P.SPELL_MEDICINAL_STING):
            self.assertTrue(self.raw(spell_id, "AttributesEx2") & 0x20000, spell_id)
            self.assertEqual((self.raw(spell_id, "CastingTimeIndex"), self.raw(spell_id, "InterruptFlags")), (18, 0))
            self.assertEqual((self.raw(spell_id, "EquippedItemClass"), self.raw(spell_id, "EquippedItemSubclass")),
                             (2, 262156))
            self.assertEqual((self.raw(spell_id, "DefenseType"), self.raw(spell_id, "SpellClassSet")), (3, 9))
            self.assertEqual(self.spells[spell_id]["range_yards"], P.SHOT_RANGE_YARDS)
        self.assertEqual({(a.spell, a.original, a.taught, a.class_id) for a in P.ADDED_SPELLS},
                         {(P.SPELL_BLOOMING_SHOT, 0, True, 3), (P.SPELL_MEDICINAL_STING, 0, True, 3)})

    def test_blooming_shot(self):
        shot, heal = self.spells[P.SPELL_BLOOMING_SHOT], self.spells[P.SPELL_BLOOMING_SHOT_HEAL]
        self.assertEqual((shot["cooldown_ms"], self.raw(shot["id"], "Targets")), (10000, 64))
        self.assertEqual([shot["effect1"][c] for c in ("implicit_target_a", "implicit_target_b", "radius_yards")],
                         [87, 16, 8])
        self.assertEqual([heal["effect1"][c] for c in ("implicit_target_a", "implicit_target_b", "radius_yards")],
                         [87, 31, 8])
        self.assertEqual((shot["effect2"]["type"], heal["effect2"]["type"]), (3, 3))     # the spot, the bonus
        self.assertEqual((self.raw(heal["id"], "DefenseType"), self.raw(heal["id"], "SpellClassSet")), (1, 0))

    def test_medicinal_sting_is_no_serpent_sting(self):
        sting = self.spells[P.SPELL_MEDICINAL_STING]
        self.assertEqual(self.raw(sting["id"], "AttributesEx5"), 0x20)      # one enemy at a time
        self.assertEqual((sting["duration_ms"], sting["effect1"]["amplitude"]), (15000, 3000))
        self.assertNotEqual(sting["dispel"], 4)     # a family 9 poison is SPELL_SPECIFIC_STING
        own = tuple(self.raw(sting["id"], f"SpellClassMask_{n}") for n in (1, 2, 3))
        self.assertEqual(own, m.MEDICINAL_STING_MASK)
        self.assertFalse(own[0] & m.SERPENT_STING)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)


class HunterBitsTest(unittest.TestCase):
    def test_the_aliases(self):
        self.assertEqual((m.MEDICINAL_STING, m.BLOOMING_SHOT), (D0_STING, D1_BLOOMING))
        self.assertEqual((m.MEDICINAL_STING_MASK, m.BLOOMING_SHOT_MASK), ((D0_STING, 0, 0), (0, D1_BLOOMING, 0)))

    def test_blooming_shot_is_a_hunter_shot_and_medicinal_sting_is_in_no_composite(self):
        with_shot = {"HUNTER_SHOTS", "RWS_SHOTS", "MORTAL_SHOTS_MASK", "BLOOMING_SHOT_MASK",
                     "PONE_ALL_EXCEPT_BURNING_TAR"}
        with_sting = {"MEDICINAL_STING_MASK", "PONE_ALL_EXCEPT_BURNING_TAR"}
        composites = {name: value for name, value in vars(m).items() if isinstance(value, tuple) and len(value) == 3}
        self.assertEqual({name for name, value in composites.items() if value[1] & D1_BLOOMING}, with_shot)
        self.assertEqual({name for name, value in composites.items() if value[0] & D0_STING}, with_sting)
        self.assertIn(f"HUNTER_SHOTS_MASK_1 = {m.HUNTER_SHOTS[1]};", HUNTER_DATA.read_text())

    def test_the_stock_carriers_are_zeroed(self):
        stock = {int(spell_id) for spell_id, row in package_data()["stock_spells"].items()
                 if int(row.get("SpellClassSet") or 0) == 9
                 and _touches(tuple(_u32(row.get(f"SpellClassMask_{n}")) for n in (1, 2, 3)))}
        self.assertEqual(stock, set(STOCK_CARRIERS))
        rows = {int(e["id"]): e for e in source.load_one_spell_file(NPC_CSV)}
        for spell_id, column in STOCK_CARRIERS.items():
            self.assertEqual(rows[spell_id]["raw_overrides"].get(column), 0, spell_id)

    def test_every_reader_is_intended_or_dead(self):
        found, carriers = set(), set()
        for row in package_data()["rows"]:
            if int(row.get("SpellClassSet") or 0) != 9:
                continue
            if _touches(tuple(_u32(row.get(f"SpellClassMask_{n}")) for n in (1, 2, 3))):
                carriers.add(int(row["ID"]))
            found |= {(int(row["ID"]), n) for n in (1, 2, 3) if _touches(_effect_mask(row, n))}
        self.assertEqual(carriers, set())
        self.assertEqual(found - INTENDED_READERS - DEAD_READERS, set())
        self.assertEqual(INTENDED_READERS - found, set())

    def test_no_declared_hunter_proc_row_sees_the_bits(self):
        for proc in package_data()["package"].spell_procs:
            self.assertFalse(_touches(tuple(_u32(proc.get(f"SpellFamilyMask{n}")) for n in (0, 1, 2))),
                             proc["SpellId"])


if __name__ == "__main__":
    unittest.main()
