"""
Classless enchants W6, Lava Sweep: the spells `source/world/mystic_enchants_lava_sweep.py` declares, the definition
`lib/mystic_enchants_w6/lava_sweep.py`, what Lava Sweep must share with Lava Lash 60103 (`source/classes/shaman/`), the
bits it must carry and must not, and the server side it names (`EnchantLavaSweep.h`, the script, the core hooks). The
rules every enchant keeps are `lib/test_mystic_enchants.py`.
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
from lib.mystic_enchants_w5 import fire_watch as FW  # noqa: E402
from lib.mystic_enchants_w6 import lava_sweep as P  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "mystic_enchants_lava_sweep.py"
CLASSES = TOOL_ROOT / "source" / "classes"
HEADER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "EnchantLavaSweep.h"
SCRIPT = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_lava_sweep.cpp"
PLAYER = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Player" / "Player.cpp"
SHAMAN_SHARED = REPO_ROOT / "src" / "server" / "scripts" / "Spells" / "spell_shaman_shared.cpp"
MOLTEN_LASH = REPO_ROOT / "src" / "server" / "scripts" / "Custom" / "custom_enchant_amp_lava_lash.cpp"
SPELL_ICON_DBC = Path("/home/plex/wow_server/azerothcore-wotlk/apps/dbc-tools/var/model-visual-dbc/DBFilesClient/"
                      "SpellIcon.dbc")
FIRST, LAST = 227470, 227489

FIRE = 4
FAMILY_SHAMAN = 11
FLAMETONGUE = 8024
WEAPON_PERCENT_DAMAGE = 31
TARGET_UNIT_CONE_ENEMY_104 = 104
TARGET_FLAG_UNIT_ENEMY = 0x80
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_REQUIRES_OFF_HAND = 0x1000000
ATTR3_REQUIRES_MAIN_HAND = 0x400
ANY_MELEE_WEAPON = 173555
LAVA_LASH_BIT, FLAMETONGUE_BIT = 0x4, 0x80      # SpellClassMask_3
ICE_LANCE_ICON = 186
LINE_SHAMAN_ENHANCEMENT, LINE_HERO_SHAMAN_MASK = 373, 512
LIVE = spell_tables.dsl_live_data(
    state.load_stock_rows(dbcfmt.TALENT), spell_tables.load_live_item_template_rows,
    lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
    lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY))


def masks(entry: dict, prefix: str = "SpellClassMask_") -> tuple[int, int, int]:
    return tuple(int(entry["raw_overrides"].get(f"{prefix}{word}", 0)) for word in (1, 2, 3))


class LavaSweepTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}
        cls.scripts = {(row["spell_id"], row["ScriptName"]) for row in cls.reg.spell_script_names}
        cls.shaman = {s["id"]: s for s in registry.load_class_package(
            CLASSES / "shaman", ids_cfg=IDS, trainer_index=id_blocks._AnyTrainer(),
            existing_group_ids=id_blocks._AnySet(), existing_creature_rows=id_blocks._AnyRows(), shapeshift_index={},
            live_data=LIVE, creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS).spells}
        cls.lava = cls.shaman[P.LAVA_LASH]
        cls.sweep = cls.spells[P.SPELL_LAVA_SWEEP]

    def raw(self, spell: dict, column: str):
        return spell["raw_overrides"].get(column, 0)

    def test_the_ids(self):
        (enchant,) = P.ENCHANTS
        self.assertEqual((enchant.id, enchant.aura, enchant.item), (71, FIRST, 79269))
        self.assertEqual((P.SPELL_LAVA_SWEEP_AURA, P.SPELL_LAVA_SWEEP), (FIRST, FIRST + 1))
        header = HEADER.read_text()
        self.assertIn(f"SPELL_LAVA_SWEEP_AURA   = {P.SPELL_LAVA_SWEEP_AURA},", header)
        self.assertIn(f"SPELL_LAVA_SWEEP        = {P.SPELL_LAVA_SWEEP},", header)
        self.assertIn(f"SPELL_LAVA_LASH         = {P.LAVA_LASH},", header)

    def test_every_spell_is_in_the_block(self):
        self.assertEqual(sorted(self.spells), [FIRST, FIRST + 1])
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_lava_sweep_is_lava_lash_with_the_main_hand(self):
        for column in ("school", "attributes", "cast_time_ms", "cooldown_ms", "category_cooldown_ms", "mana_cost",
                       "mana_cost_pct", "range_yards"):
            self.assertEqual(self.sweep[column], self.lava[column], column)
        self.assertEqual(self.sweep["school"], FIRE)
        for column in ("AttributesEx", "DefenseType", "PreventionType", "EquippedItemClass", "EquippedItemSubclass",
                       "FacingCasterFlags", "RangeIndex", "SpellClassSet", "SpellLevel", "SpellPriority",
                       "StartRecoveryCategory", "StartRecoveryTime"):
            self.assertEqual(self.raw(self.sweep, column), self.raw(self.lava, column), column)
        self.assertEqual(self.raw(self.sweep, "EquippedItemSubclass"), ANY_MELEE_WEAPON)
        # The main hand, any melee weapon: none of Lava Lash's off-hand requirement.
        self.assertTrue(self.raw(self.lava, "AttributesEx3") & ATTR3_REQUIRES_OFF_HAND)
        self.assertEqual(self.raw(self.sweep, "AttributesEx3"), ATTR3_REQUIRES_MAIN_HAND)
        self.assertEqual(self.raw(self.sweep, "EquippedItemInvTypes"), 0)
        self.assertTrue(self.raw(self.sweep, "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS)
        # Its own cooldown length, no category: the core mirrors it onto Lava Lash.
        self.assertEqual(self.raw(self.sweep, "Category"), 0)
        self.assertEqual(self.sweep["cooldown_ms"], P.COOLDOWN_MS)

    def test_the_cone(self):
        effect = self.sweep["effect1"]
        self.assertEqual(effect["type"], WEAPON_PERCENT_DAMAGE)
        self.assertEqual(effect["base_points"] + 1, P.MAIN_TARGET_WEAPON_PCT)
        self.assertEqual(effect["implicit_target_a"], TARGET_UNIT_CONE_ENEMY_104)
        self.assertEqual(effect["radius_yards"], P.CONE_RADIUS_YARDS)
        self.assertIsNone(self.sweep.get("effect2"))
        # An explicit enemy target: range, facing and the main target.
        self.assertEqual(self.raw(self.sweep, "Targets"), TARGET_FLAG_UNIT_ENEMY)
        self.assertEqual(self.raw(self.sweep, "MaxTargets"), 0)
        self.assertEqual((P.MAIN_TARGET_WEAPON_PCT, P.OTHERS_WEAPON_PCT), (200, 100))

    def test_the_aura_holds_the_numbers(self):
        aura = self.spells[P.SPELL_LAVA_SWEEP_AURA]
        values = [aura[f"effect{i}"]["base_points"] + 1 for i in (1, 2, 3)]
        self.assertEqual(values, [P.OTHERS_WEAPON_PCT, P.FLAMETONGUE_BONUS_PCT, P.ONE_HANDER_BONUS_PCT])
        self.assertEqual((P.FLAMETONGUE_BONUS_PCT, P.ONE_HANDER_BONUS_PCT), (50, 25))
        script = SCRIPT.read_text()
        for effect in ("EFFECT_0", "EFFECT_1", "EFFECT_2"):
            self.assertIn(f"GetAuraEffect(SPELL_LAVA_SWEEP_AURA, {effect})", script)

    def test_it_carries_lava_lashs_bit_and_not_flametongues(self):
        self.assertEqual(masks(self.sweep), (0, 0, LAVA_LASH_BIT))
        self.assertEqual(masks(self.lava), (0, 0, LAVA_LASH_BIT | FLAMETONGUE_BIT))
        flametongue = masks(self.shaman[FLAMETONGUE], "EffectSpellClassMaskA_")
        self.assertFalse(any(a & b for a, b in zip(flametongue, masks(self.sweep))))

    def test_no_new_bit_and_no_modifier(self):
        for spell in self.spells.values():
            for column, value in spell["raw_overrides"].items():
                if column.startswith("EffectSpellClassMask"):
                    self.assertEqual(value, 0, (spell["id"], column))
        self.assertEqual(list(self.reg.spell_procs), [])

    def test_the_bindings(self):
        self.assertEqual(self.scripts, {(P.SPELL_LAVA_SWEEP, "spell_sha_stoneskin_grant"),
                                        (P.SPELL_LAVA_SWEEP, "spell_custom_lava_sweep")})
        self.assertEqual(set(re.findall(r"RegisterSpellScript\((\w+)\);", SCRIPT.read_text())),
                         {"spell_custom_lava_sweep"})
        # Fire Watch's charge (a second binding through its list).
        self.assertIn(P.SPELL_LAVA_SWEEP, FW.LAVA_LASH_SPELLS)

    def test_the_core_hooks(self):
        self.assertIn("MysticEnchants::LavaSweep::OnCooldownStarted(this, spellInfo, itemId, recTime + "
                      "cooldownHasteDeltaMs);", PLAYER.read_text())
        self.assertIn("MysticEnchants::LavaSweep::OnLavaLashReset(player);", SHAMAN_SHARED.read_text())
        self.assertIn("MysticEnchants::LavaSweep::OnLashCooldownCut(", MOLTEN_LASH.read_text())

    def test_the_tab_rows(self):
        rows = {(r["skill_line"], r["class_mask"]) for r in self.reg.skill_line_abilities
                if r["spell_id"] == P.SPELL_LAVA_SWEEP}
        self.assertEqual(rows, {(LINE_SHAMAN_ENHANCEMENT, 64), (1007, LINE_HERO_SHAMAN_MASK)})

    def test_the_taught_spell(self):
        (added,) = P.ADDED_SPELLS
        self.assertEqual((added.spell, added.original, added.taught, added.class_id),
                         (P.SPELL_LAVA_SWEEP, P.LAVA_LASH, True, P.SHAMAN))

    def test_the_clause(self):
        (enchant,) = P.ENCHANTS
        (clause,) = enchant.clauses
        self.assertEqual(clause.requires, T.all_of(P.LAVA_LASH))
        self.assertLessEqual(len(clause.text), 550)
        self.assertNotIn("Requires", clause.text)
        for part in ("Counts as Lava Lash", "shares its cooldown", "any melee weapon", "no off-hand weapon",
                     "main-hand"):
            self.assertIn(part, clause.text)
        description = self.raw(self.sweep, "Description_Lang_enUS")
        for part in ("Counts as Lava Lash", "any melee weapon", "no off-hand weapon", "shared with Lava Lash"):
            self.assertIn(part, description)

    def test_the_texts_fit_and_use_us_spelling(self):
        for spell in self.spells.values():
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                text = self.raw(spell, column) or ""
                self.assertLessEqual(len(text), 550 if column.startswith("Aura") else 10000, (spell["id"], column))
                self.assertIsNone(re.search(r"colour|armour|defence", text, re.I), spell["id"])

    def test_the_icons(self):
        self.assertEqual(self.sweep["spell_icon_id"], P.ICON)
        self.assertNotIn(P.ICON, (ICE_LANCE_ICON, self.lava["spell_icon_id"], 1))

    @unittest.skipUnless(SPELL_ICON_DBC.exists(), "the full SpellIcon.dbc is in the main checkout")
    def test_the_enchant_texture_is_its_icon(self):
        data = SPELL_ICON_DBC.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack("<4s4I", data[:20])
        strings = data[20 + count * size:]
        names = {}
        for index in range(count):
            icon_id, offset = struct.unpack("<2I", data[20 + index * size:28 + index * size])
            names[icon_id] = strings[offset:strings.index(b"\0", offset)].decode()
        self.assertEqual(names[P.ICON].lower(), P.TEXTURE.lower())
        self.assertEqual(self.spells[FIRST]["spell_icon_id"], P.ICON)

    def test_lints(self):
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])


if __name__ == "__main__":
    unittest.main()
