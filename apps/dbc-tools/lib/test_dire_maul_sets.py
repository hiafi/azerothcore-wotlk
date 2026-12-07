"""
The Dire Maul jewelry sets (source/items/dire_maul_sets.py; the scripts in modules/mod-dungeon-bosses
src/DungeonSets/dire_maul_set_bonuses.cpp and DireMaulSetLogic.h; the gear HANDOFF section 4.2).

Checks, on the sets file alone (always):
  - the four sets: ItemSet 1014-1017 (inside ids.yaml's `item_set` block), the hub's names, exactly the two pieces
    each, one bonus at 2 pieces;
  - the bonus spells: exactly the ten ids, all in the SETS slice 217070-217089 and mirrored by DireMaulSetLogic.h;
    every scripted_by() name registered in the C++ and every registered name bound; the spell_proc rows (flags,
    phase, hit mask, chance, internal cooldown: the health lines 100%, the chance bonuses their chance, which the
    engine multiplies by Proc Chance); every spell has a range row; payouts suppress caster procs; the lockout is a
    debuff kept through death; the numbers in the "Set bonus numbers" block equal the spell data and the C++
    constants (one obvious place for a different G4 ruling); the strikes on attack power potency, the ranged one on
    DefenseType RANGED; the haste in the exclusive spell haste aura (65).

Checks on the pieces (once the LIST files and FX-1's effects file load with the whole source/items package; skipped
with the reason otherwise):
  - each set piece is declared once, as its stock entry (`base=`), with `itemset=` its set on every tier (no tier
    override changes it); the five set rings `unique_equip=True` (G3 A), the three necks not forced either way.

The rows the sets expand to (every built tier carries the set, the ItemSet row lists the first tiers) are checked by
generate.py --check (lib/item_sets.py) against the live item rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_sets.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl.sets import PIECE_SLOTS, ItemSetDecl  # noqa: E402

SOURCE = TOOL_ROOT / "source" / "items" / "dire_maul_sets.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DungeonSets"
HEADER = MODULE_DIR / "DireMaulSetLogic.h"
SCRIPT = MODULE_DIR / "dire_maul_set_bonuses.cpp"
SLICE = range(217070, 217090)

RING, NECK = 11, 2
# The hub's Jewelry sets table: ItemSet id, name, pieces ((key, stock entry, InventoryType)), bonus spell.
SETS = {
    1014: ("Eye of the Demon", (("dmaul_ring_of_demonic_potency", 18315, RING),
                                ("dmaul_evil_eye_pendant", 18381, NECK)), 217070),
    1015: ("Emerald Tempest", (("dmaul_tempest_talisman", 18317, NECK),
                               ("dmaul_emerald_flame_ring", 18395, RING)), 217075),
    1016: ("Elder Magus's Guile", (("dmaul_ring_of_demonic_guile", 18314, RING),
                                   ("dmaul_elder_magus_pendant", 18397, NECK)), 217080),
    1017: ("Vigor of the Ogre King", (("dmaul_band_of_vigor", 18302, RING),
                                      ("dmaul_band_of_the_ogre_king", 18522, RING)), 217085),
}
SPELLS = {
    217070: "spell_dmaul_set_eye_of_the_demon", 217071: "spell_dmaul_set_eye_of_the_demon_shield", 217072: None,
    217075: "spell_dmaul_set_emerald_tempest", 217076: None,
    217080: "spell_dmaul_set_elder_magus_guile", 217081: None,
    217085: "spell_dmaul_set_vigor_of_the_ogre_king", 217086: None, 217087: None,
}
HEADER_NAMES = {
    "SPELL_EYE_OF_THE_DEMON": 217070, "SPELL_EYE_OF_THE_DEMON_SHIELD": 217071, "SPELL_CLOSED_EYE": 217072,
    "SPELL_EMERALD_TEMPEST": 217075, "SPELL_EMERALD_TEMPEST_MANA": 217076,
    "SPELL_ELDER_MAGUS_GUILE": 217080, "SPELL_ELDER_MAGUS_GUILE_HASTE": 217081,
    "SPELL_VIGOR_OF_THE_OGRE_KING": 217085, "SPELL_VIGOR_STRIKE": 217086, "SPELL_VIGOR_STRIKE_RANGED": 217087,
}

APPLY_AURA, SCHOOL_DAMAGE, ENERGIZE_PCT = 6, 2, 137
AURA_DUMMY, AURA_CASTING_SPEED_NOT_STACK, AURA_SCHOOL_ABSORB = 4, 65, 69
ATTR0_PASSIVE, ATTR0_NO_ACTIVE_DEFENSE, ATTR0_AURA_IS_DEBUFF = 0x40, 0x00200000, 0x04000000
ATTR3_SUPPRESS_CASTER_PROCS, ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00010000, 0x00100000
TAKEN_DAMAGE = 0x00100000
HEALS_DONE = 0x00004000 | 0x00000400 | 0x00040000
SPELLS_DONE = 0x00004000 | 0x00010000 | 0x00000400 | 0x00001000
WEAPON_HITS_DONE = 0x4 | 0x10 | 0x40 | 0x100
TYPE_DAMAGE, TYPE_HEAL, PHASE_HIT, HIT_NORMAL, HIT_CRIT = 0x1, 0x2, 0x2, 0x1, 0x2


def _load_sets_file():
    return registry.load_class_file(SOURCE, ids_cfg=id_blocks.IDS)


def _header_int(text: str, name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)", text) or re.search(rf"\b{name}\{{\s*(\d+)", text)
    if match is None:
        raise AssertionError(f"{name} not found in {HEADER.name}")
    return int(match.group(1))


@unittest.skipUnless(SOURCE.is_file(), "source/items/dire_maul_sets.py is missing")
class DireMaulSetsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load_sets_file()
        cls.reg = reg
        cls.sets = {d["_decl"].set_id: d["_decl"] for d in reg.item_set_declarations
                    if isinstance(d["_decl"], ItemSetDecl)}
        cls.spells = {int(e["id"]): e for e in reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in reg.spell_procs}
        cls.scripts = {int(r["spell_id"]): r["ScriptName"] for r in reg.spell_script_names}
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.numbers = cls._numbers()

    @staticmethod
    def _numbers() -> dict:
        """The "Set bonus numbers" block: every UPPER_CASE int or float constant before the first spell."""
        text = SOURCE.read_text(encoding="utf-8")
        block = text.split("# Set bonus numbers", 1)[1].split("# ====", 1)[0]
        return {m.group(1): float(m.group(2)) for m in re.finditer(r"^([A-Z_]+) = ([0-9.]+)", block, re.M)}

    def spell(self, spell_id: int) -> dict:
        return self.spells[spell_id]

    def raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    # --- the sets ----------------------------------------------------------------------------------------------------

    def test_sets(self):
        self.assertEqual(set(self.sets), set(SETS))
        block = id_blocks.IDS["item_set"]
        for set_id, (name, pieces, bonus) in SETS.items():
            decl = self.sets[set_id]
            self.assertTrue(block["start"] <= set_id <= block["end"], set_id)
            self.assertEqual(decl.name, name)
            self.assertEqual(decl.items, tuple(key for key, _, _ in pieces))
            self.assertEqual(decl.bonuses, ((2, bonus),))  # one bonus, at 2 pieces
            for _key, _entry, inventory_type in pieces:
                self.assertIn(inventory_type, PIECE_SLOTS)  # the DSL edit: a ring is a piece slot

    # --- the spells --------------------------------------------------------------------------------------------------

    def test_ids_in_the_slice_and_mirrored(self):
        self.assertEqual(set(self.spells), set(SPELLS))
        self.assertTrue(all(i in SLICE for i in self.spells))
        for name, spell_id in HEADER_NAMES.items():
            self.assertEqual(_header_int(self.header, name), spell_id, name)
        self.assertEqual(_header_int(self.header, "kSpellsDireMaulSet"), SLICE.start)
        self.assertIn(f"{SLICE.stop - 1} }}", self.header)

    def test_scripts_bound_and_registered(self):
        expected = {i: n for i, n in SPELLS.items() if n}
        self.assertEqual(self.scripts, expected)
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.script))
        self.assertEqual(registered, set(expected.values()))
        for name in expected.values():
            self.assertIn(f"class {name} : public AuraScript", self.script)

    def test_every_spell_has_a_range(self):
        for spell_id, entry in self.spells.items():
            self.assertIsNotNone(entry["range_yards"], spell_id)

    def test_bonuses_are_passive_dummies(self):
        for _name, _pieces, bonus in SETS.values():
            entry = self.spell(bonus)
            self.assertTrue(entry["attributes"] & ATTR0_PASSIVE, bonus)
            self.assertEqual((entry["effect1"]["type"], entry["effect1"]["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
            self.assertEqual(entry["duration_ms"], -1)
            self.assertIn(bonus, self.procs, bonus)  # explicit proc data on every proc aura

    def test_payouts_suppress_caster_procs(self):
        for spell_id in (217071, 217072, 217076, 217081, 217086, 217087):
            self.assertTrue(self.raw(spell_id)["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS, spell_id)

    def test_proc_rows(self):
        n = self.numbers
        rows = {i: (r["ProcFlags"], r["SpellTypeMask"], r["SpellPhaseMask"], r["HitMask"], r["Chance"], r["Cooldown"])
                for i, r in self.procs.items()}
        self.assertEqual(rows, {
            217070: (TAKEN_DAMAGE, 0, 0, 0, 100.0, 0),
            217075: (HEALS_DONE, TYPE_HEAL, PHASE_HIT, 0, 100.0, int(n["TEMPEST_COOLDOWN_S"]) * 1000),
            217080: (SPELLS_DONE, TYPE_DAMAGE | TYPE_HEAL, PHASE_HIT, HIT_CRIT, n["GUILE_CHANCE_PCT"], 0),
            217085: (WEAPON_HITS_DONE, TYPE_DAMAGE, PHASE_HIT, HIT_NORMAL | HIT_CRIT, n["VIGOR_CHANCE_PCT"],
                     int(n["VIGOR_COOLDOWN_S"]) * 1000),
        })
        # The bonus spells' own DBC proc fields agree with their rows (the engine reads the row).
        for spell_id, row in self.procs.items():
            self.assertEqual(self.raw(spell_id)["ProcTypeMask"], row["ProcFlags"], spell_id)

    # --- the numbers: one block, the spell data and the C++ agree ----------------------------------------------------

    def test_numbers_block_is_complete(self):
        self.assertEqual(set(self.numbers), {
            "EYE_HEALTH_LINE_PCT", "EYE_SHIELD_HEALTH_PCT", "EYE_SHIELD_DURATION_S", "EYE_LOCKOUT_S",
            "TEMPEST_HEALTH_LINE_PCT", "TEMPEST_MANA_PCT", "TEMPEST_COOLDOWN_S",
            "GUILE_CHANCE_PCT", "GUILE_HASTE_PCT", "GUILE_DURATION_S",
            "VIGOR_CHANCE_PCT", "VIGOR_COOLDOWN_S", "VIGOR_AP_POTENCY",
        })

    def test_numbers_match_the_cpp(self):
        n = self.numbers
        self.assertEqual(_header_int(self.header, "kEyeHealthLinePct"), n["EYE_HEALTH_LINE_PCT"])
        self.assertEqual(_header_int(self.header, "kEyeShieldHealthPct"), n["EYE_SHIELD_HEALTH_PCT"])
        self.assertEqual(_header_int(self.header, "kTempestHealthLinePct"), n["TEMPEST_HEALTH_LINE_PCT"])

    def test_eye_of_the_demon(self):
        n = self.numbers
        shield, lockout = self.spell(217071), self.spell(217072)
        self.assertEqual((shield["effect1"]["apply_aura"], shield["effect1"]["misc_value"]), (AURA_SCHOOL_ABSORB, 127))
        self.assertIn("_potency_excluded", shield["effect1"])  # a percent of maximum health, set by the script
        self.assertEqual(shield["duration_ms"], n["EYE_SHIELD_DURATION_S"] * 1000)
        self.assertEqual(lockout["duration_ms"], n["EYE_LOCKOUT_S"] * 1000)
        self.assertTrue(lockout["attributes"] & ATTR0_AURA_IS_DEBUFF)  # visible, cannot be clicked off
        self.assertFalse(lockout["attributes"] & ATTR0_PASSIVE)
        self.assertTrue(self.raw(217072)["AttributesEx3"] & ATTR3_ALLOW_AURA_WHILE_DEAD)
        self.assertEqual(lockout["dispel"], 0)
        text = self.raw(217070)["Description_Lang_enUS"]
        self.assertIn(f"below {int(n['EYE_HEALTH_LINE_PCT'])}% health", text)
        self.assertIn(f"{int(n['EYE_SHIELD_HEALTH_PCT'])}% of your maximum health", text)
        self.assertIn("$217071d", text)
        self.assertIn("$217072d", text)

    def test_emerald_tempest(self):
        n = self.numbers
        mana = self.spell(217076)["effect1"]
        self.assertEqual((mana["type"], mana["misc_value"], mana["base_points"] + mana["die_sides"]),
                         (ENERGIZE_PCT, 0, n["TEMPEST_MANA_PCT"]))
        text = self.raw(217075)["Description_Lang_enUS"]
        self.assertIn(f"below {int(n['TEMPEST_HEALTH_LINE_PCT'])}% health", text)
        self.assertIn("$217076s1%", text)
        self.assertIn(f"once every {int(n['TEMPEST_COOLDOWN_S'])} sec", text)

    def test_elder_magus_guile(self):
        n = self.numbers
        buff = self.spell(217081)
        effect = buff["effect1"]
        self.assertEqual((effect["apply_aura"], effect["base_points"] + effect["die_sides"]),
                         (AURA_CASTING_SPEED_NOT_STACK, n["GUILE_HASTE_PCT"]))
        self.assertEqual(buff["duration_ms"], n["GUILE_DURATION_S"] * 1000)
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)  # a visible buff
        self.assertIn("$217081s1%", self.raw(217080)["Description_Lang_enUS"])

    def test_vigor_of_the_ogre_king(self):
        n = self.numbers
        for spell_id, defense in ((217086, 1), (217087, 3)):
            entry = self.spell(spell_id)
            effect = entry["effect1"]
            self.assertEqual(effect["type"], SCHOOL_DAMAGE, spell_id)
            potency = effect["_potency"]
            self.assertEqual((potency["total_potency"], potency["sp_coefficient"]), (n["VIGOR_AP_POTENCY"], 0.0),
                             spell_id)
            self.assertGreater(potency["ap_coefficient"], 0.0, spell_id)  # attack power potency (ruling 123)
            self.assertEqual(potency["t_seconds"], 1.5, spell_id)  # an off-GCD proc payout
            self.assertEqual(entry["school"], 1, spell_id)  # Physical: armor applies
            self.assertTrue(entry["attributes"] & ATTR0_NO_ACTIVE_DEFENSE, spell_id)
            self.assertEqual(self.raw(spell_id)["DefenseType"], defense, spell_id)
            self.assertEqual(self.raw(spell_id)["EquippedItemClass"], -1, spell_id)
        self.assertIn(f"once every {int(n['VIGOR_COOLDOWN_S'])} sec", self.raw(217085)["Description_Lang_enUS"])

    # --- the pieces (once the whole source/items package loads) -----------------------------------------------------

    def test_pieces(self):
        try:
            from lib.test_hard_mode_item_effects import _load_items_registry

            reg = _load_items_registry()
        except Exception as exc:  # a LIST or the FX-1 file not written yet: the declarations above still checked
            self.skipTest(f"source/items does not load as a whole yet ({type(exc).__name__}: {exc})")
        decls = {e["id"]: e["_decl"] for e in reg.item_declarations}
        for set_id, (_name, pieces, _bonus) in SETS.items():
            for key, entry, inventory_type in pieces:
                with self.subTest(key=key):
                    self.assertIn(key, decls)
                    decl = decls[key]
                    self.assertEqual(decl.base, entry)
                    self.assertEqual(dict(decl.columns).get("itemset"), set_id)
                    for tier in decl.ladder.tiers:
                        self.assertNotIn("itemset", decl.override_columns(tier.name), tier.name)
                    if inventory_type == RING:
                        self.assertIs(decl.unique_equip, True)  # G3 A: one ring worn twice never completes a set
        # Each piece in one set only, and the whole package's sets include these four once.
        sets = [e["_decl"] for e in reg.item_set_declarations if isinstance(e["_decl"], ItemSetDecl)]
        self.assertEqual(sorted(d.set_id for d in sets if d.set_id in SETS), sorted(SETS))


if __name__ == "__main__":
    unittest.main()
