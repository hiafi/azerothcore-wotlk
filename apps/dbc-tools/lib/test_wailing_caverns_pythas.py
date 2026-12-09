"""
Wailing Caverns build WP-D4: Lord Pythas's declarations (source/npcs/wailing_caverns/lord_pythas.py) against his C++
(modules/mod-dungeon-bosses src/WailingCaverns/PythasLogic.h, WailingCavernsRework.h kSpellsPythas) and the rulings:
the kick table (s7 #28 A: no kick; Druid's Slumber, the Thunderclap wind-up, Storm Leap and the Eye are bars that land;
the clap's slow is Magic), rule 84 (Lightning Bolt, Druid's Slumber and Thunderclap are slice copies; no Healing Touch,
ruling 35), the looks (s3.10: never a WRONG visual), the slice, the helpers and the rev's rows.

lord_pythas.py is loaded alone (a temporary package of _common.py, _visuals.py and lord_pythas.py), so the other boss
files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_pythas.py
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
LOGIC = MODULE_DIR / "PythasLogic.h"
REWORK = MODULE_DIR / "WailingCavernsRework.h"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lord_pythas_wailing_caverns.sql"

_SCHOOL_NATURE = 8
_SCHOOL_SHADOW = 32
_AURA_DUMMY = 4
_AURA_MOD_DECREASE_SPEED = 33
_AURA_MOD_MELEE_HASTE = 138
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_TRIGGER_SPELL = 64
_DISPEL_MAGIC = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # handoff s3.10 "WRONG, never wired"


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "lord_pythas.py"):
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


def _cpp_enum(name: str) -> dict[str, int]:
    text = LOGIC.read_text(encoding="utf-8")
    body = text[text.index(f"enum {name}"):]
    body = body[:body.index("};")]
    return {k: int(v) for k, v in re.findall(r"(\w+)\s*=\s*(\d+),", body)}


def _school(s) -> int:
    return int(s.school)


class WailingCavernsPythasTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = (PACKAGE / "lord_pythas.py").read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_enum("PythasSpells")
        self.assertEqual(len(cpp), 20)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsPythas\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219620", "219669")])
        for spell_id in self.spells:
            self.assertTrue(219620 <= spell_id <= 219669, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)

    def test_helpers_match_the_header(self):
        cpp = _cpp_enum("PythasCreatures")
        self.assertEqual(cpp, {"NPC_ROD_ANCHOR": 301775, "NPC_STORM_CLOUD": 301776, "NPC_STORM_DISC": 301777})
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('NPC_')} = {value}\s", name)
        self.assertEqual(_cpp_enum("PythasGameObjects"), {"GO_LIGHTNING_ROD": 301549, "GO_PLANTED_ROD": 301550})
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("(301549, 10, 90070, 'Lightning Rod'", rev)
        self.assertIn("'go_wc_dwell_object', 0)", rev)
        self.assertIn("(301550, 5, 90070, 'Lightning Rod'", rev)

    def test_kick_table(self):
        # every bar of his lands: InterruptFlags 0, PreventionType 0, his swing clock left alone
        for spell_id, cast in ((219625, 2000), (219628, 2500), (219636, 1500), (219638, 2500)):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertEqual(s.raw_overrides["DefenseType"], 0, spell_id)
            self.assertEqual(s.cast_time_ms, cast, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx2"] & _ATTR2_DO_NOT_RESET_COMBAT_TIMERS, spell_id)
        # rule 83: Druid's Slumber in its stock school (Shadow)
        self.assertEqual(_school(self.spells[219628]), _SCHOOL_SHADOW)
        # the clap's slow: Magic, the stock 8147 numbers, 6 s
        slow = self.spells[219627]
        self.assertEqual(slow.dispel, _DISPEL_MAGIC)
        self.assertEqual(slow.duration_ms, 6000)
        self.assertEqual(int(slow.effects[0].apply_aura), _AURA_MOD_DECREASE_SPEED)
        self.assertEqual(slow.effects[0].base_points + slow.effects[0].die_sides, -40)
        self.assertEqual(int(slow.effects[1].apply_aura), _AURA_MOD_MELEE_HASTE)
        self.assertEqual(slow.effects[1].base_points + slow.effects[1].die_sides, -43)
        # nothing else of his is dispellable
        for spell_id, s in self.spells.items():
            if spell_id != 219627:
                self.assertEqual(s.dispel, 0, spell_id)

    def test_swing_clock_and_haste(self):
        storm = self.spells[219620]
        self.assertEqual(storm.raw_overrides["CumulativeAura"], 3)
        self.assertEqual(storm.raw_overrides["SpellVisualID_1"], 90800)
        self.assertEqual(self.spells[219621].raw_overrides["SpellVisualID_1"], 37)
        haste = self.spells[219634]
        self.assertEqual(int(haste.effects[0].apply_aura), _AURA_MOD_MELEE_HASTE)
        self.assertEqual(haste.effects[0].base_points, 5)
        self.assertEqual(haste.raw_overrides["CumulativeAura"], 255)
        bolt = self.spells[219629]
        self.assertEqual(int(bolt.effects[0].type), _EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(_school(bolt), _SCHOOL_NATURE)
        self.assertEqual(bolt.cast_time_ms, 0)
        self.assertEqual(bolt.raw_overrides["SpellVisualID_1"], 173)

    def test_rod_use(self):
        use = self.spells[219630]
        self.assertEqual(use.cast_time_ms, 1000)
        self.assertEqual(int(use.effects[0].type), _EFFECT_TRIGGER_SPELL)
        self.assertEqual(use.effects[0].trigger_spell, 219631)
        self.assertEqual(use.raw_overrides["InterruptFlags"], 13)
        marker = self.spells[219631]
        self.assertEqual(int(marker.effects[0].apply_aura), _AURA_DUMMY)
        self.assertEqual(marker.duration_ms, 2000)

    def test_looks(self):
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        self.assertEqual(self.spells[219624].raw_overrides["SpellVisualID_1"], 90702)
        self.assertEqual(self.spells[219625].raw_overrides["SpellVisualID_1"], 145)
        self.assertEqual(self.spells[219628].raw_overrides["SpellVisualID_1"], 87)
        self.assertEqual(self.spells[219632].raw_overrides["SpellVisualID_1"], 8999)
        self.assertEqual(self.spells[219633].raw_overrides["SpellVisualID_1"], 37)
        self.assertEqual(self.spells[219637].raw_overrides["SpellVisualID_1"], 12500)

    def test_no_healing_touch(self):
        # ruling 35: a pure warrior does not heal
        for s in self.spells.values():
            self.assertNotEqual(s.name, "Healing Touch")

    def test_rev_texts(self):
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3670 AND `GroupID` BETWEEN 1 AND 6;", rev)
        for line in ("tears open a door into the dream", "Sleep, and see where the storm is born.",
                     "A Lightning Rod stands.", "%s leaps at $n!", "Get to his feet!", "The storm... passes..."):
            self.assertIn(line, rev)
        self.assertIn("DELETE FROM `gameobject_template_addon` WHERE `entry` BETWEEN 301549 AND 301550;", rev)


if __name__ == "__main__":
    unittest.main()
