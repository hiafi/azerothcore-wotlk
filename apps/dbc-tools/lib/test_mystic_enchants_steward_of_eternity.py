"""
Classless enchants W10, Steward of Eternity: the spells `source/world/mystic_enchants_steward_of_eternity.py` declares
and the definition `lib/mystic_enchants_w10/steward_of_eternity.py`. The rules every enchant keeps are
`lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w10 import steward_of_eternity as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_steward_of_eternity.py"
PRIEST = TOOL_ROOT / "source" / "classes" / "priest"
FIRST, LAST = 228240, 228259
REPO_ROOT = TOOL_ROOT.parent.parent
GAME = REPO_ROOT / "src" / "server" / "game" / "Entities"
HEADER = GAME / "Player" / "EnchantStewardOfEternity.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_steward_of_eternity.cpp"
SPELL_SCRIPTS = REPO_ROOT / "src" / "server" / "scripts" / "Spells"
AURA_DUMMY, AURA_REGEN_PERCENT, AURA_CASTING_SPEED, AURA_PERIODIC_DUMMY = 4, 110, 65, 226
POWER_ENERGY = 3


def _amount(spell: dict, effect: int) -> int:
    row = spell[f"effect{effect}"]
    return row["base_points"] + row["die_sides"]


def _potency(spell: dict) -> float:
    return spell["effect1"]["_potency"]["total_potency"]


class AnyTrainer:
    """Lets the priest package load without the trainer tables: only its spell rows are read here."""
    existing_trainer_spells: dict = {}

    def trainer_problems(self, trainer_id: int) -> list[str]:
        return []


class StewardOfEternityTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.stock = {s["id"]: s for s in registry.load_class_package(
            PRIEST, ids_cfg=IDS, trainer_index=AnyTrainer(), existing_group_ids=set()).spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (96, FIRST, 79309))
        self.assertEqual(P.SPELL_STEWARD_OF_ETERNITY_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_texts(self):
        (enchant,) = P.ENCHANTS
        for clause in enchant.clauses:
            self.assertNotIn("placeholder", clause.text)
            self.assertNotIn("Requires", clause.text)
        for spell in self.spells.values():
            raw = spell["raw_overrides"]
            self.assertLessEqual(len(raw.get("AuraDescription_Lang_enUS") or ""), 550)
            self.assertNotIn("placeholder", raw["Description_Lang_enUS"])

    def test_the_tooltips_tell_the_energy_rules(self):
        for spell_id, energy in ((P.SPELL_ALIGN, 10), (P.SPELL_TIME_BIND, 30), (P.SPELL_SYNCHRONIZE, 70)):
            text = self.spells[spell_id]["raw_overrides"]["Description_Lang_enUS"]
            self.assertIn(f"Drains {energy} energy, or what is left if you have less", text)
        heals, eternity = P.ENCHANTS[0].clauses
        self.assertIn("10, 30 and 70 energy, or what is left if you have less", heals.text)
        self.assertIn("from 6 stacks your energy drains by itself", eternity.text)
        distortion = self.spells[P.SPELL_TEMPORAL_DISTORTION]["raw_overrides"]["AuraDescription_Lang_enUS"]
        self.assertIn("from 6 your energy drains by itself", distortion)

    def test_the_tooltips_tell_who_shares(self):
        share = "More than 5 allies share the total."
        self.assertIn(share, self.spells[P.SPELL_SYNCHRONIZE]["raw_overrides"]["Description_Lang_enUS"])
        self.assertIn(share, self.spells[P.SPELL_ETERNITY]["raw_overrides"]["AuraDescription_Lang_enUS"])
        self.assertIn(share, P.ETERNITY_TEXT)

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual([c.requires for c in enchant.clauses], [T.all_of(52795)] * 2)
        self.assertEqual([(a.spell, a.original) for a in P.ADDED_SPELLS],
                         [(228241, 2061), (228243, 139), (228246, 5143)])

    def test_the_header_has_the_same_values(self):
        header = HEADER.read_text()
        spells = {k: int(v) for k, v in re.findall(r"(SPELL_\w+)\s*= (\d+),", header)}
        for name, value in spells.items():
            if FIRST <= value <= LAST:
                self.assertEqual(getattr(P, name), value, name)
        self.assertEqual({v for v in spells.values() if FIRST <= v <= LAST}, set(self.spells))
        self.assertEqual(spells["SPELL_BORROWED_TIME_TALENT"], P.BORROWED_TIME)
        self.assertEqual(spells["SPELL_MISSILE_BARRAGE_BUFF"], P.MISSILE_BARRAGE_BUFF)
        constants = {k: float(v) for k, v in re.findall(r"constexpr \w+ (\w+)\s*= (-?[\d.]+?)f?;", header)}
        self.assertEqual(constants, {
            "ENERGY_ALIGN": P.ALIGN_ENERGY, "ENERGY_TIME_BIND": P.TIME_BIND_ENERGY,
            "ENERGY_SYNCHRONIZE": P.SYNC_ENERGY, "TIME_BIND_STORE_PCT": P.TIME_BIND_STORE_PCT,
            "SYNCHRONIZE_RANGE": P.SYNC_RANGE_YARDS, "SYNCHRONIZE_FULL": P.SYNC_FULL_ALLIES,
            "DISTORTION_REGEN_PCT": P.DISTORTION_REGEN_PCT, "ETERNITY_BASE_MS": P.ETERNITY_BASE_MS,
            "ETERNITY_MS_PER_STACK": P.ETERNITY_MS_PER_STACK, "ETERNITY_PCT_PER_STACK": P.ETERNITY_PCT_PER_STACK,
            "ETERNITY_RANGE": P.ETERNITY_RANGE_YARDS, "ETERNITY_MANA_PCT": P.ETERNITY_MANA_PCT})
        clauses = {k: int(v) for k, v in re.findall(r"(CLAUSE_\w+)\s*= (\d+),", header)}
        self.assertEqual(clauses, {"CLAUSE_HEALS": P.CLAUSE_HEALS, "CLAUSE_ETERNITY": P.CLAUSE_ETERNITY})

    def test_align_is_a_slower_flash_heal(self):
        align, flash = self.spells[P.SPELL_ALIGN], self.stock[P.FLASH_HEAL]
        self.assertEqual((align["cast_time_ms"], flash["cast_time_ms"]), (1800, 1500))
        for key in ("mana_cost_pct", "range_yards", "attributes"):
            self.assertEqual(align[key], flash[key], key)
        self.assertEqual(_potency(align), _potency(flash))
        for key in ("SpellClassSet", "SpellClassMask_1", "SpellLevel", "DefenseType", "PreventionType",
                    "InterruptFlags", "ShapeshiftMask", "ShapeshiftExclude", "StartRecoveryCategory",
                    "StartRecoveryTime"):
            self.assertEqual(align["raw_overrides"][key], flash["raw_overrides"][key], key)

    def test_time_bind_is_a_renew(self):
        bind, renew = self.spells[P.SPELL_TIME_BIND], self.stock[P.RENEW]
        for key in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_3"):
            self.assertEqual(bind["raw_overrides"][key], renew["raw_overrides"][key], key)
        self.assertEqual((bind["mana_cost_pct"], bind["cooldown_ms"]), (13, 6000))
        self.assertEqual(_potency(bind), 45.0)
        # Glyph of Renew cuts 3 sec from Renew's bits: the bond and its payout must not have them.
        for spell_id in (P.SPELL_TIME_BOUND, P.SPELL_TIME_BIND_HOT):
            self.assertFalse(self.spells[spell_id]["raw_overrides"].get("SpellClassSet"))
            self.assertEqual(self.spells[spell_id]["duration_ms"], 6000)

    def test_one_bond_and_marks_on_allies(self):
        self.assertTrue(self.spells[P.SPELL_TIME_BOUND]["raw_overrides"]["AttributesEx5"] & 0x20)
        self.assertEqual(self.spells[P.SPELL_TIME_BOUND]["effect1"]["base_points"], 0)     # the store starts empty
        for spell_id in (P.SPELL_ALIGNED, P.SPELL_TIME_BOUND, P.SPELL_TIME_BIND_HOT):
            self.assertIn((spell_id, kit.ALLY_MARK_SCRIPT), self.scripts)

    def test_synchronize(self):
        sync = self.spells[P.SPELL_SYNCHRONIZE]
        raw = sync["raw_overrides"]
        self.assertEqual((sync["duration_ms"], sync["effect1"]["amplitude"], sync["mana_cost_pct"]), (4000, 1000, 18))
        self.assertEqual(sync["effect1"]["apply_aura"], AURA_PERIODIC_DUMMY)
        self.assertEqual((raw["SpellClassSet"], raw["SpellClassMask_1"]), (3, 0x800))
        self.assertEqual(raw["CasterAuraSpell"], P.SPELL_SYNCHRONIZE_CHARGES)
        self.assertEqual(self.spells[P.SPELL_SYNCHRONIZE_CHARGES]["raw_overrides"]["CumulativeAura"], 2)
        self.assertEqual(self.spells[P.SPELL_SYNCHRONIZE_RECHARGE]["duration_ms"], 6000)

    def test_the_shared_heals_do_not_look_like_a_cast(self):
        for spell_id in (P.SPELL_SYNCHRONIZE_HEAL, P.SPELL_ETERNITY_WAVE):
            heal = self.spells[spell_id]
            self.assertEqual(_potency(heal), 40.0)
            self.assertTrue(heal["raw_overrides"]["AttributesEx3"] & 0x200)
            self.assertIn((spell_id, "spell_custom_steward_heal"), self.scripts)
        script = SCRIPT.read_text()
        for buff in P.BORROWED_TIME_BUFFS:
            self.assertIn((buff, "spell_custom_steward_borrowed_time"), self.scripts)
        self.assertIn("SPELL_SYNCHRONIZE_HEAL &&", script)
        self.assertNotIn("SPELL_ETERNITY_WAVE) &&", script)

    def test_distortion_and_eternity(self):
        distortion, eternity = self.spells[P.SPELL_TEMPORAL_DISTORTION], self.spells[P.SPELL_ETERNITY]
        self.assertEqual((distortion["effect1"]["apply_aura"], _amount(distortion, 1),
                          distortion["effect1"]["misc_value"]), (AURA_REGEN_PERCENT, -20, POWER_ENERGY))
        self.assertEqual((distortion["raw_overrides"]["CumulativeAura"], distortion["duration_ms"]), (20, 30000))
        self.assertEqual((eternity["duration_ms"], eternity["effect1"]["amplitude"]), (2000, 1500))
        self.assertEqual((eternity["effect2"]["apply_aura"], _amount(eternity, 2)), (AURA_REGEN_PERCENT, 250))
        self.assertEqual((eternity["effect3"]["apply_aura"], _amount(eternity, 3)), (AURA_CASTING_SPEED, 20))

    def test_the_scripts(self):
        script = SCRIPT.read_text()
        for spell_id, name in self.scripts:
            if "steward" in name:
                self.assertIn(name, script)
        for spell_id, original in ((P.SPELL_ALIGN, "spell_pri_surge_of_light_consume"),
                                   (P.SPELL_ALIGN, "spell_pri_improved_flash_heal_capstone"),
                                   (P.SPELL_ALIGN, "spell_pri_holy_concentration_extend"),
                                   (P.SPELL_ALIGN, "spell_pri_holy_word_engine"),
                                   (P.SPELL_TIME_BIND, "spell_pri_renew_cast"),
                                   (P.SPELL_TIME_BIND, "spell_pri_holy_word_engine"),
                                   (P.SPELL_TIME_BIND, "spell_custom_atonement_grace"),
                                   (P.SPELL_SYNCHRONIZE, "spell_custom_arcane_thunder_seer_channel")):
            self.assertIn((spell_id, original), self.scripts)

    def test_the_only_proc_is_aligns(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], FIRST)
        self.assertEqual((row["SpellFamilyName"], row["SpellFamilyMask0"]), (6, 0x800))
        self.assertEqual((row["ProcFlags"], row["Chance"]), (0x4000, 100))

    def test_the_lines_in_the_stock_files(self):
        disc = (SPELL_SCRIPTS / "spell_priest_disc.cpp").read_text()
        holy = (SPELL_SCRIPTS / "spell_priest_holy.cpp").read_text()
        priest = (GAME / "Unit" / "PriestMechanics.cpp").read_text()
        rogue = (GAME / "Unit" / "RogueMechanics.cpp").read_text()
        self.assertIn("switch (MysticEnchants::OriginalOf(spellId))", disc)             # Reprieve
        self.assertIn("switch (MysticEnchants::OriginalOf(procSpell->Id))", holy)       # Serendipity
        self.assertIn("switch (MysticEnchants::OriginalOf(m_scriptSpellId))", holy)     # the Holy Words
        self.assertIn("switch (MysticEnchants::OriginalOf(spellId))", priest)           # Spirit Shell
        self.assertIn("MysticEnchants::OriginalOf(spellProto->Id) == SPELL_PRIEST_FLASH_HEAL", priest)  # Inner Focus
        self.assertIn("MysticEnchants::StewardOfEternity::IsSteward(player)", rogue)    # haste on the energy


if __name__ == "__main__":
    unittest.main()
