"""
Classless enchants W10 WP1, spell charges with a recharge timer: `mystic_enchants_kit.charges` and `recharge` (the C++
side is `src/server/game/Entities/Player/EnchantCharges.h`).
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
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CHARGES_ID, TIMER_ID = 228598, 228599    # the last ids of reservations.mystic_enchants_4: scratch declarations only


def _load(maximum: int):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "charges_probe.py"
        path.write_text("from lib import mystic_enchants_kit as kit\n"
                        f"kit.charges({CHARGES_ID}, 'Probe', 'Ready.', maximum={maximum})\n"
                        f"kit.recharge({TIMER_ID}, 'Probe Recharge', 'Recharging.', charges_spell={CHARGES_ID}, "
                        "duration_ms=6000)\n", encoding="utf-8")
        return registry.load_class_file(path, ids_cfg=IDS)


class ChargesTest(unittest.TestCase):
    def test_the_two_rows(self):
        reg = _load(2)
        charges, timer = sorted(reg.spells, key=lambda row: row["id"])
        self.assertEqual(charges["raw_overrides"]["CumulativeAura"], 2)
        self.assertEqual(charges["raw_overrides"]["DurationIndex"], kit.DURATION_INFINITE)
        self.assertEqual(timer["duration_ms"], 6000)
        self.assertEqual(timer["effect1"]["misc_value"], CHARGES_ID)   # the C++ finds the charges by it
        self.assertEqual([row["ScriptName"] for row in reg.spell_script_names], [kit.RECHARGE_SCRIPT])
        for row in (charges, timer):
            raw = row["raw_overrides"]
            self.assertTrue(row["attributes"] & kit.ATTR0_NO_AURA_CANCEL)
            self.assertFalse(row["attributes"] & (kit.ATTR0_PASSIVE | kit.ATTR0_DO_NOT_DISPLAY))   # visible
            self.assertTrue(raw["AttributesEx2"] & kit.ATTR2_ALLOW_DEAD_TARGET)
            self.assertTrue(raw["AttributesEx3"] & kit.ATTR3_ALLOW_AURA_WHILE_DEAD)
            self.assertEqual(raw["SpellClassSet"], 0)

    def test_one_charge_is_a_cooldown(self):
        with self.assertRaises(ValueError):
            _load(1)


if __name__ == "__main__":
    unittest.main()
