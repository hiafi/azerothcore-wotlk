"""
Classless enchants W7 WP1, the shared "you blocked" hook: `mystic_enchants_kit.block_hook` (the C++ side is
`src/server/game/Entities/Player/EnchantBlockHook.h`).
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


class BlockHookTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "block_probe.py"
            path.write_text("from lib import mystic_enchants_kit as kit\n"
                            f"kit.block_hook(kit.enchant_aura({AURA_ID}, 'Probe', 'x'))\n", encoding="utf-8")
            cls.reg = registry.load_class_file(path, ids_cfg=IDS)

    def test_any_block_once_per_second(self):
        (row,) = self.reg.spell_procs
        self.assertEqual((row["SpellId"], row["ProcFlags"], row["HitMask"], row["Chance"], row["Cooldown"]),
                         (AURA_ID, 0x2A8, 0x40, 100.0, 1000))
        # The loader refuses a phase on taken flags; triggered enemy spells stay out, as for Holy Shield.
        self.assertEqual((row["SpellPhaseMask"], row["AttributesMask"], row["SpellFamilyName"]), (0, 0, 0))

    def test_bound_to_the_registered_script(self):
        (row,) = self.reg.spell_script_names
        self.assertEqual((row["spell_id"], row["ScriptName"]), (AURA_ID, kit.BLOCK_HOOK_SCRIPT))
        scripts = CORE / "src/server/scripts/Custom"
        self.assertIn(f"RegisterSpellScript({kit.BLOCK_HOOK_SCRIPT})",
                      (scripts / "custom_enchant_block_hook.cpp").read_text(encoding="utf-8"))
        self.assertIn("    AddSC_custom_enchant_block_hook();",
                      (scripts / "custom_script_loader.cpp").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
