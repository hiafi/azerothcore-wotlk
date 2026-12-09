"""
Wailing Caverns build WP-D1: Lady Anacondra's declarations (source/npcs/wailing_caverns/lady_anacondra.py) against her
C++ (modules/mod-dungeon-bosses src/WailingCaverns/AnacondraLogic.h, WailingCavernsRework.h kSpellsAnacondra) and the
rulings: the kick table (s7 #28 A: Healing Touch kickable, Lightning Bolt and Druid's Slumber never; rule 26: the
Slumber's school apart from the kick's), the looks (s3.10: never SV 201 or 10713), the slice and the helpers.

lady_anacondra.py is loaded alone (a temporary package of _common.py, _visuals.py and lady_anacondra.py), so the other
boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_anacondra.py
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
LOGIC = MODULE_DIR / "AnacondraLogic.h"
REWORK = MODULE_DIR / "WailingCavernsRework.h"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lady_anacondra_wailing_caverns.sql"

_SCHOOL_NATURE = 8
_SCHOOL_SHADOW = 32
_AURA_DAMAGE_SHIELD = 15
_EFFECT_HEAL = 10
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # handoff s3.10 "WRONG, never wired"


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "lady_anacondra.py"):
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


class WailingCavernsAnacondraTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = (PACKAGE / "lady_anacondra.py").read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_enum("AnacondraSpells")
        self.assertEqual(len(cpp), 13)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsAnacondra\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219470", "219519")])
        for spell_id in self.spells:
            self.assertTrue(219470 <= spell_id <= 219519, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)

    def test_helpers_match_the_header(self):
        cpp = _cpp_enum("AnacondraCreatures")
        self.assertEqual(cpp, {"NPC_DREAM_SEED": 301765, "NPC_BRAMBLE_PATCH": 301766})
        self.assertEqual(_cpp_enum("AnacondraGameObjects"), {"GO_DREAM_SEED": 301545})
        self.assertIn("(301545, 5, 6946, 'Dream Seed'", REV.read_text(encoding="utf-8"))

    def test_kick_table(self):
        heal = self.spells[219477]
        self.assertEqual(heal.raw_overrides["InterruptFlags"], 15)
        self.assertEqual(heal.raw_overrides["PreventionType"], 1)
        self.assertEqual(heal.cast_time_ms, 2500)
        self.assertEqual(_school(heal), _SCHOOL_NATURE)
        self.assertEqual(int(heal.effects[0].type), _EFFECT_HEAL)
        for spell_id, cast in ((219475, 3000), (219478, 2500)):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertEqual(s.raw_overrides["DefenseType"], 0, spell_id)
            self.assertEqual(s.cast_time_ms, cast, spell_id)
        # rule 26 / 83: Druid's Slumber never shares the kick's school
        self.assertNotEqual(_school(self.spells[219478]), _school(heal))
        self.assertEqual(_school(self.spells[219478]), _SCHOOL_SHADOW)

    def test_wreath_and_looks(self):
        thorns = self.spells[219474]
        self.assertEqual(thorns.effects[0].apply_aura, _AURA_DAMAGE_SHIELD)
        self.assertEqual(thorns.raw_overrides["SpellVisualID_1"], 7460)
        self.assertEqual(thorns.dispel, 0)
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        self.assertEqual(self.spells[219480].raw_overrides["SpellVisualID_1"], 12200)
        self.assertEqual(self.spells[219481].raw_overrides["SpellVisualID_1"], 838)

    def test_slow_rider_is_fifty_percent(self):
        e = self.spells[219472].effects[0]
        self.assertEqual(e.base_points, -51)
        self.assertEqual(self.spells[219472].duration_ms, 2000)

    def test_rev_texts(self):
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3671 AND `GroupID` BETWEEN 1 AND 4;", rev)
        for line in ("tears open a door into the dream", "Come. See what the dreamer sees.",
                     "The seeds left in the dream take root!", "The garden... will outlive you..."):
            self.assertIn(line, rev)


if __name__ == "__main__":
    unittest.main()
