"""
Classless enchants W7 WP1, the shared self-heal: `mystic_enchants_kit.self_heal`, the combat log row (the C++ side is
`src/server/game/Entities/Player/EnchantSelfHeal.h`).
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import source  # noqa: E402
from lib.dsl import EffectType, registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
HEAL_ID = 228199     # the last id of reservations.mystic_enchants_3: a scratch declaration only


class SelfHealTest(unittest.TestCase):
    def test_a_plain_row_that_nothing_modifies(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "heal_probe.py"
            path.write_text("from lib import mystic_enchants_kit as kit\n"
                            f"kit.self_heal({HEAL_ID}, 'Probe', 'Healed by your damage.')\n", encoding="utf-8")
            reg = registry.load_class_file(path, ids_cfg=IDS)
        (row,) = reg.spells
        raw = row["raw_overrides"]
        self.assertEqual([int(e.type) for e in row["_spell"].effects], [int(EffectType.DUMMY)])
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertFalse(raw.get("DefenseType", 0))
        self.assertFalse(raw.get("AttributesEx", 0))    # NO_THREAT would drop the heal's threat
        self.assertEqual((list(reg.spell_procs), list(reg.spell_script_names)), ([], []))


if __name__ == "__main__":
    unittest.main()
