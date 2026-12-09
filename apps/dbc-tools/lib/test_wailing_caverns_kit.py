"""
Wailing Caverns build WP-KT-WC: the Shared Dream kit's spells (source/npcs/wailing_caverns/kit.py) against the kit's
C++ (modules/mod-dungeon-bosses src/WailingCaverns/FangLordDream.h KitDreamSpells, WailingCavernsRework.h kSpellsKit)
and the visual rulings (handoff s3.10: the ghost SV 14991, never Fitful Dream's SV 12437; s10 #25 A: three overlays).

kit.py is loaded alone (a temporary package of _common.py, _visuals.py and kit.py), so the boss files of the other WPs
never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_kit.py
"""

from __future__ import annotations

import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
FANG = MODULE_DIR / "FangLordDream.h"
REWORK = MODULE_DIR / "WailingCavernsRework.h"

_AURA_SCREEN_EFFECT = 260
_AURA_PHASE = 261
_AURA_DUMMY = 4
_ATTR0_DO_NOT_DISPLAY = 0x80
_ATTR0_NO_AURA_CANCEL = 0x80000000
_CHANGE_MAP = 0x00080000
_TARGET_UNIT_CASTER = 1
_TARGET_UNIT_TARGET_ANY = 25
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # handoff s3.10 "WRONG, never wired"


def _load_kit():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "kit.py"):
            shutil.copy(PACKAGE / name, pkg / name)
        return registry.load_class_package(
            pkg, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
            shapeshift_index={}, existing_creature_rows=t._AnyRows(),
            creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
            live_data=t.spell_tables.dsl_live_data(
                {}, t.spell_tables.load_live_item_template_rows,
                lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
                lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
                lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
            ),
        )


def _cpp_ids() -> dict[str, int]:
    text = FANG.read_text(encoding="utf-8")
    body = text[text.index("enum KitDreamSpells"):]
    body = body[:body.index("};")]
    return {name: int(value) for name, value in re.findall(r"(SPELL_\w+)\s*=\s*(\d+),", body)}


class WailingCavernsKitTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_kit()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        import importlib.util
        spec = importlib.util.spec_from_file_location("wc_visuals", PACKAGE / "_visuals.py")
        cls.visuals = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(cls.visuals)

    def test_ids_match_the_cpp_and_sit_in_the_slice(self):
        cpp = _cpp_ids()
        expected = {
            "SPELL_DREAMING": 219440, "SPELL_DREAM_OVERLAY_GREEN": 219441, "SPELL_DREAM_OVERLAY_SOFT": 219442,
            "SPELL_DREAM_OVERLAY_DARK": 219443, "SPELL_DREAM_WAKE": 219444, "SPELL_ENTER_THE_DREAM": 219445,
            "SPELL_SOOTHE_THE_BEAST": 219446, "SPELL_STEP_INTO_THE_LIGHT": 219447,
        }
        self.assertEqual(cpp, expected)
        self.assertEqual(set(self.spells), set(expected.values()))
        found = re.findall(r"IdSlice constexpr kSpellsKit\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219440", "219469")])
        for spell_id in self.spells:
            self.assertTrue(219440 <= spell_id <= 219469, spell_id)

    def test_dreaming_is_the_phase_and_the_ghost(self):
        s = self.spells[219440]
        e = s.effects[0]
        self.assertEqual((int(e.type), e.apply_aura, e.misc_value, e.implicit_target_a),
                         (6, _AURA_PHASE, 2, _TARGET_UNIT_CASTER))
        self.assertEqual(len(s.effects), 1)                 # no screen effect here (the overlays carry it)
        self.assertEqual(s.duration_ms, -1)
        self.assertEqual(s.raw_overrides["SpellVisualID_1"], self.visuals.DW_GHOST)
        self.assertTrue(s.attributes & _ATTR0_NO_AURA_CANCEL)
        self.assertEqual(s.raw_overrides["AuraInterruptFlags"] & _CHANGE_MAP, _CHANGE_MAP)
        self.assertEqual(s.dispel, 0)

    def test_three_overlays_by_look(self):
        effects = [self.spells[i].effects[0] for i in (219441, 219442, 219443)]
        self.assertEqual([e.apply_aura for e in effects], [_AURA_SCREEN_EFFECT] * 3)
        self.assertEqual(tuple(e.misc_value for e in effects), tuple(self.visuals.SCREEN_EFFECTS))
        self.assertEqual(tuple(e.misc_value for e in effects), (282, 382, 123))
        for i in (219441, 219442, 219443):
            s = self.spells[i]
            self.assertTrue(s.attributes & _ATTR0_DO_NOT_DISPLAY)
            self.assertEqual(s.duration_ms, -1)
            self.assertEqual(s.raw_overrides["AuraInterruptFlags"] & _CHANGE_MAP, _CHANGE_MAP)

    def test_uses_are_instant_markers(self):
        for i in (219445, 219447):
            s = self.spells[i]
            e = s.effects[0]
            self.assertEqual((e.apply_aura, e.implicit_target_a), (_AURA_DUMMY, _TARGET_UNIT_CASTER))
            self.assertEqual(s.duration_ms, 2000)
            self.assertEqual(s.raw_overrides["CastingTimeIndex"], 1)
            self.assertEqual(s.raw_overrides["StartRecoveryTime"], 0)
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0)

    def test_soothe_is_a_two_second_cast_on_the_twin(self):
        s = self.spells[219446]
        e = s.effects[0]
        self.assertEqual(s.cast_time_ms, 2000)
        self.assertEqual(s.range_yards, 10.0)
        self.assertEqual((e.apply_aura, e.implicit_target_a), (_AURA_DUMMY, _TARGET_UNIT_TARGET_ANY))
        self.assertEqual(s.duration_ms, 2000)
        self.assertEqual(s.raw_overrides["InterruptFlags"], 13)
        self.assertEqual(s.raw_overrides["SpellVisualID_1"], self.visuals.LS_SOOTHE)

    def test_no_wrong_look_is_wired(self):
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        self.assertEqual(self.spells[219444].raw_overrides["SpellVisualID_1"], self.visuals.DW_WAKE_CLEAN)


if __name__ == "__main__":
    unittest.main()
