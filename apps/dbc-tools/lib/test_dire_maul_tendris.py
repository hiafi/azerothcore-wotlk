"""
Dire Maul build WP-D5, Tendris Warpwood: source/npcs/dire_maul/tendris_warpwood.py against its C++
(modules/mod-dungeon-bosses src/DireMaul/TendrisLogic.h, boss_tendris_warpwood_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Tendris's slice (217600-217612 of 217600-217659) and TendrisLogic.h names the same ids; the stock
    Trample 5568, Grasping Vines 22924 and Entangle 22994 are never declared;
  - the Trample bars are 3 s and 2 s and not kickable; the Vines bar is 2 s and kickable; the registry hits are
    resolve copies; the Vines root is the header's 3 s; the heroic Sapling's bark is the header's -90%; the growth
    clock is the header's 15 s; the looks carry WP-V's TW_ ids;
  - Sapling 301655, Protector 301656 and seed 301657: the script names, displays, no loot; all in the reservation;
  - the boss's binding: boss_tendris_warpwood_rework, SmartAI off, immunity set -251 kept, 180,000 on the base row;
  - the SQL rev drops his four SmartAI rows and his formation, and writes text groups 1-4 (stock group 0 kept).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_tendris.py
"""

from __future__ import annotations

import math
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "TendrisLogic.h"
SCRIPT = MODULE_DIR / "boss_tendris_warpwood_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_tendris_warpwood_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217600, 217660)
(TRAMPLE_CAST, TRAMPLE_HIT, TRAMPLE_LOOK, VINES_CAST, VINES_HIT, VINES_ROOT, ENTANGLE_HIT, BED_LOOK, SAPLING_GROWTH,
 SAPLING_BARK, PROT_TRAMPLE_CAST, PROT_TRAMPLE_HIT, SEED_BURST) = range(217600, 217613)
SAPLING = 301655
PROTECTOR = 301656
SEED = 301657
TENDRIS = 11489
BASE_HP = 3052

AURA_DUMMY, AURA_ROOT, AURA_TAKEN = 4, 26, 87
RESOLVE = "spell_boss_mechanics_resolve"
AURA_INTERRUPT_CHANGE_MAP = 0x00080000


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the wing builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "tendris_warpwood.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        return _load_package(package)


def _load_package(package: Path):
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


def _header_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class TendrisDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates
                         if int(e["entry"]) in (SAPLING, PROTECTOR, SEED)}
        cls.models = {int(e["CreatureID"]): e for e in getattr(reg, "creature_template_models", [])
                      if int(e["CreatureID"]) in (SAPLING, PROTECTOR, SEED)}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == TENDRIS]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(TRAMPLE_CAST, SEED_BURST + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsTendris\.first \+ (\d+)", _header())}
        self.assertEqual({TRAMPLE_CAST + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (5568, 22924, 22994):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bars(self):
        trample = self.spells[TRAMPLE_CAST]
        self.assertEqual(trample["cast_time_ms"], int(_header_number("kTrampleCastMs")))
        self.assertEqual(_raw(trample, "InterruptFlags"), 0)
        prot = self.spells[PROT_TRAMPLE_CAST]
        self.assertEqual(prot["cast_time_ms"], int(_header_number("kProtTrampleCastMs")))
        self.assertEqual(_raw(prot, "InterruptFlags"), 0)
        vines = self.spells[VINES_CAST]
        self.assertEqual(vines["cast_time_ms"], int(_header_number("kVinesCastMs")))
        self.assertEqual(_raw(vines, "InterruptFlags"), 15)                 # kickable: the interrupt list
        self.assertEqual(_raw(vines, "PreventionType"), 1)
        self.assertEqual(int(vines["school"]), 8)                           # Nature (mask)
        for bar in (TRAMPLE_CAST, PROT_TRAMPLE_CAST, VINES_CAST):
            self.assertGreaterEqual(self.spells[bar]["cast_time_ms"], 1500, bar)
        self.assertIn("SPELL_VINES_CAST, kKickVines", self.cpp)            # the descriptor's interrupt list

    def test_hits(self):
        for resolve in (TRAMPLE_HIT, VINES_HIT, ENTANGLE_HIT, PROT_TRAMPLE_HIT, SEED_BURST):
            self.assertIn((resolve, RESOLVE), self.scripts)

    def test_auras(self):
        root = self.spells[VINES_ROOT]
        self.assertEqual(root["effect1"]["apply_aura"], AURA_ROOT)
        self.assertEqual(root["duration_ms"], int(_header_number("kVinesRootMs")))
        self.assertEqual(root["dispel"], 0)
        self.assertTrue(_raw(root, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        bark = self.spells[SAPLING_BARK]
        self.assertEqual(bark["effect1"]["apply_aura"], AURA_TAKEN)
        self.assertEqual(bark["effect1"]["base_points"] + 1, -int(_header_number("kHeroicDamageTakenPct")))
        self.assertEqual(bark["dispel"], 0)
        growth = self.spells[SAPLING_GROWTH]
        self.assertEqual(growth["effect1"]["apply_aura"], AURA_DUMMY)
        n, h = _header_nh("kGrowMs")
        self.assertEqual(growth["duration_ms"], int(n))
        self.assertGreater(int(n), int(h))                                  # heroic shorter: the script sets it

    def test_looks(self):
        looks = {
            TRAMPLE_LOOK: "TW_TRAMPLE", VINES_CAST: "TW_VINES", VINES_ROOT: "TW_VINES", ENTANGLE_HIT: "TW_ENTANGLE",
            BED_LOOK: "TW_BED",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        self.assertNotEqual(_raw(self.spells[TRAMPLE_LOOK], "SpellVisualID_1"), 672)   # never the taunt glyph

    def test_creatures(self):
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": [SAPLING, PROTECTOR, SEED]}), [])
        sapling = self.creatures[SAPLING]
        self.assertEqual(sapling["name"], "Warpwood Sapling")
        self.assertEqual(sapling["ScriptName"], "npc_dm_warpwood_sapling")
        self.assertEqual(float(sapling["DamageModifier"]), 0.0)
        n, _ = _header_nh("kSaplingHealth")
        self.assertEqual(math.ceil(BASE_HP * float(sapling["HealthModifier"])), int(n))
        protector = self.creatures[PROTECTOR]
        self.assertEqual(protector["name"], "Ironbark Protector")
        self.assertEqual(protector["ScriptName"], "npc_dm_warpwood_protector")
        self.assertEqual(float(protector["DamageModifier"]), 6.0)            # the stock 11459's (question 5)
        self.assertEqual(int(protector["rank"]), 1)
        n, _ = _header_nh("kProtectorHealth")
        self.assertEqual(math.ceil(BASE_HP * float(protector["HealthModifier"])), int(n))
        seed = self.creatures[SEED]
        self.assertEqual(seed["ScriptName"], "")
        self.assertTrue(int(seed["unit_flags"]) & 0x02000000)              # not selectable
        for entry in (SAPLING, PROTECTOR, SEED):
            self.assertEqual(int(self.creatures[entry]["lootid"]), 0, entry)
        for ai in ("boss_tendris_warpwood_rework", "npc_dm_warpwood_sapling", "npc_dm_warpwood_protector"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({ai}", self.cpp)
        if self.models:
            self.assertEqual(int(self.models[SAPLING]["CreatureDisplayID"]), _visual("DISPLAY_SAPLING"))
            self.assertEqual(int(self.models[PROTECTOR]["CreatureDisplayID"]), _visual("DISPLAY_PROTECTOR"))
            self.assertEqual(int(self.models[SEED]["CreatureDisplayID"]), _visual("DISPLAY_SAPLING"))

    def test_template(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_tendris_warpwood_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), -251)       # set -251 kept
        self.assertNotIn("DamageModifier", cols)                         # TW7: the stock melee
        n, _ = _header_nh("kBossHealth")
        self.assertEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), int(n))

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11489 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 3;", sql)
        self.assertIn("DELETE FROM `creature_formations` WHERE `leaderGUID` = 248035;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 11489 AND `GroupID` BETWEEN 1 AND 4;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {TENDRIS})
        groups = {int(g): int(t) for _, g, _, t in lines}
        self.assertEqual(groups, {1: 41, 2: 41, 3: 14, 4: 14})
        for name, group in (("YELL_AGGRO", 0), ("EMOTE_BED", 1), ("EMOTE_GROWS", 2), ("YELL_VINES", 3),
                            ("YELL_DEATH", 4)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)


if __name__ == "__main__":
    unittest.main()
