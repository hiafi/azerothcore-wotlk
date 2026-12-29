"""
Classless enchants W8 WP1, the shared heal-from-damage helper: `mystic_enchants_kit.ally_heal` and `ally_hot` (the C++
side is `src/server/game/Entities/Player/EnchantAllyHeal.h`).
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import AuraType, EffectType, registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
PROBE_ID = 228199     # the last id of reservations.mystic_enchants_3: a scratch declaration only


def load(call: str):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "ally_heal_probe.py"
        path.write_text(f"from lib import mystic_enchants_kit as kit\nkit.{call}\n", encoding="utf-8")
        return registry.load_class_file(path, ids_cfg=IDS)


class AllyHealTest(unittest.TestCase):
    def test_the_instant_row_is_plain(self):
        reg = load(f"ally_heal({PROBE_ID}, 'Probe', 'Healed by damage.')")
        (row,) = reg.spells
        self.assertEqual([int(e.type) for e in row["_spell"].effects], [int(EffectType.DUMMY)])
        self.assertEqual(row["raw_overrides"]["SpellClassSet"], 0)
        self.assertFalse(row["raw_overrides"].get("AttributesEx", 0))    # NO_THREAT would drop the heal's threat
        self.assertEqual((list(reg.spell_procs), list(reg.spell_script_names)), ([], []))

    def test_the_heal_over_time_is_a_scripted_dummy(self):
        reg = load(f"ally_hot({PROBE_ID}, 'Probe', 'Healing.', duration_ms=6000)")
        (row,) = reg.spells
        (effect,) = row["_spell"].effects
        raw = row["raw_overrides"]
        # Not PERIODIC_HEAL: haste, critical strikes and heal procs would reach the ticks.
        self.assertEqual((int(effect.type), int(effect.apply_aura)),
                         (int(EffectType.APPLY_AURA), int(AuraType.PERIODIC_DUMMY)))
        self.assertEqual((effect.amplitude, effect.implicit_target_a), (1000, kit.TARGET_UNIT_TARGET_ALLY))
        self.assertEqual((effect.sp_potency, effect.ap_potency), (0.0, 0.0))
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertFalse(raw.get("AttributesEx", 0))
        self.assertTrue(raw["AttributesEx2"] & kit.ATTR2_IGNORE_LINE_OF_SIGHT)
        self.assertTrue(raw["AttributesEx3"] & kit.ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertIn(kit.ALLY_HOT_SCRIPT, str(list(reg.spell_script_names)))
        self.assertEqual(list(reg.spell_procs), [])

    def test_the_duration_is_whole_ticks(self):
        with self.assertRaises(ValueError):
            load(f"ally_hot({PROBE_ID}, 'Probe', 'x', duration_ms=2500)")

    def test_the_script_exists(self):
        scripts = TOOL_ROOT.parents[1] / "src" / "server" / "scripts" / "Custom"
        self.assertIn(f"RegisterSpellScript({kit.ALLY_HOT_SCRIPT});",
                      (scripts / "custom_enchant_ally_heal.cpp").read_text(encoding="utf-8"))
        self.assertIn("    AddSC_custom_enchant_ally_heal();",
                      (scripts / "custom_script_loader.cpp").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
