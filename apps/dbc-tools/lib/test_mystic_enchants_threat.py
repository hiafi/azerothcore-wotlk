"""
Classless enchants W7 WP1, the threat pieces: `mystic_enchants_kit.threat_row` (a `spell_threat` row for an enchant's
own damage spell) and `threat_window` (a self buff that raises the threat of some of the player's spells).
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
from lib.dsl import AuraType, SpellModOp, registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
HIT_ID, WINDOW_ID = 228199, 228198   # the last ids of reservations.mystic_enchants_3: scratch declarations only


def load(body: str):
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "threat_probe.py"
        path.write_text("from lib import mystic_enchants_kit as kit\nfrom lib.dsl import School\n"
                        + textwrap.dedent(body), encoding="utf-8")
        return registry.load_class_file(path, ids_cfg=IDS)


def hit(raw: str = "") -> str:
    return (f"hit = kit.strike_hit({HIT_ID}, 'Probe', School.HOLY, 40.0, spell_level=20, text='x'{raw})\n"
            "kit.threat_row(hit, 2.5)\n")


def window(family: int = 7, masks: str = "(0, 0x100000, 0)", more: str = "") -> str:
    return (f"kit.threat_window({WINDOW_ID}, 'Window', 100, family={family}, masks={masks}, duration_ms=8000, "
            f"text='Swipe threat increased by $s1%.'{more})\n")


class ThreatTest(unittest.TestCase):
    def test_a_strike_hit_gets_a_plain_multiplier(self):
        (row,) = load(hit()).spell_threats
        self.assertEqual((row["entry"], row["flatMod"], row["pctMod"], row["apPctMod"]), (HIT_ID, 0, 2.5, 0.0))

    def test_a_spell_that_can_make_no_threat_is_refused(self):
        for raw in (f", AttributesEx={kit.ATTR1_NO_THREAT}", f", AttributesEx3={kit.ATTR3_SUPPRESS_TARGET_PROCS}"):
            with self.assertRaisesRegex(ValueError, "no threat"):
                load(hit(raw))

    def test_a_spell_outside_the_enchant_blocks_is_refused(self):
        # The stock rows (Swipe 779, Thunder Clap 6343, ...) stay as they are for everyone.
        with self.assertRaises(ValueError):
            load("kit.threat_row(779, 2.0)\n")

    def test_the_window_is_a_threat_modifier_on_its_own_bits(self):
        (spell,) = load(window()).spells
        effect, raw = spell["_spell"].effects[0], spell["raw_overrides"]
        self.assertEqual((int(effect.apply_aura), int(effect.misc_value), effect.base_points + 1),
                         (int(AuraType.ADD_PCT_MODIFIER), int(SpellModOp.THREAT), 100))
        self.assertEqual(raw["SpellClassSet"], 7)
        self.assertEqual([raw.get(f"EffectSpellClassMaskA_{n}", 0) for n in (1, 2, 3)], [0, 0x100000, 0])
        self.assertEqual(spell["duration_ms"], 8000)
        self.assertFalse(raw.get("ProcCharges", 0))

    def test_the_window_is_never_saved(self):
        (row,) = load(window()).custom_attrs
        self.assertEqual((row["spell_id"], row["attributes"]), (WINDOW_ID, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED))

    def test_a_window_that_would_reach_every_spell_or_none_is_refused(self):
        for body in (window(family=0), window(masks="(0, 0, 0)"), window(more=", ProcCharges=1")):
            with self.assertRaises(ValueError):
                load(body)


if __name__ == "__main__":
    unittest.main()
