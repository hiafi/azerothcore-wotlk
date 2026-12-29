"""
Classless enchants W7, Stormhammer: the spells `source/world/mystic_enchants_stormhammer.py` declares and the
definition `lib/mystic_enchants_w7/stormhammer.py`. The rules every enchant keeps are `lib/test_mystic_enchants.py`.
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, gcd_haste, lint, source, spell_tables, state  # noqa: E402
from lib import mystic_enchants_types as T  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import AuraType, SpellModOp, registry  # noqa: E402
from lib.mystic_enchants_w7 import stormhammer as P  # noqa: E402

REPO_ROOT = TOOL_ROOT.parent.parent
CORE = REPO_ROOT / "src" / "server"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_stormhammer.py"
WARRIOR_CLASS = TOOL_ROOT / "source" / "classes" / "warrior"
HEADER = CORE / "game" / "Entities" / "Player" / "EnchantStormhammer.h"
SCRIPT = CORE / "scripts" / "Custom" / "custom_enchant_stormhammer.cpp"
FIRST, LAST = 227700, 227719
FAMILY_SHAMAN = 11
ATTR0_IS_ABILITY, ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x10, 0x20000
SCHOOL_DAMAGE, DEFENSE_MAGIC, NATURE = 2, 1, 8
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def words(entry: dict, prefix: str = "SpellClassMask_") -> tuple[int, int, int]:
    return tuple(int(entry["raw_overrides"].get(f"{prefix}{n}", 0)) for n in (1, 2, 3))


class StormhammerTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.hammer = cls.spells[P.SPELL_STORMHAMMER]
        cls.window = cls.spells[P.SPELL_CHARGED_AIR]
        warrior = registry.load_class_package(
            WARRIOR_CLASS, ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(), shapeshift_index={},
            live_data=LIVE, creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        cls.blow = next(s for s in warrior.spells if s["id"] == P.CONCUSSION_BLOW)

    def raw(self, spell: dict, column: str):
        return spell["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (75, FIRST, 79288))
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1, FIRST + 2])
        self.assertLessEqual(max(self.spells), LAST)
        header = HEADER.read_text()
        for name, value in (("STORMHAMMER_AURA", P.SPELL_STORMHAMMER_AURA), ("CHARGED_AIR", P.SPELL_CHARGED_AIR),
                            ("STORMHAMMER", P.SPELL_STORMHAMMER)):
            self.assertRegex(header, rf"SPELL_{name}\s+= {value},")

    def test_the_window(self):
        effect = self.window["_spell"].effects[0]
        self.assertEqual((int(effect.apply_aura), int(effect.misc_value), effect.base_points + 1),
                         (int(AuraType.ADD_PCT_MODIFIER), int(SpellModOp.THREAT), 100))
        self.assertEqual(self.window["duration_ms"], 8000)
        self.assertEqual(self.raw(self.window, "SpellClassSet"), FAMILY_SHAMAN)
        self.assertEqual(words(self.window, "EffectSpellClassMaskA_"), (0x3, 0x10, 0))
        self.assertEqual(words(self.window), (0, 0, 0))

    def test_the_window_is_the_only_modifier(self):
        for spell_id in (P.SPELL_STORMHAMMER_AURA, P.SPELL_STORMHAMMER):
            for letter in "ABC":
                self.assertEqual(words(self.spells[spell_id], f"EffectSpellClassMask{letter}_"), (0, 0, 0), spell_id)
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_the_hammer_is_concussion_blow_thrown(self):
        for column in ("attributes", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "power_type", "mana_cost",
                       "mana_cost_pct"):
            self.assertEqual(self.hammer[column], self.blow[column], column)
        for column in ("AttributesEx", "AttributesEx3", "EquippedItemClass", "EquippedItemSubclass",
                       "FacingCasterFlags", "PreventionType", "SpellClassSet", "SpellClassMask_1", "SpellClassMask_2",
                       "SpellClassMask_3", "SpellLevel", "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.raw(self.hammer, column), self.raw(self.blow, column), column)
        self.assertEqual(words(self.hammer), (0x4000000, 0, 0x8))
        self.assertEqual((self.hammer["school"], self.hammer["range_yards"]), (NATURE, 30.0))
        self.assertEqual(self.raw(self.hammer, "DefenseType"), DEFENSE_MAGIC)
        self.assertGreater(self.raw(self.hammer, "Speed"), 0)
        self.assertTrue(self.raw(self.hammer, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)

    def test_the_hammers_cooldown_is_its_own(self):
        # User ruling 2026-12-28: neither button starts, changes or resets the other's cooldown.
        self.assertEqual((self.hammer["cooldown_ms"], self.hammer["category_cooldown_ms"]), (30000, 0))
        for spell in (self.hammer, self.blow):
            self.assertFalse(spell.get("category"), spell["id"])
            self.assertFalse(self.raw(spell, "Category"), spell["id"])
        for name in ("Player.cpp", "EnchantLavaSweep.cpp"):     # where a shared cooldown would be mirrored
            self.assertNotIn("Stormhammer", (CORE / "game" / "Entities" / "Player" / name).read_text(), name)
        for spell in self.spells.values():
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                self.assertNotRegex(self.raw(spell, column) or "", r"(?i)shares? its cooldown", spell["id"])

    def test_the_hammer_only_deals_damage(self):
        self.assertEqual(self.hammer["effect1"]["type"], SCHOOL_DAMAGE)
        self.assertIsNone(self.hammer.get("effect2"))
        effect = self.hammer["_spell"].effects[0]
        self.assertEqual((effect.ap_potency, effect.sp_potency), (60.0, 15.0))

    def test_its_gcd_is_hasted_once(self):
        # An ability in the core's eyes, so only 201560 hastes it, like Concussion Blow: no EXCLUDE entry.
        self.assertTrue(self.hammer["attributes"] & ATTR0_IS_ABILITY)
        row = {"Attributes": self.hammer["attributes"], **self.hammer["raw_overrides"]}
        self.assertTrue(gcd_haste.skipped_by_core_haste(row))
        self.assertFalse(gcd_haste.hasted_by_core(row))
        self.assertNotIn(P.SPELL_STORMHAMMER, gcd_haste.load_policy().exclude)

    def test_the_threat_row(self):
        (row,) = self.reg.spell_threats
        self.assertEqual((row["entry"], row["flatMod"], row["pctMod"], row["apPctMod"]),
                         (P.SPELL_STORMHAMMER, 0, 2.0, 0.0))

    def test_the_bindings(self):
        bound = {(row["spell_id"], row["ScriptName"]) for row in self.reg.spell_script_names}
        self.assertEqual(bound, {(P.SPELL_STORMHAMMER_AURA, "spell_custom_stormhammer_enchant"),
                                 (P.THUNDER_CLAP, "spell_custom_stormhammer_thunder_clap"),
                                 (P.SPELL_STORMHAMMER, "spell_custom_stormhammer")})
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text())), {n for _, n in bound})

    def test_the_taught_spell(self):
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.original, added.taught, added.class_id),
                         (P.SPELL_STORMHAMMER, P.CONCUSSION_BLOW, True, P.WARRIOR))
        rows = {(r["skill_line"], r["class_mask"]) for r in self.reg.skill_line_abilities
                if r["spell_id"] == P.SPELL_STORMHAMMER}
        self.assertEqual(rows, {(257, 1), (1001, 512)})

    def test_the_clauses(self):
        (enchant,) = P.ENCHANTS
        window, hammer = enchant.clauses
        self.assertEqual(window.requires, T.all_of(
            P.THUNDER_CLAP, T.any_of(P.LIGHTNING_BOLT, P.CHAIN_LIGHTNING, P.STORMSTRIKE)))
        self.assertEqual(hammer.requires, T.all_of(P.CONCUSSION_BLOW))
        for part in ("Counts as Concussion Blow", "its own cooldown", "melee weapon", "does not stun"):
            self.assertIn(part, hammer.text)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
