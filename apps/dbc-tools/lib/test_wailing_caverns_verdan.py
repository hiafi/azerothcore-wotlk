"""
Wailing Caverns build D8, Verdan the Everliving: source/npcs/wailing_caverns/verdan_the_everliving.py against its C++
(modules/mod-dungeon-bosses src/WailingCaverns/VerdanLogic.h, boss_verdan_the_everliving_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Verdan's slice (219790-219801 of 219790-219829) and VerdanLogic.h names the same ids; the stock
    Grasping Vines 8142 is never declared;
  - the Slam and Earthshaker bars are the header's 2 s and 2.5 s, not kickable, with WP-V's VD_SLAM; the hits are
    resolve copies, Nature (rule 2); the root is the header's 2 s and Magic (s7 #28 A); Overgrowth stacks to the
    header's ceiling; the mark is the header's lead; the looks carry WP-V's VD_ ids;
  - the Living Vine 301805: the script name, immune to players and creatures, no loot, no melee, level 60, the Lasher
    CDI 8172 at LIVING_VINE_SCALE; inside D8's creatures;
  - the binding stays WP-S0's (no DamageModifier or BaseAttackTime: the script sets the swing);
  - the SQL rev writes text groups 0-2 as the header names them (type 41).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_verdan.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
HEADER = MODULE_DIR / "VerdanLogic.h"
SCRIPT = MODULE_DIR / "boss_verdan_the_everliving_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_verdan_wailing_caverns.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(219790, 219830)
(SLAM_CAST, SLAM_HIT, SHAKER_CAST, SHAKER_HIT, SHAKE_HIT, VINES_HIT, VINES_ROOT, OVERGROWTH, FEED_BEAM, DRAG_BEAM,
 PRUNE_LOOK, VINE_MARK) = range(219790, 219802)
LIVING_VINE = 301805
VERDAN = 5775

AURA_DUMMY, AURA_ROOT = 4, 26
RESOLVE = "spell_boss_mechanics_resolve"
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
SCHOOL_MASK_NATURE = 8
DISPEL_MAGIC = 1


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "wailing_caverns"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "verdan_the_everliving.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        t = id_blocks
        return registry.load_class_package(
            package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


def _visual_float(name: str) -> float:
    match = re.search(rf"^{name}\s*=\s*([\d.]+)", VISUALS.read_text(encoding="utf-8"), re.M)
    assert match, name
    return float(match.group(1))


class VerdanDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) == LIVING_VINE}
        cls.models = {int(e["CreatureID"]): e for e in getattr(reg, "creature_template_models", [])
                      if int(e["CreatureID"]) == LIVING_VINE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == VERDAN]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SLAM_CAST, VINE_MARK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsVerdan\.first \+ (\d+)", _header())}
        self.assertEqual({SLAM_CAST + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertNotIn(8142, self.all_spell_ids)

    def test_bars(self):
        slam = self.spells[SLAM_CAST]
        self.assertEqual(slam["cast_time_ms"], int(_header_number("kSlamWindupMs")))
        shaker = self.spells[SHAKER_CAST]
        self.assertEqual(shaker["cast_time_ms"], int(_header_number("kEarthshakerWindupMs")))
        for bar in (slam, shaker):
            self.assertEqual(_raw(bar, "InterruptFlags"), 0)                # s3.5: they must land
            self.assertEqual(_raw(bar, "PreventionType"), 0)
            self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("VD_SLAM"))
            self.assertGreaterEqual(bar["cast_time_ms"], 1500)

    def test_hits(self):
        for resolve in (SLAM_HIT, SHAKER_HIT, SHAKE_HIT, VINES_HIT):
            self.assertIn((resolve, RESOLVE), self.scripts)
            self.assertEqual(int(self.spells[resolve]["school"]), SCHOOL_MASK_NATURE, resolve)     # rule 2
        self.assertEqual(_raw(self.spells[VINES_HIT], "SpellVisualID_1"), _visual("VD_VINES"))

    def test_auras(self):
        root = self.spells[VINES_ROOT]
        self.assertEqual(root["effect1"]["apply_aura"], AURA_ROOT)
        self.assertEqual(root["duration_ms"], int(_header_number("kVinesRootMs")))
        self.assertEqual(root["dispel"], DISPEL_MAGIC)                      # s7 #28 A: a dispel is a reward
        self.assertTrue(_raw(root, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        growth = self.spells[OVERGROWTH]
        self.assertEqual(growth["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(_raw(growth, "CumulativeAura"), int(_header_number("kOvergrowthCeiling")))
        self.assertLess(_raw(growth, "CumulativeAura"), 255)
        self.assertEqual(growth["dispel"], 0)
        mark = self.spells[VINE_MARK]
        self.assertEqual(mark["duration_ms"], int(_header_number("kVineMarkLeadMs")))
        self.assertEqual(mark["dispel"], 0)

    def test_looks(self):
        looks = {FEED_BEAM: "VD_FEED", DRAG_BEAM: "VD_DRAG", PRUNE_LOOK: "VD_PRUNE", VINES_ROOT: "VD_VINES",
                 VINE_MARK: "SHIPPED_KEENED_SKULL"}
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        self.assertTrue(_raw(self.spells[FEED_BEAM], "AttributesEx") & 0x4)    # a channel: the vine's beam

    def test_living_vine(self):
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"creature": [LIVING_VINE]}), [])
        vine = self.creatures[LIVING_VINE]
        self.assertEqual(vine["name"], "Living Vine")
        self.assertEqual(vine["ScriptName"], "npc_wc_living_vine")
        self.assertEqual(int(vine["unit_flags"]) & 0x300, 0x300)            # immune to players and creatures
        self.assertEqual(float(vine["DamageModifier"]), 0.0)
        self.assertEqual(int(vine["lootid"]), 0)
        self.assertEqual(int(vine["minlevel"]), 60)                          # heroic only: no heroic copy
        self.assertNotIn("difficulty_entry_1", {k for k, v in vine.items() if v})
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_wc_living_vine", self.cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_verdan_the_everliving_rework", self.cpp)
        if self.models:
            model = self.models[LIVING_VINE]
            self.assertEqual(int(model["CreatureDisplayID"]), _visual("DISPLAY_VINE"))
            self.assertAlmostEqual(float(model["DisplayScale"]), _visual_float("LIVING_VINE_SCALE"))

    def test_binding_stays_s0s(self):
        self.assertEqual(len(self.edits), 1)
        cols = self.edits[0]
        self.assertEqual(cols["ScriptName"], "boss_verdan_the_everliving_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertNotIn("DamageModifier", cols)                             # the script sets the swing
        self.assertNotIn("BaseAttackTime", cols)
        self.assertIn("ApplySwing();", self.cpp)

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 5775 AND `GroupID` BETWEEN 0 AND 2;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), "
                           r"(\d+),\s*'", sql)
        self.assertEqual(len(lines), 3)                                      # 13 values each (RB-94)
        self.assertEqual({int(e[0]) for e in lines}, {VERDAN})
        self.assertEqual({int(e[1]): int(e[3]) for e in lines}, {0: 41, 1: 41, 2: 41})
        for name, group in (("EMOTE_SLAM", 0), ("EMOTE_EARTHSHAKER", 1), ("EMOTE_FED", 2)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)


if __name__ == "__main__":
    unittest.main()
