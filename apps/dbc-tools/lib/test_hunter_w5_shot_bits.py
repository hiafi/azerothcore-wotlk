"""
Classless enchants W5 WP1 (`.agents/plans/classless-fusions/census-w5/CENSUS-W5-D.md` section 1): three hunter backup
bits become the taught shots Arcane Bullet (d0 b29), Burst Shot (d0 b31) and Locust Shot (d1 b2).

Pins, on `_masks.py` and on the BUILT hunter rows (the shared loader of `test_hunter_pet_data.py`):

  (a) the aliases and their values; the three bits are in HUNTER_SHOTS, RWS_SHOTS and MORTAL_SHOTS_MASK and in none
      of Thrill of the Hunt, Hunting Party, Wild Quiver, Lock and Load, Rapid Killing, the Steady Shot d2 b29 readers or
      the Survival composites; d1 b4 stays the spare bit and d2 b10 is not used;
  (b) no stock or declared spell carries a W5 bit any more except the W5 enchant blocks: the stock carriers are exactly
      Tamed Pet Passive 05 / 07 / 08 and their source/spells/npc.csv rows zero that mask (so a Classic hunter sees no
      change: no spell he or his pet has gains a mod from the widened masks);
  (c) every effect mask of a built hunter row that holds a W5 bit belongs to the intended readers (Mortal Shots, Ranged
      Weapon Specialization, Sniper Training, Point of No Escape) or to the retired / non-SpellMod rows census D 1.2
      lists, and no declared spell_proc family mask holds one.
"""

from __future__ import annotations

import importlib.util
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.test_hunter_pet_data import _effect_mask, _u32, package_data  # noqa: E402

MASKS_PY = TOOL_ROOT / "source" / "classes" / "hunter" / "_masks.py"
NPC_CSV = TOOL_ROOT / "source" / "spells" / "npc.csv"
SPELLFAMILY_HUNTER = 9

D0_ARCANE_BULLET, D0_BURST_SHOT, D1_LOCUST_SHOT = 0x20000000, 0x80000000, 0x4
W5_BITS = (D0_ARCANE_BULLET | D0_BURST_SHOT, D1_LOCUST_SHOT, 0)
W5_BLOCKS = range(227210, 227350)          # enchants 58-64, the only spells that may carry the bits
STOCK_CARRIERS = {19589: (0, "SpellClassMask_1"), 20784: (0, "SpellClassMask_1"), 34666: (1, "SpellClassMask_2")}

# (c) readers of the W5 bits allowed in a built hunter row: (id, effect)
INTENDED_READERS = {
    *((i, 1) for i in (19485, 19487, 19488)),     # Mortal Shots (MORTAL_SHOTS_MASK)
    *((i, 1) for i in (19507, 19508, 19509)),     # Ranged Weapon Specialization (RWS_SHOTS)
    *((i, 1) for i in (64418, 64419, 64420)),     # Sniper Training buffs (HUNTER_SHOTS)
    (202058, 1),                                  # Point of No Escape, aura 271 on every bit
}
CENSUS_DEAD_READERS = {
    (19590, 1), (19592, 1),                       # Bestial Discipline: no talent row, not trainable
    *((i, 1) for i in (19621, 19622, 19623, 19624, 19625)),  # Frenzy: no talent row, not trainable
    (34453, 2), (34454, 2),                       # Animal Handler eff2 DUMMY: a DUMMY's mask is unread
    (53511, 1), (53512, 1),                       # Feeding Frenzy PERIODIC_DUMMY (retired pet talent)
    (60096, 1),                                   # Feeding Frenzy buff, aura 79 ignores the mask
}
# Composites that must stay clean (`_masks.py` names)
CLEAN_COMPOSITES = (
    "THRILL_PROC", "HUNTING_PARTY_PROC", "WILD_QUIVER_PROC", "LOCK_AND_LOAD_PROC", "RAPID_KILLING_BUFF",
    "STEADY_AIMED", "AIMED_SHOT_MASK", "CHIMERA_SHOT_MASK", "IMPROVED_STINGS_MASK", "VOLLEY_DAMAGE", "BARRAGE_DAMAGE",
    "STRIKE_HITS", "RELENTLESS_PROC", "KILLER_INSTINCT_PROC", "SV_TNT_DAMAGE", "SV_TNT_DOT", "SV_MASTERY_DOT",
    "DEMOLITIONS_DAMAGE", "DEMOLITIONS_DOT", "TRAP_MASTERY_DOT", "SURVIVAL_INSTINCTS_CRIT", "RESOURCEFULNESS_COST",
    "GLYPH_EXPLOSIVE_SHOT", "BEAST_PET_BUFF_READER", "PET_UTILITY_READER",
)
# spell_proc keys that must not see the new shots (Cobra Strikes, Master Marksman, Piercing Shots read Steady Shot)
CLEAN_PROC_KEYS = (-34497, -53290, -53215, -56342, -53256, -34485, -53234)


def _load_masks():
    spec = importlib.util.spec_from_file_location("hunter_masks_w5", MASKS_PY)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _touches(mask) -> bool:
    return any(int(m) & w for m, w in zip(mask, W5_BITS))


class W5ShotBitMaskTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m = _load_masks()

    def test_the_aliases(self):
        m = self.m
        self.assertEqual((m.ARCANE_BULLET, m.BURST_SHOT, m.LOCUST_SHOT),
                         (D0_ARCANE_BULLET, D0_BURST_SHOT, D1_LOCUST_SHOT))
        self.assertEqual((m.ARCANE_BULLET, m.BURST_SHOT, m.LOCUST_SHOT),
                         (m.TAMED_PET_PASSIVE_05, m.TAMED_PET_PASSIVE_07, m.TAMED_PET_PASSIVE_08))
        self.assertEqual(m.ARCANE_BULLET_MASK, (D0_ARCANE_BULLET, 0, 0))
        self.assertEqual(m.BURST_SHOT_MASK, (D0_BURST_SHOT, 0, 0))
        self.assertEqual(m.LOCUST_SHOT_MASK, (0, D1_LOCUST_SHOT, 0))
        self.assertEqual(m.W5_SHOTS, W5_BITS)

    def test_the_bits_are_in_the_hunter_shot_masks(self):
        for name in ("HUNTER_SHOTS", "RWS_SHOTS", "MORTAL_SHOTS_MASK"):
            mask = getattr(self.m, name)
            for got, want in zip(mask, W5_BITS):
                self.assertEqual(got & want, want, name)

    def test_the_bits_are_in_no_other_composite(self):
        for name in CLEAN_COMPOSITES:
            self.assertFalse(_touches(getattr(self.m, name)), name)
        self.assertFalse(self.m.STEADY_SHOT_MASK[0] & W5_BITS[0] or self.m.STEADY_SHOT_MASK[1] & W5_BITS[1])

    def test_the_spare_bits_stay_spare(self):
        # d1 b4 is the last backup bit; d2 b10 is the Aspect of the Beast pet buff (Improved Aspect of the Beast reads
        # it)
        for name in ("HUNTER_SHOTS", "RWS_SHOTS", "MORTAL_SHOTS_MASK", "W5_SHOTS"):
            mask = getattr(self.m, name)
            self.assertFalse(mask[1] & self.m.TAMED_PET_PASSIVE_10, name)
            self.assertFalse(mask[2] & self.m.BEAST_PET_BUFF, name)
            self.assertFalse(mask[1] & self.m.PET_ABILITY, name)


class W5ShotBitCarrierTest(unittest.TestCase):
    def test_the_npc_csv_carriers_are_zeroed(self):
        rows = {int(e["id"]): e for e in source.load_one_spell_file(NPC_CSV)}
        for spell_id, (_, column) in STOCK_CARRIERS.items():
            overrides = rows[spell_id].get("raw_overrides") or {}
            self.assertEqual(overrides.get(column), 0, spell_id)
            self.assertEqual(overrides.get("SpellClassSet"), SPELLFAMILY_HUNTER, spell_id)

    def test_only_the_carriers_hold_the_bits_in_the_stock_file(self):
        stock = package_data()["stock_spells"]
        carriers = set()
        for spell_id, row in stock.items():
            if int(row.get("SpellClassSet") or 0) != SPELLFAMILY_HUNTER:
                continue
            own = tuple(_u32(row.get(f"SpellClassMask_{n}")) for n in (1, 2, 3))
            if _touches(own):
                carriers.add(int(spell_id))
        self.assertEqual(carriers, set(STOCK_CARRIERS))

    def test_no_built_hunter_row_carries_the_bits(self):
        for row in package_data()["rows"]:
            if int(row.get("SpellClassSet") or 0) != SPELLFAMILY_HUNTER or int(row["ID"]) in W5_BLOCKS:
                continue
            own = tuple(_u32(row.get(f"SpellClassMask_{n}")) for n in (1, 2, 3))
            self.assertFalse(_touches(own), row["ID"])


class W5ShotBitReaderTest(unittest.TestCase):
    def test_every_reader_is_intended_or_dead(self):
        found = set()
        for row in package_data()["rows"]:
            if int(row.get("SpellClassSet") or 0) != SPELLFAMILY_HUNTER:
                continue
            for effect in (1, 2, 3):
                if _touches(_effect_mask(row, effect)):
                    found.add((int(row["ID"]), effect))
        self.assertEqual(found - INTENDED_READERS - CENSUS_DEAD_READERS, set())
        self.assertEqual(INTENDED_READERS - found, set())

    def test_no_declared_proc_row_sees_the_bits(self):
        procs = package_data()["package"].spell_procs
        keys = {int(p["SpellId"]) for p in procs}
        for key in CLEAN_PROC_KEYS:
            self.assertIn(key, keys)
        for proc in procs:
            mask = tuple(_u32(proc.get(f"SpellFamilyMask{n}")) for n in (0, 1, 2))
            self.assertFalse(_touches(mask), proc["SpellId"])


if __name__ == "__main__":
    unittest.main()
