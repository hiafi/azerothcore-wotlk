"""
Classless enchants W6, Knight of the Eclipse: the spells `source/world/mystic_enchants_knight_of_the_eclipse.py`
declares, the definition `lib/mystic_enchants_w6/knight_of_the_eclipse.py`, and what Eclipse Strike must share with
Sinister Strike 1752 (`source/classes/rogue`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parent.parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, lint, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w6 import knight_of_the_eclipse as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_knight_of_the_eclipse.py"
CLASSES = TOOL_ROOT / "source" / "classes"
WORLD = TOOL_ROOT / "source" / "world"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantKnightOfTheEclipse.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_knight_of_the_eclipse.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227390, 227409

ARCANE_NATURE = 72
WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG, ADD_COMBO_POINTS, DUMMY_AURA = 31, 121, 80, 4
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ICE_LANCE_ICON = 186
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def load_package(name: str):
    return registry.load_class_package(
        CLASSES / name, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
        existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
        shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM), live_data=LIVE,
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class KnightOfTheEclipseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        rogue = load_package("rogue")
        cls.sinister_strike = {s["id"]: s for s in rogue.spells}[P.SINISTER_STRIKE]
        cls.rogue_scripts = {row["ScriptName"] for row in rogue.spell_script_names
                             if row["spell_id"] == P.SINISTER_STRIKE}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell: dict) -> list[dict]:
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (67, FIRST, 79265))
        self.assertEqual(P.SPELL_KNIGHT_OF_THE_ECLIPSE_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))
        header = HEADER.read_text()
        for name in ("SPELL_KNIGHT_OF_THE_ECLIPSE_AURA", "SPELL_ECLIPSE_STRIKE", "SPELL_SOLAR_KNIGHT",
                     "SPELL_LUNAR_KNIGHT", "SINISTER_STRIKE", "WRATH", "STARFIRE"):
            cpp = name if name.startswith("SPELL_") else f"SPELL_{name}"
            self.assertRegex(header, rf"{cpp}\s*=\s*{getattr(P, name)},", name)
        self.assertIn(f"KNIGHT_PCT_PER_STACK = {P.KNIGHT_PCT_PER_STACK};", header)
        self.assertIn(f"KNIGHT_MAX_STACKS = {P.KNIGHT_MAX_STACKS};", header)

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_eclipse_strike_is_sinister_strike_as_arcane_and_nature(self):
        twin, original = self.spells[P.SPELL_ECLIPSE_STRIKE], self.sinister_strike
        self.assertEqual(twin["school"], ARCANE_NATURE)
        self.assertEqual(original["school"], 1)
        for column in ("attributes", "mana_cost", "mana_cost_pct", "power_type", "range_yards", "cooldown_ms"):
            self.assertEqual(twin[column], original[column], column)
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType",
                       "StartRecoveryCategory", "StartRecoveryTime", "EquippedItemClass", "EquippedItemSubclass",
                       "PreventionType", "RangeIndex", "AttributesEx", "AttributesEx3", "FacingCasterFlags",
                       "SpellLevel"):
            self.assertEqual(self.raw(P.SPELL_ECLIPSE_STRIKE, column), original["raw_overrides"].get(column, 0),
                             column)
        # The same effects and potency (the copy follows a retune of 1752 or this test fails).
        mine, theirs = self.effects(twin), self.effects(original)
        self.assertEqual([e["type"] for e in mine], [WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG, ADD_COMBO_POINTS])
        self.assertEqual([e["type"] for e in mine], [e["type"] for e in theirs])
        for a, b in zip(mine[:2], theirs[:2]):
            self.assertEqual(a["_potency"]["total_potency"], b["_potency"]["total_potency"])
        self.assertEqual(mine[0]["_potency"]["total_potency"], P.STRIKE_WEAPON_PCT)
        self.assertEqual(self.raw(P.SPELL_ECLIPSE_STRIKE, "SpellDescriptionVariableID"),
                         original["raw_overrides"]["SpellDescriptionVariableID"])
        # A taught spell that is not an auto attack keeps the swing timers (W5 L1); the rogue GCD (no GCD-haste
        # candidate: CENSUS-W6-D section 10).
        self.assertTrue(self.raw(P.SPELL_ECLIPSE_STRIKE, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)
        self.assertEqual(self.raw(P.SPELL_ECLIPSE_STRIKE, "StartRecoveryTime"), 1000)
        self.assertIn("any melee weapon", self.raw(P.SPELL_ECLIPSE_STRIKE, "Description_Lang_enUS"))

    def test_eclipse_strike_is_bound_to_every_sinister_strike_script(self):
        # The Blood Arrow ruling: every talent script on 1752 (the rogue package's and Master of Shadows') runs on
        # the twin too; White Walker binds its own strike script to it.
        self.assertEqual(self.rogue_scripts, set(P.SINISTER_STRIKE_SCRIPTS[:2]))
        enchant_scripts = set()
        for path in WORLD.glob("mystic_enchants_*.py"):
            if path == SOURCE:
                continue
            reg = registry.load_class_file(
                path, ids_cfg=IDS, existing_group_ids=id_blocks._AnySet(),
                existing_creature_rows=id_blocks._AnyRows(),
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
            enchant_scripts |= {r["ScriptName"] for r in reg.spell_script_names if r["spell_id"] == P.SINISTER_STRIKE}
        mine = {name for spell_id, name in self.scripts if spell_id == P.SPELL_ECLIPSE_STRIKE}
        self.assertTrue(set(P.SINISTER_STRIKE_SCRIPTS) <= mine)
        self.assertIn("spell_custom_master_of_shadows_hit", enchant_scripts)
        self.assertIn("spell_custom_white_walker_strike", enchant_scripts)
        # Every enchant script on 1752 is on the twin (White Walker's is declared in its own file).
        white_walker = registry.load_class_file(WORLD / "mystic_enchants_white_walker.py", ids_cfg=IDS,
                                               existing_group_ids=id_blocks._AnySet())
        others = mine | {r["ScriptName"] for r in white_walker.spell_script_names
                         if r["spell_id"] == P.SPELL_ECLIPSE_STRIKE}
        self.assertTrue(enchant_scripts <= others, enchant_scripts - others)

    def test_the_payoff_is_bound_to_wrath_starfire_and_their_twins(self):
        from lib import mystic_enchants_data as M
        twins = {a.spell for a in M.ADDED_SPELLS if a.original in (P.WRATH, P.STARFIRE)}
        bound = {s for s, name in self.scripts if name == "spell_custom_knight_of_the_eclipse_payoff"}
        self.assertEqual(bound, {P.WRATH, P.STARFIRE} | twins)
        self.assertIn(P.ASTRAL_FLARE, twins)

    def test_the_twin_counts_as_sinister_strike(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(67, P.SPELL_ECLIPSE_STRIKE, 4, P.SINISTER_STRIKE),))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_ECLIPSE_STRIKE, 38), lines)      # rogue Combat

    def test_the_knights_stack_to_two_and_are_never_saved(self):
        saved = {row["spell_id"] for row in self.reg.custom_attrs}
        for spell_id in (P.SPELL_SOLAR_KNIGHT, P.SPELL_LUNAR_KNIGHT):
            (effect,) = self.effects(self.spells[spell_id])
            self.assertEqual(effect["apply_aura"], DUMMY_AURA)
            self.assertEqual(effect["base_points"] + effect["die_sides"], P.KNIGHT_PCT_PER_STACK)
            self.assertEqual(self.raw(spell_id, "CumulativeAura"), P.KNIGHT_MAX_STACKS)
            self.assertEqual(self.spells[spell_id]["duration_ms"], P.KNIGHT_DURATION_S * 1000)
            self.assertIn(spell_id, saved)
            self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0)

    def test_no_new_class_bits_and_no_proc_rows(self):
        # Only Sinister Strike's own bits, on Eclipse Strike; nothing else carries a class mask or a spell modifier.
        self.assertFalse(self.reg.spell_procs)
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)
            if spell_id != P.SPELL_ECLIPSE_STRIKE:
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"SpellClassMask_{word}"), spell_id)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        strike, eclipse, knight = enchant.clauses
        self.assertEqual(strike.requires, T.all_of(P.SINISTER_STRIKE))
        self.assertEqual(eclipse.requires, T.all_of(P.SINISTER_STRIKE, P.ECLIPSE))
        self.assertEqual(knight.requires, T.all_of(P.SINISTER_STRIKE, T.any_of(P.WRATH, P.STARFIRE)))
        self.assertRegex(HEADER.read_text(), r"CLAUSE_STRIKE = 1;[\s\S]*CLAUSE_ECLIPSE = 2;[\s\S]*CLAUSE_KNIGHT = 3;")

    def test_the_bindings_are_registered(self):
        text = SCRIPT.read_text()
        for name in ("spell_custom_knight_of_the_eclipse_enchant", "spell_custom_knight_of_the_eclipse_strike",
                     "spell_custom_knight_of_the_eclipse_hit", "spell_custom_knight_of_the_eclipse_payoff"):
            self.assertIn(f"RegisterSpellScript({name});", text)
        self.assertIn((FIRST, "spell_custom_knight_of_the_eclipse_enchant"), self.scripts)

    def test_the_icons(self):
        for spell_id in self.spells:
            self.assertNotIn(self.spells[spell_id]["spell_icon_id"], (ICE_LANCE_ICON, 1))

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON_ENCHANT].lower(), P.TEXTURE.lower())
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON_ENCHANT)

    def test_the_texts_fit_and_use_us_spelling(self):
        for spell_id in self.spells:
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = self.raw(spell_id, column) or ""
                self.assertLessEqual(len(text), 550 if column.startswith("Aura") else 10000, (spell_id, column))
                self.assertIsNone(re.search(r"colour|armour|defence", text, re.I), spell_id)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
