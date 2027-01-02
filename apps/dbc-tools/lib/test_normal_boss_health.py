"""The below-60 normal boss health scale (lib/normal_boss_health.py)."""

import re
import unittest
from pathlib import Path

from lib import normal_boss_health as nbh

KIT = Path(__file__).resolve().parents[3] / "modules/mod-dungeon-bosses/src/Kit/DungeonKitNormalHealth.h"


class NormalBossHealthTest(unittest.TestCase):
    def test_scales_bosses_once_and_nothing_else(self):
        rows = {
            "creature_template_edits": [
                {"entry": 1, "HealthModifier": 100.0, "_update_columns": ("HealthModifier",)},
                {"entry": 3, "HealthModifier": 5.0, "_update_columns": ("HealthModifier",)},
            ],
            "creature_templates": [{"entry": 2, "HealthModifier": 10.0}],
        }
        for _ in range(2):
            self.assertEqual(nbh.apply(rows, 0.6, {36: (1, 2)}), [])
            self.assertEqual([r["HealthModifier"] for r in rows["creature_template_edits"]], [60.0, 5.0])
            self.assertEqual(rows["creature_templates"][0]["HealthModifier"], 6.0)

    def test_undeclared_boss_is_an_error(self):
        edit = {"entry": 1, "ScriptName": "boss_x", "_update_columns": ("ScriptName",)}
        errors = nbh.apply({"creature_template_edits": [edit]}, 0.6, {36: (1,)})
        self.assertEqual(len(errors), 1)
        self.assertNotIn("HealthModifier", edit)

    def test_level_60_dungeons_are_out_and_no_entry_repeats(self):
        self.assertFalse({229, 230, 289, 329, 429} & set(nbh.BOSSES))
        entries = [e for group in nbh.BOSSES.values() for e in group]
        self.assertEqual(len(entries), len(set(entries)))

    def test_the_kit_holds_the_same_scale(self):
        pct = int(re.search(r"kNormalBossHealthPct = (\d+);", KIT.read_text()).group(1))
        self.assertEqual(pct, round(nbh.HEALTH_SCALE * 100))


if __name__ == "__main__":
    unittest.main()
