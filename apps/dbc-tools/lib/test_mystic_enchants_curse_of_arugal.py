"""
Classless enchants W11, Curse of Arugal: the spells `source/world/mystic_enchants_curse_of_arugal.py` declares and the
definition `lib/mystic_enchants_w11/curse_of_arugal.py`. The rules every enchant keeps are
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
from lib.mystic_enchants_w11 import curse_of_arugal as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_curse_of_arugal.py"
PRIEST = TOOL_ROOT / "source" / "classes" / "priest"
HEADER = REPO_ROOT / "src/server/game/Entities/Player/EnchantCurseOfArugal.h"
SCRIPT = REPO_ROOT / "src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp"
FIRST, LAST = 228280, 228299

ATTR0_PASSIVE = 0x40
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_ADD_PCT_MODIFIER, AURA_IGNORE_SHAPESHIFT = 79, 108, 275
SPELLMOD_CASTING_TIME, SPELLMOD_COST = 10, 14

# What the live family 6 rows with a bit of the two masks are (spell_dbc scan, 2026-12-29).
OPENED = {
    589, 594, 970, 992, 2767, 10892, 10893, 10894, 27605,   # Shadow Word: Pain, its old ranks, an NPC's
    8092, 10946, 10947,                                     # Mind Blast
    2944, 19276, 19279,                                     # Devouring Plague
    15407, 17313, 17314, 200246,                            # Mind Flay, and the tentacle's own
    48045,                                                  # Mind Sear
    61978,                                                  # a test spell
}
GUILE = {8092, 10946, 10947, 34914}


class AnyTrainer:
    """Lets the priest package load without the trainer tables: only its spell rows are read here."""
    existing_trainer_spells: dict = {}

    def trainer_problems(self, trainer_id: int) -> list[str]:
        return []


class CurseOfArugalTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (98, FIRST, 79311))
        self.assertEqual(P.SPELL_CURSE_OF_ARUGAL_AURA, FIRST)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def mask(self, spell_id: int, letter: str) -> tuple[int, int, int]:
        raw = self.spells[spell_id]["raw_overrides"]
        self.assertEqual(raw["SpellClassSet"], 6)       # family 0 would match every spell of every class
        return tuple(raw.get(f"EffectSpellClassMask{letter}_{n}", 0) for n in (1, 2, 3))

    def test_ids_match_the_header(self):
        header = HEADER.read_text()
        for name in ("SPELL_CURSE_OF_ARUGAL_AURA", "SPELL_WORGEN_FORM", "SPELL_WORGEN_SPELLS", "SPELL_WORGEN_SHADOW",
                     "SPELL_GOLDRINNS_GUILE"):
            self.assertIn(getattr(P, name), self.spells, name)
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertTrue(match and int(match.group(1)) == getattr(P, name), name)
        for name in ("GUILE_CHANCE_PER_POINT", "GUILE_DAMAGE_PCT", "GUILE_COMBO_POINTS", "CLAUSE_FORM",
                     "CLAUSE_SHADOWFORM", "CLAUSE_GUILE"):
            match = re.search(rf"\b{name}\s*=\s*(\d+)", header)
            self.assertTrue(match and int(match.group(1)) == getattr(P, name), name)

    def test_every_binding_of_ours_has_its_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text()))
        bound = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual({name for _, name in bound if name.startswith("spell_custom_curse_of_arugal")}, registered)
        self.assertIn((8092, "spell_custom_curse_of_arugal_guile"), bound)
        self.assertIn((34914, "spell_custom_curse_of_arugal_guile"), bound)
        self.assertIn((34914, "spell_custom_curse_of_arugal_vampiric_touch"), bound)

    def test_the_opening_aura_reaches_the_client_and_opens_only_these(self):
        opening = self.spells[P.SPELL_WORGEN_SPELLS]
        self.assertFalse(opening["attributes"] & ATTR0_PASSIVE)     # never sent: the client would leave the form
        self.assertEqual(opening["effect1"]["apply_aura"], AURA_IGNORE_SHAPESHIFT)
        self.assertEqual(self.mask(P.SPELL_WORGEN_SPELLS, "A"), (0x200A000, 0x100000, 0x40))

    def test_no_priest_spell_of_ours_joins_a_mask(self):
        checked = set()
        for spell in registry.load_class_package(
                PRIEST, ids_cfg=IDS, trainer_index=AnyTrainer(), existing_group_ids=set()).spells:
            raw = spell["raw_overrides"] or {}
            if raw.get("SpellClassSet") != 6:
                continue
            checked.add(spell["id"])
            own = tuple(raw.get(f"SpellClassMask_{n}", 0) or 0 for n in (1, 2, 3))
            for mask, allowed in ((self.mask(P.SPELL_WORGEN_SPELLS, "A"), OPENED),
                                  (self.mask(P.SPELL_GOLDRINNS_GUILE, "A"), GUILE)):
                if any(a & b for a, b in zip(own, mask)):
                    self.assertIn(spell["id"], allowed)
        self.assertIn(8092, checked)

    def test_the_shadow_damage(self):
        shadow = self.spells[P.SPELL_WORGEN_SHADOW]["effect1"]
        self.assertEqual((shadow["apply_aura"], shadow["misc_value"]), (AURA_MOD_DAMAGE_PERCENT_DONE, 32))
        self.assertEqual(shadow["base_points"] + shadow["die_sides"], 5)
        self.assertIn("If you know Shadowform, your Shadow damage is increased by 5%",
                      self.spells[P.SPELL_WORGEN_FORM]["raw_overrides"]["Description_Lang_enUS"])

    def test_goldrinns_guile(self):
        guile = self.spells[P.SPELL_GOLDRINNS_GUILE]
        self.assertEqual(guile["duration_ms"], 12000)
        for key, letter, op in (("effect1", "A", SPELLMOD_CASTING_TIME), ("effect2", "B", SPELLMOD_COST)):
            effect = guile[key]
            self.assertEqual((effect["apply_aura"], effect["misc_value"]), (AURA_ADD_PCT_MODIFIER, op))
            self.assertEqual(effect["base_points"] + effect["die_sides"], -100)
            self.assertEqual(self.mask(P.SPELL_GOLDRINNS_GUILE, letter), (0x2000, 0x400, 0))
        self.assertFalse(guile["raw_overrides"].get("ProcCharges", 0))

    def test_nothing_of_ours_is_saved(self):
        unsaved = {row["spell_id"] for row in self.reg.custom_attrs
                   if row["attributes"] & ATTR0_CU_AURA_CANNOT_BE_SAVED}
        self.assertLessEqual({FIRST, P.SPELL_WORGEN_SPELLS, P.SPELL_WORGEN_SHADOW, P.SPELL_GOLDRINNS_GUILE}, unsaved)

    def test_no_proc_rows(self):
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_clauses(self):
        (enchant,) = P.ENCHANTS
        form, shadowform, guile = enchant.clauses
        self.assertEqual(form.requires, T.all_of(768, T.any_of(8092, 34914)))
        self.assertEqual(shadowform.requires, T.all_of(15473, 768))
        self.assertEqual(guile.requires, T.all_of(T.any_of(8092, 34914), 768))
        self.assertNotIn("Vampiric Touch", form.text)       # castable in every cat form already

    def test_lints(self):
        built = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(built), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(built), [])
        self.assertEqual(lint.check_custom_equipped_item_class(built), [])

    def test_aura_texts_fit(self):
        for spell_id, spell in self.spells.items():
            self.assertLessEqual(len(spell["raw_overrides"].get("AuraDescription_Lang_enUS", "")), 550, spell_id)


if __name__ == "__main__":
    unittest.main()
