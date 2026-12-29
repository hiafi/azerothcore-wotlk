"""
Classless enchants W7 WP1, the bear gate: `mystic_enchants_kit.bear_gate` (the C++ side is
`src/server/game/Entities/Player/EnchantBearGate.h`; the bindings on the two forms are in
`lib/test_mystic_enchants.py`).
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
CORE = TOOL_ROOT.parents[1]
AURA_ID = 228199     # the last id of reservations.mystic_enchants_3: a scratch declaration only


class BearGateTest(unittest.TestCase):
    def test_the_enchant_aura_is_bound(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "bear_probe.py"
            path.write_text("from lib import mystic_enchants_kit as kit\n"
                            f"kit.bear_gate(kit.enchant_aura({AURA_ID}, 'Probe', 'x'))\n", encoding="utf-8")
            reg = registry.load_class_file(path, ids_cfg=IDS)
        (row,) = reg.spell_script_names
        self.assertEqual((row["spell_id"], row["ScriptName"]), (AURA_ID, kit.BEAR_GATE_SCRIPT))

    def test_both_scripts_are_registered(self):
        scripts = CORE / "src/server/scripts/Custom"
        cpp = (scripts / "custom_enchant_bear_gate.cpp").read_text(encoding="utf-8")
        for name in (kit.BEAR_GATE_SCRIPT, kit.BEAR_GATE_FORM_SCRIPT):
            self.assertIn(f"RegisterSpellScript({name})", cpp)
        self.assertIn("    AddSC_custom_enchant_bear_gate();",
                      (scripts / "custom_script_loader.cpp").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
