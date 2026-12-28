"""
Classless enchants W6 WP1, the shared magic hit off a melee strike: `mystic_enchants_kit.strike_hit` (the helper's row
and script binding; the C++ side is `src/server/game/Entities/Player/EnchantStrikeHit.h`).
"""

from __future__ import annotations

import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import source  # noqa: E402
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CORE = TOOL_ROOT.parents[1]
HELPER_ID = 227699   # the last id of reservations.mystic_enchants_2: a scratch declaration only, never written


class StrikeHitTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "strike_hit_probe.py"
            path.write_text(textwrap.dedent(f"""
                from lib import mystic_enchants_kit as kit
                from lib.dsl import School
                probe = kit.strike_hit({HELPER_ID}, 'Probe', School.HOLY, 40.0, spell_level=20,
                                       text='Deals {{pot1}} Holy damage.')
                cone = kit.strike_hit({HELPER_ID - 1}, 'Cone', School.NATURE, 40.0, spell_level=40, sp_share=0.0,
                                      text='Deals {{pot1}} Nature damage.')
            """), encoding="utf-8")
            cls.reg = registry.load_class_file(path, ids_cfg=IDS)
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_family_0_magic_always_hits_and_suppresses_procs(self):
        raw = self.spells[HELPER_ID]["raw_overrides"]
        self.assertEqual(raw["SpellClassSet"], 0)
        for key in ("SpellClassMask_1", "SpellClassMask_2", "SpellClassMask_3"):
            self.assertFalse(raw.get(key, 0), key)
        self.assertEqual(raw["DefenseType"], kit.DEFENSE_MAGIC)
        self.assertEqual(raw["AttributesEx3"], kit.ATTR3_ALWAYS_HIT | kit.ATTR3_SUPPRESS_CASTER_PROCS)
        self.assertEqual(raw["SpellLevel"], 20)
        self.assertEqual(self.spells[HELPER_ID]["range_yards"], kit.RANGE_ANY)

    def test_attack_power_plus_a_quarter_on_spell_power(self):
        damage = self.spells[HELPER_ID]["_spell"].effects[0]
        self.assertEqual((damage.ap_potency, damage.sp_potency), (40.0, 10.0))
        cone = self.spells[HELPER_ID - 1]["_spell"].effects[0]
        self.assertEqual((cone.ap_potency, cone.sp_potency or 0.0), (40.0, 0.0))

    def test_the_layout_the_script_reads(self):
        # EFFECT_0 the hit, EFFECT_1 the multiplier, EFFECT_2 the crit flag (custom_enchant_strike_hit.cpp).
        effects = [self.spells[HELPER_ID][f"effect{n}"] for n in (1, 2, 3)]
        self.assertEqual([int(e["type"]) for e in effects], [2, 3, 3])   # SCHOOL_DAMAGE, DUMMY, DUMMY
        script = (CORE / "src/server/scripts/Custom/custom_enchant_strike_hit.cpp").read_text(encoding="utf-8")
        self.assertIn("EffectBasePoints[EFFECT_2]", script)
        self.assertIn("EffectBasePoints[EFFECT_1]", script)

    def test_bound_to_the_script(self):
        names = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertIn((HELPER_ID, kit.STRIKE_HIT_SCRIPT), names)
        self.assertIn((HELPER_ID - 1, kit.STRIKE_HIT_SCRIPT), names)


if __name__ == "__main__":
    unittest.main()
