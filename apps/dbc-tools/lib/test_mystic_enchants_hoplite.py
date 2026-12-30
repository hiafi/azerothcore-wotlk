"""
Classless enchants W11, Hoplite: the spells `source/world/mystic_enchants_hoplite.py` declares, the definition
`lib/mystic_enchants_w11/hoplite.py`, and what the two abilities must share with Sinister Strike 1752 and Shield Slam
23922 (`source/classes`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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

from lib import dbcfmt, gcd_haste, lint, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w11 import hoplite as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CLASSES = TOOL_ROOT / "source" / "classes"
WORLD = TOOL_ROOT / "source" / "world"
SOURCE = WORLD / "mystic_enchants_hoplite.py"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantHoplite.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_hoplite.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 228300, 228319
TWINS = {P.SPELL_THRUST: P.SINISTER_STRIKE, P.SPELL_SHIELD_STRIKE: P.SHIELD_SLAM}

WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG, ADD_COMBO_POINTS, SCHOOL_DAMAGE, DISPEL, DUMMY = 31, 121, 80, 2, 38, 3
DUMMY_AURA = 4
WEAPON, ARMOR, SUBCLASS_6 = 2, 4, 1 << 6    # subclass 6 is the polearm of a weapon and the shield of an armor
BATTLE_STANCE_MASK = 1 << (17 - 1)
FINISHING_MOVE = 0x00100000 | 0x00400000
DO_NOT_RESET_COMBAT_TIMERS = 0x20000
NO_AURA_CANCEL, PASSIVE, DO_NOT_DISPLAY = 0x80000000, 0x40, 0x80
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


def load_world(path: Path):
    return registry.load_class_file(
        path, ids_cfg=IDS, existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class HopliteTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        # The originals, with every script the class packages and the other enchants bind to them.
        cls.originals, cls.original_scripts = {}, {spell_id: set() for spell_id in TWINS.values()}
        registries = [load_package("rogue"), load_package("warrior")]
        registries += [load_world(path) for path in WORLD.glob("mystic_enchants*.py") if path != SOURCE]
        for reg in registries:
            cls.originals.update({s["id"]: s for s in reg.spells if s["id"] in TWINS.values()})
            for row in reg.spell_script_names:
                if row["spell_id"] in cls.original_scripts:
                    cls.original_scripts[row["spell_id"]].add(row["ScriptName"])
        # White Walker binds its strike script to the twins itself.
        white_walker = load_world(WORLD / "mystic_enchants_white_walker.py")
        cls.scripts |= {(row["spell_id"], row["ScriptName"]) for row in white_walker.spell_script_names
                        if row["spell_id"] in TWINS}

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell: dict) -> list[dict]:
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (99, FIRST, 79312))
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 4)))
        header = HEADER.read_text()
        for name in ("SPELL_HOPLITE_AURA", "SPELL_THRUST", "SPELL_SHIELD_STRIKE", "SPELL_PHALANX_STANCE",
                     "BATTLE_STANCE", "SINISTER_STRIKE", "SHIELD_SLAM", "BLOODRAGE"):
            cpp = name if name.startswith("SPELL_") else f"SPELL_{name}"
            self.assertRegex(header, rf"{cpp}\s*=\s*{getattr(P, name)},", name)
        self.assertIn(f"BLOODRAGE_CUT_MS_PER_POINT = {P.BLOODRAGE_CUT_S * 1000};", header)
        self.assertIn(f"CLAUSE_PHALANX = {P.CLAUSE_PHALANX},", header)

    def test_every_spell_is_in_the_block(self):
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_the_twins_keep_their_originals_columns(self):
        for twin, original in TWINS.items():
            row = self.originals[original]
            for column in ("school", "attributes", "mana_cost_pct", "power_type", "range_yards", "cast_time_ms"):
                self.assertEqual(self.spells[twin][column], row[column], (twin, column))
            for column in ("SpellClassSet", "SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3", "DefenseType",
                           "StartRecoveryCategory", "StartRecoveryTime", "PreventionType", "RangeIndex",
                           "AttributesEx3", "FacingCasterFlags", "SpellLevel", "SpellVisualID_1",
                           "SpellDescriptionVariableID"):
                self.assertEqual(self.raw(twin, column), row["raw_overrides"].get(column, 0), (twin, column))
            self.assertEqual(self.raw(twin, "AttributesEx") & ~FINISHING_MOVE, row["raw_overrides"]["AttributesEx"])
            self.assertTrue(self.raw(twin, "AttributesEx2") & DO_NOT_RESET_COMBAT_TIMERS)

    def test_the_abilities_have_no_cooldown_category_or_threat_row(self):
        for twin in TWINS:
            spell = self.spells[twin]
            self.assertFalse(spell.get("category"), twin)    # Shield Slam's 1209: its lock and its block value part
            self.assertFalse(spell["cooldown_ms"] or spell["category_cooldown_ms"], twin)
        self.assertEqual(self.originals[P.SHIELD_SLAM]["category"], 1209)
        self.assertFalse(self.reg.spell_threats)

    def test_each_row_asks_for_battle_stance_and_its_own_item(self):
        for twin, item_class in ((P.SPELL_THRUST, WEAPON), (P.SPELL_SHIELD_STRIKE, ARMOR)):
            self.assertEqual(self.raw(twin, "ShapeshiftMask"), BATTLE_STANCE_MASK)
            self.assertEqual((self.raw(twin, "EquippedItemClass"), self.raw(twin, "EquippedItemSubclass")),
                             (item_class, SUBCLASS_6))
            self.assertIn((twin, "spell_custom_hoplite_ability"), self.scripts)     # the other item

    def test_thrust(self):
        spell = self.spells[P.SPELL_THRUST]
        self.assertEqual(spell["mana_cost"], 45)
        percent, normalized, points = self.effects(spell)
        self.assertEqual([e["type"] for e in (percent, normalized, points)],
                         [e["type"] for e in self.effects(self.originals[P.SINISTER_STRIKE])])
        self.assertEqual([e["type"] for e in (percent, normalized, points)],
                         [WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG, ADD_COMBO_POINTS])
        self.assertEqual(percent["_potency"]["total_potency"], 100)
        for effect, amount in ((normalized, 0), (points, 1)):
            self.assertEqual(effect["base_points"] + effect["die_sides"], amount)

    def test_shield_strike_is_thirty_percent_of_shield_slam_per_point(self):
        spell, original = self.spells[P.SPELL_SHIELD_STRIKE], self.originals[P.SHIELD_SLAM]
        self.assertEqual(spell["mana_cost"], 200)
        self.assertTrue(self.raw(P.SPELL_SHIELD_STRIKE, "AttributesEx") & FINISHING_MOVE)
        self.assertFalse(self.raw(P.SPELL_THRUST, "AttributesEx") & FINISHING_MOVE)
        # The damage stays on Shield Slam's effect: a modifier of one effect names it by place.
        self.assertEqual([e["type"] for e in self.effects(original)], [DISPEL, SCHOOL_DAMAGE])
        self.assertEqual([e["type"] for e in self.effects(spell)], [DUMMY, SCHOOL_DAMAGE])
        slam = self.effects(original)[1]["_potency"]["total_potency"]
        self.assertAlmostEqual(P.SHIELD_STRIKE_CP_POTENCY, slam * P.SHIELD_STRIKE_SHARE_PCT / 100, places=3)
        # The row the server reads: only a per point line, whose attack power share is that of Shield Slam's hit.
        (row,) = [r for r in self.reg.potency_corrections
                  if (r["spell_id"], r["effect_index"]) == (P.SPELL_SHIELD_STRIKE, 1)]
        hit = self.effects(original)[1]["_potency"]
        self.assertAlmostEqual(row["cp_ap"], hit["ap_coefficient"] * P.SHIELD_STRIKE_SHARE_PCT / 100, places=5)
        self.assertGreater(row["cp_line"], 0)
        self.assertEqual(self.effects(spell)[1]["_potency"]["total_potency"], 0.0)

    def test_the_twins_are_bound_to_every_script_of_their_originals(self):
        for twin, original in TWINS.items():
            mine = {name for spell_id, name in self.scripts if spell_id == twin}
            self.assertTrue(self.original_scripts[original])
            self.assertEqual(self.original_scripts[original] - mine, set(), twin)
        self.assertEqual(self.original_scripts[P.SINISTER_STRIKE],
                         {*P.SINISTER_STRIKE_SCRIPTS, "spell_custom_white_walker_strike"})
        # spell_warr_shield_slam is bound by SQL (live spell_script_names), not by the warrior package.
        self.assertEqual(self.original_scripts[P.SHIELD_SLAM], set(P.SHIELD_SLAM_SCRIPTS) - {"spell_warr_shield_slam"})
        self.assertIn((P.SPELL_SHIELD_STRIKE, "spell_warr_shield_slam"), self.scripts)

    def test_the_twins_are_taught_and_sit_on_their_class_tab(self):
        self.assertEqual(P.ADDED_SPELLS, (T.taught_spell(99, P.SPELL_THRUST, 4, P.SINISTER_STRIKE),
                                          T.taught_spell(99, P.SPELL_SHIELD_STRIKE, 1, P.SHIELD_SLAM)))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        self.assertTrue({(P.SPELL_THRUST, 38), (P.SPELL_SHIELD_STRIKE, 257)} <= lines)

    def test_phalanx_stance_is_a_visible_state(self):
        spell = self.spells[P.SPELL_PHALANX_STANCE]
        self.assertEqual(spell["attributes"] & (NO_AURA_CANCEL | PASSIVE | DO_NOT_DISPLAY), NO_AURA_CANCEL)
        self.assertEqual(spell["duration_ms"], -1)
        (effect,) = self.effects(spell)
        self.assertEqual(effect["apply_aura"], DUMMY_AURA)
        self.assertTrue(self.raw(P.SPELL_PHALANX_STANCE, "AuraDescription_Lang_enUS"))
        self.assertIn(P.SPELL_PHALANX_STANCE, {row["spell_id"] for row in self.reg.custom_attrs})   # never saved

    def test_no_new_masks_and_no_proc_rows(self):
        self.assertFalse(self.reg.spell_procs)
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)
            if spell_id not in TWINS:
                self.assertEqual(self.raw(spell_id, "SpellClassSet"), 0)

    def test_the_gcd_haste_entry(self):
        # Shield Strike has Shield Slam's bits and nothing else, so the Warrior aura hastes both with or without a
        # candidate entry for it. Thrust has the rogue GCD, which is no candidate.
        policy = gcd_haste.load_policy()
        self.assertIn(P.SPELL_SHIELD_STRIKE, policy.exclude)
        self.assertNotIn(P.SPELL_THRUST, policy.exclude)
        rows = {}
        for spell in (self.spells[P.SPELL_SHIELD_STRIKE], self.originals[P.SHIELD_SLAM]):
            rows[spell["id"]] = {**spell["raw_overrides"], "ID": spell["id"], "Attributes": spell["attributes"]}
        policy.exclude = {}
        with_entry = gcd_haste.compute(rows, set(rows), policy).families[4].melee
        policy.exclude = {P.SPELL_SHIELD_STRIKE: "test"}
        self.assertEqual(gcd_haste.compute(rows, set(rows), policy).families[4].melee, with_entry)
        self.assertEqual(with_entry, (0, 0x200, 0x8))

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.BATTLE_STANCE, T.POLEARM, T.SHIELD))

    def test_the_bindings_are_registered(self):
        text = SCRIPT.read_text()
        for name in ("spell_custom_hoplite", "spell_custom_hoplite_ability", "spell_custom_hoplite_shield_strike"):
            self.assertIn(f"RegisterSpellScript({name});", text)
        self.assertIn((FIRST, "spell_custom_hoplite"), self.scripts)
        self.assertIn((P.SPELL_SHIELD_STRIKE, "spell_custom_hoplite_shield_strike"), self.scripts)

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_icons(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON].lower(), P.TEXTURE.lower())
        icons = [self.spells[spell_id]["spell_icon_id"] for spell_id in self.spells]
        self.assertEqual(len(set(icons)), len(icons))
        for icon in icons:
            self.assertIn(icon, names)
            self.assertNotIn(icon, (1, 186))

    def test_the_texts(self):
        for spell_id in self.spells:
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = self.raw(spell_id, column) or ""
                self.assertLessEqual(len(text), 550 if column.startswith("Aura") else 10000, (spell_id, column))
                self.assertIsNone(re.search(r"colour|armour|defence", text, re.I), spell_id)
        for twin, name in ((P.SPELL_THRUST, "Sinister Strike"), (P.SPELL_SHIELD_STRIKE, "Shield Slam")):
            text = self.raw(twin, "Description_Lang_enUS")
            self.assertIn(f"Counts as {name}.", text)
            self.assertIn("Needs Battle Stance, a polearm and a shield.", text)
        self.assertRegex(self.raw(P.SPELL_SHIELD_STRIKE, "Description_Lang_enUS"),
                         r"causing \$\{\$max\(.*\)\} damage per combo point")

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_weapon_potency(entries), [])


if __name__ == "__main__":
    unittest.main()
