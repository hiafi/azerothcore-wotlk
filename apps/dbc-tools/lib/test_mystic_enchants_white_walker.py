"""
Classless enchants W6, White Walker: the spells `source/world/mystic_enchants_white_walker.py` declares, the definition
`lib/mystic_enchants_w6/white_walker.py`, and what Slice and Ice must share with Slice and Dice 5171
(`source/classes/rogue`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w6 import knight_of_the_eclipse as K  # noqa: E402
from lib.mystic_enchants_w6 import white_walker as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_white_walker.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantWhiteWalker.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_white_walker.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
SPELL_DBC = REPO_ROOT / "var" / "extractors" / "dbc" / "Spell.dbc"
FIRST, LAST = 227410, 227429

DUMMY, APPLY_AURA = 3, 6
AURA_MOD_RATING_FROM_STAT, AURA_MELEE_HASTE = 220, 138
CR_CRIT_MELEE, STAT_INTELLECT = 8, 3
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_SUPPRESS_TARGET_PROCS = 0x20000
ATTR1_FINISHING_MOVE_DURATION = 0x400000
TWO_HANDERS = (1 << 1) | (1 << 5) | (1 << 6) | (1 << 8) | (1 << 10)
EXCLUSIVE_FROM_SAME_CASTER = 2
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


class WhiteWalkerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS, existing_group_ids=id_blocks._AnySet())
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        rogue = load_package("rogue")
        cls.slice_and_dice = {s["id"]: s for s in rogue.spells}[P.SLICE_AND_DICE]
        cls.rogue_scripts = {row["ScriptName"] for row in rogue.spell_script_names
                             if row["spell_id"] == P.SLICE_AND_DICE}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell: dict) -> list[dict]:
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (68, FIRST, 79266))
        self.assertEqual(P.SPELL_WHITE_WALKER_AURA, FIRST)
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1])
        header = HEADER.read_text()
        for name in ("SPELL_WHITE_WALKER_AURA", "SPELL_SLICE_AND_ICE", "SLICE_AND_DICE", "ICE_LANCE",
                     "SINISTER_STRIKE", "EVISCERATE", "FINGERS_OF_FROST"):
            cpp = name if name.startswith("SPELL_") else f"SPELL_{name}"
            self.assertRegex(header, rf"{cpp}\s*=\s*{getattr(P, name)},", name)
        self.assertIn(f"FINGERS_PCT_PER_POINT = {P.FINGERS_PCT_PER_POINT:.1f}f;", header)
        self.assertEqual(P.ECLIPSE_STRIKE, K.SPELL_ECLIPSE_STRIKE)

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_slice_and_ice_is_slice_and_dice_with_crit_rating(self):
        twin, original = self.spells[P.SPELL_SLICE_AND_ICE], self.slice_and_dice
        for column in ("attributes", "mana_cost", "mana_cost_pct", "power_type", "range_yards", "school"):
            self.assertEqual(twin[column], original[column], column)
        for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DurationIndex",
                       "AttributesEx", "AttributesEx4", "AttributesEx6", "StartRecoveryCategory", "StartRecoveryTime",
                       "PreventionType", "SpellDescriptionVariableID", "SpellLevel"):
            self.assertEqual(self.raw(P.SPELL_SLICE_AND_ICE, column), original["raw_overrides"].get(column, 0),
                             column)
        self.assertTrue(self.raw(P.SPELL_SLICE_AND_ICE, "AttributesEx") & ATTR1_FINISHING_MOVE_DURATION)
        target, buff = self.effects(twin)
        self.assertEqual((target["type"], target["implicit_target_a"]), (DUMMY, 6))
        self.assertEqual((buff["type"], buff["apply_aura"], buff["implicit_target_a"]),
                         (APPLY_AURA, AURA_MOD_RATING_FROM_STAT, 1))
        self.assertEqual(buff["base_points"] + buff["die_sides"], P.INTELLECT_TO_CRIT_PCT)
        self.assertEqual(buff["misc_value"], 1 << CR_CRIT_MELEE)
        self.assertEqual(self.raw(P.SPELL_SLICE_AND_ICE, "EffectMiscValueB_2"), STAT_INTELLECT)
        self.assertNotEqual(buff["apply_aura"], AURA_MELEE_HASTE)      # no haste
        # The core adds SUPPRESS_TARGET_PROCS to 5171 by id; the twin carries it itself. It keeps the swing timers.
        self.assertTrue(self.raw(P.SPELL_SLICE_AND_ICE, "AttributesEx3") & ATTR3_SUPPRESS_TARGET_PROCS)
        self.assertTrue(self.raw(P.SPELL_SLICE_AND_ICE, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)
        # One two-handed weapon (the script refuses an off hand); the tooltip says so.
        self.assertEqual((self.raw(P.SPELL_SLICE_AND_ICE, "EquippedItemClass"),
                          self.raw(P.SPELL_SLICE_AND_ICE, "EquippedItemSubclass")), (2, TWO_HANDERS))
        self.assertIn(P.WEAPONS_TEXT, self.raw(P.SPELL_SLICE_AND_ICE, "Description_Lang_enUS"))
        self.assertIn("two-handed", P.WEAPONS_TEXT)
        self.assertFalse(self.rogue_scripts)    # no talent script on 5171 to bind (CENSUS-W6-D section 11)

    def test_slice_and_dices_haste_mods_do_not_raise_the_crit_percent(self):
        # Review ruling A: the class bits stay (duration and cost mods apply), so EFFECT_1's percent is pinned by the
        # aura script to the header's constant, and the tooltips write the number rather than $s2, which the client
        # would show raised by Improved Slice and Dice's EFFECT2 half, Bonescythe or the all-effects item bonus.
        self.assertIn(f"INTELLECT_TO_CRIT_PCT = {P.INTELLECT_TO_CRIT_PCT};", HEADER.read_text())
        text = SCRIPT.read_text()
        self.assertRegex(text, r"amount = MysticEnchants::WhiteWalker::INTELLECT_TO_CRIT_PCT;")
        self.assertRegex(text, r"HandleCalcAmount,\s*EFFECT_1, SPELL_AURA_MOD_RATING_FROM_STAT\)")
        self.assertRegex(text, r"RegisterSpellAndAuraScriptPair\(spell_custom_white_walker_slice_and_ice,\s*"
                               r"spell_custom_white_walker_slice_and_ice_aura\);")
        for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
            tooltip = self.raw(P.SPELL_SLICE_AND_ICE, column)
            self.assertNotIn("$s2", tooltip, column)
            self.assertIn(f"{P.INTELLECT_TO_CRIT_PCT}% of your Intellect", tooltip, column)
        # The duration mods still reach it.
        self.assertEqual(self.raw(P.SPELL_SLICE_AND_ICE, "SpellClassMask_1"), 0x40000)

    def test_slice_and_ice_shares_slice_and_dices_place(self):
        from lib import mystic_enchants_data as M
        twins = {a.spell for a in M.ADDED_SPELLS if a.original == P.SLICE_AND_DICE}
        self.assertEqual(twins, {P.SPELL_SLICE_AND_ICE})
        members = {row["spell_id"] for row in self.reg.spell_groups if row["id"] == P.GROUP_SLICE_AND_DICE}
        self.assertEqual(members, set(P.SLICE_AND_DICE_RANKS) | twins)
        self.assertEqual([(r["group_id"], r["stack_rule"]) for r in self.reg.spell_group_rules],
                         [(P.GROUP_SLICE_AND_DICE, EXCLUSIVE_FROM_SAME_CASTER)])
        block = IDS["reservations"]["mystic_enchants_2"]["spell_group"]
        self.assertTrue(block["start"] <= P.GROUP_SLICE_AND_DICE <= block["end"])

    @unittest.skipUnless(SPELL_DBC.exists(), "the stock Spell.dbc is in var/extractors/dbc")
    def test_every_slice_and_dice_rank_is_in_the_group(self):
        from lib.dbcfile import read_dbc
        learnable = {row["Spell"] for row in read_dbc(SPELL_DBC.with_name("SkillLineAbility.dbc"),
                                                      dbcfmt.SKILLLINEABILITY)}
        ranks = {row["ID"] for row in read_dbc(SPELL_DBC, dbcfmt.SPELL)
                 if row["Name_Lang_enUS"] == "Slice and Dice" and row["SpellClassSet"] == 8
                 and row["SpellClassMask_1"] & 0x40000 and row["ID"] in learnable}
        self.assertEqual(ranks, set(P.SLICE_AND_DICE_RANKS))

    def test_the_twin_counts_as_slice_and_dice(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(68, P.SPELL_SLICE_AND_ICE, 4, P.SLICE_AND_DICE),))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertIn((P.SPELL_SLICE_AND_ICE, 38), lines)       # rogue Combat

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_SLICE_AND_ICE, "spell_custom_white_walker_slice_and_ice"),     # spell and aura pair
            (P.SINISTER_STRIKE, "spell_custom_white_walker_strike"),
            (P.EVISCERATE, "spell_custom_white_walker_strike"),
            (P.ECLIPSE_STRIKE, "spell_custom_white_walker_strike"),
            (P.FINGERS_OF_FROST, "spell_custom_white_walker_fingers_of_frost"),
            (P.ICE_LANCE, "spell_custom_white_walker_ice_lance"),       # the launched lance's delayed hit
            (FIRST, "spell_custom_white_walker_enchant"),
        })
        # Every twin of Sinister Strike or Eviscerate is bound too.
        from lib import mystic_enchants_data as M
        twins = {a.spell for a in M.ADDED_SPELLS if a.original in (P.SINISTER_STRIKE, P.EVISCERATE)}
        bound = {s for s, name in self.scripts if name == "spell_custom_white_walker_strike"}
        self.assertEqual(bound, {P.SINISTER_STRIKE, P.EVISCERATE} | twins)
        text = SCRIPT.read_text()
        for name in ("spell_custom_white_walker_enchant", "spell_custom_white_walker_strike",
                     "spell_custom_white_walker_fingers_of_frost", "spell_custom_white_walker_ice_lance"):
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_no_new_class_bits_and_no_proc_rows(self):
        self.assertFalse(self.reg.spell_procs)
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)
        for word in "123":
            self.assertFalse(self.raw(FIRST, f"SpellClassMask_{word}"))

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        slice_, lance, fingers = enchant.clauses
        self.assertEqual(slice_.requires, T.all_of(P.SLICE_AND_DICE))
        self.assertEqual(lance.requires, T.all_of(P.SLICE_AND_DICE, P.ICE_LANCE))
        self.assertEqual(fingers.requires, T.all_of(P.SLICE_AND_DICE, P.EVISCERATE))
        self.assertRegex(HEADER.read_text(), r"CLAUSE_SLICE = 1;[\s\S]*CLAUSE_LANCE = 2;[\s\S]*CLAUSE_FINGERS = 3;")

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
