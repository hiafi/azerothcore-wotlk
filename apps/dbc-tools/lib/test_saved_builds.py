"""
Classless UI H5 saved builds: the "Change Build" swap cast (source/world/saved_builds.py) as generate.py loads it. The
core names the id (custom_saved_builds.cpp SPELL_CHANGE_BUILD) and binds the script by name, so both are pinned here,
with the parts of stock Activate Secondary Spec 63644 the copy keeps (H5-BUILD-SPEC.md "The spell").
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import scope, source  # noqa: E402
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
SOURCE = TOOL_ROOT / "source" / "world" / "saved_builds.py"

SCRIPT_EFFECT = 77
TALENT_SPEC_SELECT = 162
TARGET_UNIT_CASTER = 1
ATTR0_DO_NOT_DISPLAY = 0x00000080
ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL = 0x10000000
ATTR1_IS_CHANNELED = 0x00000004
ATTR4_NOT_IN_ARENA = 0x00010000


class ChangeBuildSpellTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = registry.load_class_file(SOURCE, ids_cfg=IDS)
        (cls.spell,) = reg.spells
        cls.scripts = list(reg.spell_script_names)

    def test_id_is_the_core_constant_inside_its_reservation(self):
        self.assertEqual(self.spell["id"], 222210)  # custom_saved_builds.cpp SPELL_CHANGE_BUILD
        block = IDS["reservations"]["saved_builds"]["spell"]
        self.assertTrue(block["start"] <= self.spell["id"] <= block["end"])

    def test_the_effect_is_a_script_effect_on_self_never_spec_select(self):
        effect = self.spell["effect1"]
        self.assertEqual(effect["type"], SCRIPT_EFFECT)
        self.assertNotEqual(effect["type"], TALENT_SPEC_SELECT)
        self.assertEqual(effect["implicit_target_a"], TARGET_UNIT_CASTER)
        self.assertIsNone(self.spell["effect2"])
        self.assertIsNone(self.spell["effect3"])
        self.assertEqual(self.spell["range_yards"], "self")

    def test_it_keeps_63644s_cast_look_and_rules(self):
        raw = self.spell["raw_overrides"]
        self.assertEqual(raw["CastingTimeIndex"], 6)  # 5 s, H5 ruling 164A
        self.assertEqual(self.spell["cast_time_ms"], 5000)
        self.assertEqual(raw["InterruptFlags"], 0xF)
        self.assertEqual(raw["SpellVisualID_1"], 12369)
        self.assertEqual(self.spell["spell_icon_id"], 2970)
        self.assertTrue(self.spell["attributes"] & ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL)
        self.assertTrue(self.spell["attributes"] & ATTR0_DO_NOT_DISPLAY)

    def test_it_is_a_plain_cast_allowed_in_the_arena_waiting_room(self):
        raw = self.spell["raw_overrides"]
        self.assertFalse(raw.get("AttributesEx", 0) & ATTR1_IS_CHANNELED)
        self.assertFalse(raw.get("AttributesEx4", 0) & ATTR4_NOT_IN_ARENA)  # H5 ruling 167A, checked by the script

    def test_the_spell_script_is_bound(self):
        self.assertEqual([(row["spell_id"], row["ScriptName"]) for row in self.scripts],
                         [(222210, "spell_custom_change_build")])

    def test_the_saved_builds_scope_owns_the_file(self):
        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("saved_builds", scopes.names())
        self.assertEqual(scopes.source_scope("world/saved_builds.py"), "saved_builds")
        self.assertIn("saved_builds", scope.scope_reservations(scopes, IDS)["saved_builds"])


if __name__ == "__main__":
    unittest.main()
