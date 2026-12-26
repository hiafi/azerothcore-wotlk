"""
Classless enchants W2, Astral Bomber: the spells `source/world/mystic_enchants_astral_bomber.py` declares, the
definition `lib/mystic_enchants_w2/astral_bomber.py`, and what the twins must share with Starfire, its cleave and
Starsurge (`source/classes/druid/`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_types as T  # noqa: E402
from lib import source  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w2 import astral_bomber as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_astral_bomber.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantAstralBomber.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_astral_bomber.cpp"
FIRST, LAST = 226600, 226619

FIRE, ARCANE = 4, 64
ICE_LANCE_ICON = 186        # the Frost triple damage is keyed on it
STARFIRE_ICON = 1485        # Unit.cpp's Starfire crit check is keyed on it


class AstralBomberTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        druid = {s["id"]: s for s in registry.load_class_package(
            CLASSES / "druid", ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
            shapeshift_index=id_blocks.state.load_stock_rows(id_blocks.dbcfmt.SPELLSHAPESHIFTFORM),
            creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}
        cls.starfire, cls.cleave, cls.starsurge = druid[P.STARFIRE], druid[P.STARFIRE_CLEAVE], druid[P.STARSURGE]

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def assert_twin(self, twin_id: int, original: dict, spell_columns: tuple[str, ...], raw_columns: tuple[str, ...]):
        twin = self.spells[twin_id]
        self.assertEqual(twin["school"], FIRE | ARCANE)
        for column in spell_columns:
            self.assertEqual(twin[column], original[column], column)
        for column in raw_columns:
            self.assertEqual(self.raw(twin_id, column), original["raw_overrides"].get(column, 0), column)
        self.assertEqual(twin["effect1"]["_potency"], original["effect1"]["_potency"])

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (29, FIRST, 79219))
        self.assertEqual(P.SPELL_ASTRAL_BOMBER_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_astral_flare_is_starfire_as_fire_and_arcane(self):
        self.assert_twin(
            P.SPELL_ASTRAL_FLARE, self.starfire,
            ("attributes", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost", "mana_cost_pct",
             "range_yards"),
            ("AttributesEx", "AttributesEx2", "AttributesEx3", "DefenseType", "PreventionType", "InterruptFlags",
             "FacingCasterFlags", "ShapeshiftMask", "SpellClassSet", "SpellClassMask_1", "SpellClassMask_2",
             "SpellClassMask_3", "BaseLevel", "SpellLevel", "MaxLevel", "SpellVisualID_1", "StartRecoveryCategory",
             "StartRecoveryTime"))

    def test_astral_plasma_is_starsurge_as_fire_and_arcane(self):
        self.assert_twin(
            P.SPELL_ASTRAL_PLASMA, self.starsurge,
            ("attributes", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost", "mana_cost_pct",
             "range_yards"),
            ("AttributesEx", "AttributesEx2", "AttributesEx3", "DefenseType", "PreventionType", "FacingCasterFlags",
             "ShapeshiftMask", "SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3",
             "BaseLevel", "SpellLevel", "MaxLevel", "SpellVisualID_1", "Speed", "StartRecoveryCategory",
             "StartRecoveryTime", "Category"))
        self.assertEqual(self.spells[P.SPELL_ASTRAL_PLASMA]["cooldown_ms"], 10000)

    def test_the_cleave_is_starfires_cleave_as_fire_and_arcane(self):
        self.assert_twin(
            P.SPELL_ASTRAL_FLARE_CLEAVE, self.cleave,
            ("attributes", "cast_time_ms", "cooldown_ms", "mana_cost_pct", "range_yards"),
            ("DefenseType", "SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3",
             "BaseLevel", "SpellLevel", "MaxLevel", "MaxTargets"))
        mine, theirs = self.spells[P.SPELL_ASTRAL_FLARE_CLEAVE]["effect1"], self.cleave["effect1"]
        for key in ("implicit_target_a", "implicit_target_b", "radius_yards"):
            self.assertEqual(mine[key], theirs[key], key)

    def test_the_twins_count_as_their_originals_and_the_cleave_never_as_starfire(self):
        added = {a.spell: a for a in P.ADDED_SPELLS}
        self.assertEqual(added[P.SPELL_ASTRAL_FLARE], T.taught_spell(29, P.SPELL_ASTRAL_FLARE, 11, P.STARFIRE))
        self.assertEqual(added[P.SPELL_ASTRAL_PLASMA], T.taught_spell(29, P.SPELL_ASTRAL_PLASMA, 11, P.STARSURGE))
        cleave = added[P.SPELL_ASTRAL_FLARE_CLEAVE]
        self.assertFalse(cleave.taught)
        self.assertEqual(cleave.original, P.STARFIRE_CLEAVE)    # Eclipse keys on 2912 only: the cleave never enters

    def test_the_icons_are_their_own(self):
        for spell_id in (P.SPELL_ASTRAL_FLARE, P.SPELL_ASTRAL_PLASMA, P.SPELL_ASTRAL_FLARE_CLEAVE):
            icon = self.spells[spell_id]["spell_icon_id"]
            self.assertNotIn(icon, (ICE_LANCE_ICON, STARFIRE_ICON, self.starsurge["spell_icon_id"]), spell_id)

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_ASTRAL_FLARE, "spell_custom_astral_flare"),
            (P.SPELL_ASTRAL_PLASMA, "spell_dru_starsurge"), (P.SPELL_ASTRAL_PLASMA, "spell_custom_astral_plasma"),
            (P.SPELL_ASTRAL_FLARE_CLEAVE, "spell_dru_starfall_aoe"),
            (P.SPELL_ASTRAL_BOMBER_LUNAR_AURA, "spell_custom_astral_bomber_lunar"),
        })
        text = SCRIPT.read_text()
        for _spell, name in self.scripts:
            if name.startswith("spell_custom_astral"):
                self.assertIn(f"RegisterSpellScript({name});", text)

    def test_the_lunar_row_is_every_direct_fire_hit(self):
        (row,) = self.reg.spell_procs
        self.assertEqual(row["SpellId"], P.SPELL_ASTRAL_BOMBER_LUNAR_AURA)
        self.assertEqual((row["SchoolMask"], row["SpellFamilyName"]), (FIRE, 0))     # family 0: a mage spell
        self.assertEqual((row["SpellFamilyMask0"], row["SpellFamilyMask1"], row["SpellFamilyMask2"]), (0, 0, 0))
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"]), (0x10000, 1, 2))
        self.assertEqual((row["AttributesMask"], row["Chance"]), (0, 100))       # no triggered spell, every hit

    def test_no_spell_modifies_other_spells(self):
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        flare, plasma, lunar = enchant.clauses
        self.assertEqual(flare.requires, T.all_of(P.STARFIRE))
        self.assertEqual(plasma.requires, T.all_of(P.STARSURGE))
        self.assertEqual(lunar.requires, T.all_of(T.any_of(P.FIREBALL, P.FIRE_BLAST), P.ECLIPSE))
        self.assertEqual(lunar.aura, P.SPELL_ASTRAL_BOMBER_LUNAR_AURA)
        for clause in enchant.clauses:
            self.assertNotIn("Requires", clause.text)

    def test_the_header_agrees(self):
        text = HEADER.read_text()
        expected = {
            "SPELL_ASTRAL_BOMBER_AURA": P.SPELL_ASTRAL_BOMBER_AURA, "SPELL_ASTRAL_FLARE": P.SPELL_ASTRAL_FLARE,
            "SPELL_ASTRAL_PLASMA": P.SPELL_ASTRAL_PLASMA, "SPELL_ASTRAL_FLARE_CLEAVE": P.SPELL_ASTRAL_FLARE_CLEAVE,
            "SPELL_ASTRAL_BOMBER_LUNAR_AURA": P.SPELL_ASTRAL_BOMBER_LUNAR_AURA, "SPELL_FIREBALL": P.FIREBALL,
            "SPELL_FIRE_BLAST": P.FIRE_BLAST,
        }
        for name, value in expected.items():
            match = re.search(rf"\b{name}\s*=\s*(\d+)", text)
            self.assertIsNotNone(match, name)
            self.assertEqual(int(match.group(1)), value, name)
        for index, name in enumerate(("CLAUSE_FLARE", "CLAUSE_PLASMA", "CLAUSE_LUNAR"), start=1):
            self.assertRegex(text, rf"\b{name} = {index};")


if __name__ == "__main__":
    unittest.main()
