"""
Classless enchants W5, Dark Ranger: the spells `source/world/mystic_enchants_dark_ranger.py` declares, the definition
`lib/mystic_enchants_w5/dark_ranger.py`, and what the arrows must share with Corruption and Drain Life
(`source/classes/warlock`). The rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w5 import dark_ranger as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_dark_ranger.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantDarkRanger.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_dark_ranger.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227250, 227269

SHADOW = 32
SCHOOL_DAMAGE, APPLY_AURA, WEAPON_PERCENT_DAMAGE, NORMALIZED_WEAPON_DMG = 2, 6, 31, 121
AURA_PERIODIC_DAMAGE, AURA_PERIODIC_LEECH = 3, 53
TARGET_UNIT_TARGET_ENEMY, TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY = 6, 87, 16
ATTR0_USES_RANGED_SLOT = 0x2
ATTR2_AUTO_REPEAT = 0x20
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
RANGED_MASK, WAND_BIT = 262156, 0x80000     # bow, gun, crossbow; wand
DEFENSE_RANGED = 3
ICE_LANCE_ICON = 186
EXCLUSIVE_FROM_SAME_CASTER = 2
SPELL_DBC = REPO_ROOT / "var" / "extractors" / "dbc" / "Spell.dbc"
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def load_package(name: str) -> dict[int, dict]:
    return {s["id"]: s for s in registry.load_class_package(
        CLASSES / name, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
        existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(),
        shapeshift_index=state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM), live_data=LIVE,
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}


class DarkRangerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        warlock = load_package("warlock")
        cls.corruption = warlock[P.CORRUPTION]
        cls.drain_life = warlock[P.DRAIN_LIFE]

    def raw(self, spell_id: int, column: str):
        return self.spells[spell_id]["raw_overrides"].get(column, 0)

    def effects(self, spell: dict) -> list[dict]:
        return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (60, FIRST, 79258))
        self.assertEqual(P.SPELL_DARK_RANGER_AURA, FIRST)
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + 5)))
        header = HEADER.read_text()
        for name in ("SPELL_DARK_RANGER_AURA", "SPELL_SHADOW_ARROW", "SPELL_BLOOD_ARROW", "SPELL_SHADOW_ARTILLERY",
                     "SPELL_SHADOW_SHELLS"):
            self.assertRegex(header, rf"{name}\s*=\s*{getattr(P, name)},", name)

    def test_every_spell_is_in_the_block(self):
        self.assertIn(FIRST, self.spells)
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def assert_warlock_twin(self, twin_id: int, original: dict, mask: int):
        # The family and the original's class bit (the talents reach it), its cost, range, dispel and GCD.
        self.assertEqual((self.raw(twin_id, "SpellClassSet"), self.raw(twin_id, "SpellClassMask_1")), (5, mask))
        self.assertEqual(original["raw_overrides"]["SpellClassMask_1"], mask)
        for column in ("SpellClassMask_2", "SpellClassMask_3"):
            self.assertFalse(self.raw(twin_id, column), column)
        twin = self.spells[twin_id]
        for column in ("school", "dispel", "mana_cost", "mana_cost_pct", "range_yards"):
            self.assertEqual(twin[column], original[column], column)
        for column in ("StartRecoveryCategory", "StartRecoveryTime", "PreventionType", "AttributesEx6"):
            self.assertEqual(self.raw(twin_id, column), original["raw_overrides"].get(column, 0), column)

    def assert_ranged_slot_shot(self, spell_id: int, weapon_pct: int):
        # A ranged weapon's damage: DmgClass RANGED plus USES_RANGED_SLOT, a bow, gun, crossbow or wand (CENSUS-W5-D
        # item 8); instant despite the ranged slot; never auto-repeat.
        spell = self.spells[spell_id]
        self.assertTrue(spell["attributes"] & ATTR0_USES_RANGED_SLOT)
        self.assertEqual(self.raw(spell_id, "DefenseType"), DEFENSE_RANGED)
        self.assertEqual(self.raw(spell_id, "EquippedItemClass"), 2)
        self.assertEqual(self.raw(spell_id, "EquippedItemSubclass"), RANGED_MASK | WAND_BIT)
        self.assertEqual(self.raw(spell_id, "CastingTimeIndex"), 18)
        self.assertFalse(self.raw(spell_id, "AttributesEx2") & ATTR2_AUTO_REPEAT)
        self.assertGreater(spell["range_yards"], 0)
        dot, weapon, percent = self.effects(spell)
        self.assertEqual((weapon["type"], weapon["base_points"]), (NORMALIZED_WEAPON_DMG, -1))
        self.assertEqual(percent["type"], WEAPON_PERCENT_DAMAGE)
        self.assertEqual(percent["_potency"]["total_potency"], weapon_pct)
        self.assertEqual(spell["school"], SHADOW)
        return dot

    def test_shadow_arrow_is_corruption_with_a_ranged_weapon_hit(self):
        self.assert_warlock_twin(P.SPELL_SHADOW_ARROW, self.corruption, 0x2)
        dot = self.assert_ranged_slot_shot(P.SPELL_SHADOW_ARROW, 60)
        original = self.effects(self.corruption)[0]
        # Corruption's DoT, EFFECT_0 (Contagion reads EFFECT_0), its potency, duration and ticks.
        self.assertEqual((dot["type"], dot["apply_aura"]), (APPLY_AURA, AURA_PERIODIC_DAMAGE))
        self.assertEqual((dot["amplitude"], self.spells[P.SPELL_SHADOW_ARROW]["duration_ms"]),
                         (original["amplitude"], self.corruption["duration_ms"]))
        self.assertEqual(dot["_potency"]["total_potency"], original["_potency"]["total_potency"])
        self.assertEqual(P.SHADOW_ARROW_DOT_POTENCY, original["_potency"]["total_potency"])
        self.assertGreater(dot["_potency"]["sp_coefficient"], 0)   # spell power: the tuning watch
        self.assertEqual(self.spells[P.SPELL_SHADOW_ARROW]["cooldown_ms"], 0)

    def test_blood_arrow_is_drain_life_with_a_ranged_weapon_hit(self):
        self.assert_warlock_twin(P.SPELL_BLOOD_ARROW, self.drain_life, 0x8)
        dot = self.assert_ranged_slot_shot(P.SPELL_BLOOD_ARROW, 80)
        self.assertEqual(self.spells[P.SPELL_BLOOD_ARROW]["cooldown_ms"], 8000)
        self.assertEqual(self.spells[P.SPELL_BLOOD_ARROW]["duration_ms"], 6000)
        # Its own potency (Drain Life is hand-set), a leech that heals for 10% of the damage.
        self.assertEqual((dot["type"], dot["apply_aura"]), (APPLY_AURA, AURA_PERIODIC_LEECH))
        self.assertEqual(dot["amplitude"], 1000)
        self.assertEqual(dot["_potency"]["total_potency"], P.BLOOD_ARROW_DOT_POTENCY)
        self.assertAlmostEqual(self.raw(P.SPELL_BLOOD_ARROW, "EffectMultipleValue_1"), 0.1)
        self.assertFalse(self.raw(P.SPELL_BLOOD_ARROW, "AttributesEx") & 0x4)  # not a channel

    def test_blood_arrow_shares_drain_lifes_place(self):
        # One per caster on the target: Blood Arrow, every Drain Life rank and every other Drain Life twin.
        from lib import mystic_enchants_data as M
        twins = {a.spell for a in M.ADDED_SPELLS if a.original == P.DRAIN_LIFE}
        self.assertIn(P.SPELL_BLOOD_ARROW, twins)
        members = {row["spell_id"] for row in self.reg.spell_groups if row["id"] == P.GROUP_DRAIN_LIFE}
        self.assertEqual(members, set(P.DRAIN_LIFE_RANKS) | twins)
        self.assertEqual({row["id"] for row in self.reg.spell_groups}, {P.GROUP_DRAIN_LIFE})
        self.assertEqual([(r["group_id"], r["stack_rule"]) for r in self.reg.spell_group_rules],
                         [(P.GROUP_DRAIN_LIFE, EXCLUSIVE_FROM_SAME_CASTER)])
        block = IDS["reservations"]["mystic_enchants_2"]["spell_group"]
        self.assertTrue(block["start"] <= P.GROUP_DRAIN_LIFE <= block["end"])
        # Shadow Arrow needs no group: Corruption's place is its SPELL_SPECIFIC (family 5, d0 0x2).
        self.assertNotIn(P.SPELL_SHADOW_ARROW, members)

    @unittest.skipUnless(SPELL_DBC.exists(), "the stock Spell.dbc is in var/extractors/dbc")
    def test_every_drain_life_rank_is_in_the_group(self):
        from lib.dbcfile import read_dbc
        # Player ranks only: a SkillLineAbility row. 30412 (level 70, no rank) is an NPC Drain Life.
        learnable = {row["Spell"] for row in read_dbc(SPELL_DBC.with_name("SkillLineAbility.dbc"),
                                                      dbcfmt.SKILLLINEABILITY)}
        ranks = {row["ID"] for row in read_dbc(SPELL_DBC, dbcfmt.SPELL)
                 if row["Name_Lang_enUS"] == "Drain Life" and row["SpellClassSet"] == 5
                 and row["SpellClassMask_1"] & 0x8 and row["ID"] in learnable}
        self.assertEqual(ranks, set(P.DRAIN_LIFE_RANKS))

    def test_shadow_artillery_reads_ranged_attack_power_only(self):
        spell = self.spells[P.SPELL_SHADOW_ARTILLERY]
        hit, dot = self.effects(spell)
        self.assertEqual(hit["type"], SCHOOL_DAMAGE)
        self.assertEqual(hit["_potency"]["total_potency"], 80.0)
        self.assertEqual((dot["type"], dot["apply_aura"]), (APPLY_AURA, AURA_PERIODIC_DAMAGE))
        self.assertEqual(spell["duration_ms"], 6000)
        for effect in (hit, dot):
            self.assertEqual(effect["_potency"]["sp_coefficient"], 0.0)
            self.assertGreater(effect["_potency"]["ap_coefficient"], 0.0)
            self.assertEqual(effect["_potency"]["ap_token"], "$RAP")
            self.assertEqual((effect["implicit_target_a"], effect["implicit_target_b"]),
                             (TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY))
            self.assertEqual(effect.get("radius_yards"), 8.0)
        self.assertEqual(spell["range_yards"], 30.0)
        self.assertEqual(self.raw(P.SPELL_SHADOW_ARTILLERY, "Targets"), 64)
        # Family 0 and no class bit: no warlock or hunter modifier; a ranged weapon spell by its subclass mask.
        self.assertEqual(self.raw(P.SPELL_SHADOW_ARTILLERY, "SpellClassSet"), 0)
        for word in "123":
            self.assertFalse(self.raw(P.SPELL_SHADOW_ARTILLERY, f"SpellClassMask_{word}"))
        self.assertTrue(self.raw(P.SPELL_SHADOW_ARTILLERY, "EquippedItemSubclass") & RANGED_MASK)
        self.assertEqual(self.raw(P.SPELL_SHADOW_ARTILLERY, "DefenseType"), DEFENSE_RANGED)
        (bonus,) = self.reg.spell_bonus_data
        self.assertEqual(bonus["id"], P.SPELL_SHADOW_ARTILLERY)
        self.assertEqual((bonus["direct_bonus"], bonus["dot_bonus"]), (0.0, 0.0))

    def test_the_falloff_text_matches_the_rule(self):
        self.assertEqual([P.falloff_pct(n) for n in (1, 2, 3, 5)], [100, 80, 67, 50])
        header = HEADER.read_text()
        self.assertIn(f"FALLOFF_PCT_PER_ENEMY = {P.ARTILLERY_FALLOFF_PCT};", header)
        self.assertIn(f"MANA_RESTORE_PCT = {P.ARTILLERY_MANA_PCT};", header)
        self.assertIn(f"SHELLS_NEEDED = {P.SHELLS_NEEDED};", header)

    def test_every_w5_taught_shot_keeps_the_swing_timers(self):
        # Review L1: a pressed spell with InterruptFlags and no DO_NOT_RESET_COMBAT_TIMERS resets Auto Shot and the
        # melee swing (Spell::_cast). Every spell a W5 enchant teaches is pressed between Auto Shots.
        import importlib
        import pkgutil
        from lib import mystic_enchants_w5
        checked = []
        for module in pkgutil.iter_modules(mystic_enchants_w5.__path__):
            package = importlib.import_module(f"lib.mystic_enchants_w5.{module.name}")
            if not package.ADDED_SPELLS:
                continue
            reg = registry.load_class_file(
                TOOL_ROOT / "source" / "world" / f"mystic_enchants_{module.name}.py", ids_cfg=IDS)
            spells = {s["id"]: s for s in reg.spells}
            for added in package.ADDED_SPELLS:
                attrs2 = spells[added.spell]["raw_overrides"].get("AttributesEx2", 0)
                self.assertTrue(attrs2 & ATTR2_DO_NOT_RESET_COMBAT_TIMERS, (module.name, added.spell))
                checked.append(added.spell)
        self.assertIn(P.SPELL_SHADOW_ARTILLERY, checked)
        self.assertGreaterEqual(len(checked), 5)

    def test_the_shells_stack_to_three_and_are_never_saved(self):
        self.assertEqual(self.raw(P.SPELL_SHADOW_SHELLS, "CumulativeAura"), P.SHELLS_MAX)
        self.assertEqual(P.SHELLS_MAX, P.SHELLS_NEEDED)
        self.assertEqual(self.spells[P.SPELL_SHADOW_SHELLS]["duration_ms"], 30000)
        saved = {row["spell_id"] for row in self.reg.custom_attrs}
        self.assertIn(P.SPELL_SHADOW_SHELLS, saved)

    def test_the_twins_count_as_their_originals(self):
        added = {a.spell: a for a in P.ADDED_SPELLS}
        self.assertEqual(added[P.SPELL_SHADOW_ARROW], T.taught_spell(60, P.SPELL_SHADOW_ARROW, 9, P.CORRUPTION))
        self.assertEqual(added[P.SPELL_BLOOD_ARROW], T.taught_spell(60, P.SPELL_BLOOD_ARROW, 9, P.DRAIN_LIFE))
        self.assertEqual(added[P.SPELL_SHADOW_ARTILLERY], T.taught_spell(60, P.SPELL_SHADOW_ARTILLERY, 9))
        lines = {(row["spell_id"], row["skill_line"]) for row in self.reg.skill_line_abilities}
        for spell_id in (P.SPELL_SHADOW_ARROW, P.SPELL_BLOOD_ARROW, P.SPELL_SHADOW_ARTILLERY):
            self.assertIn((spell_id, 355), lines)       # warlock Affliction

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {
            (P.SPELL_SHADOW_ARROW, "spell_warl_corruption_affliction"),
            (P.SPELL_SHADOW_ARROW, "spell_custom_dark_ranger_taught"),
            (P.SPELL_BLOOD_ARROW, "spell_warl_drain_life_affliction"),
            (P.SPELL_BLOOD_ARROW, "spell_custom_dark_ranger_taught"),
            (P.SPELL_SHADOW_ARTILLERY, "spell_custom_shadow_artillery"),
            (FIRST, "spell_custom_dark_ranger_enchant"),
        })
        text = SCRIPT.read_text()
        for name in ("spell_custom_dark_ranger_enchant", "spell_custom_dark_ranger_taught",
                     "spell_custom_shadow_artillery"):
            self.assertIn(f"RegisterSpellScript({name});", text)

    def test_no_proc_rows_and_no_spell_modifiers(self):
        self.assertFalse(self.reg.spell_procs)
        for spell_id in self.spells:
            for slot in "ABC":
                for word in "123":
                    self.assertFalse(self.raw(spell_id, f"EffectSpellClassMask{slot}_{word}"), spell_id)

    def test_the_clauses_key_ability_first(self):
        (enchant,) = P.ENCHANTS
        arrow, blood, artillery = enchant.clauses
        self.assertEqual(arrow.requires, T.all_of(P.CORRUPTION))
        self.assertEqual(blood.requires, T.all_of(P.DRAIN_LIFE))
        self.assertEqual(artillery.requires, T.all_of(T.any_of(P.CORRUPTION, P.DRAIN_LIFE)))
        self.assertRegex(HEADER.read_text(), r"CLAUSE_SHADOW_ARROW = 1,[\s\S]*CLAUSE_BLOOD_ARROW\s*= 2,[\s\S]*"
                                             r"CLAUSE_ARTILLERY\s*= 3,")
        # The tooltips of the taught shots say which weapons they need.
        for spell_id in (P.SPELL_SHADOW_ARROW, P.SPELL_BLOOD_ARROW, P.SPELL_SHADOW_ARTILLERY):
            self.assertIn(P.WEAPONS, self.raw(spell_id, "Description_Lang_enUS"), spell_id)

    def test_the_icons(self):
        icons = [self.spells[s]["spell_icon_id"] for s in range(FIRST, FIRST + 5)]
        self.assertEqual(len(set(icons)), 5)
        for icon in icons:
            self.assertNotIn(icon, (ICE_LANCE_ICON, self.corruption["spell_icon_id"],
                                    self.drain_life["spell_icon_id"], 1))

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
                self.assertNotIn("|", text)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])


if __name__ == "__main__":
    unittest.main()
