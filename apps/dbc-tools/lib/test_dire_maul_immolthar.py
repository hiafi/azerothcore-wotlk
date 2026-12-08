"""
Dire Maul build WP-D9, Immol'thar: source/npcs/dire_maul/immolthar.py against its C++
(modules/mod-dungeon-bosses src/DireMaul/ImmoltharLogic.h, boss_immolthar_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Immol'thar's slice (217840-217856 of 217840-217899) and ImmoltharLogic.h names the same ids; the
    stock Trample 5568, Infected Bite 16128, Portal 22950, the Eye 22899 / 22909 and Frenzy 8269 are never declared;
  - the bars (Strain, Trample) are the header's 3 s and not kickable; the registry hits are resolve copies; the
    script's ticks are exact (base 0, DieSides 0); the gaze's slows are the header's; the Bite is a 10 s Disease with
    a physical damage-taken amount the script sets; Frenzy's two amounts are the script's and its size the header's
    15%; the looks carry WP-V's IM_ ids (never SV 7434 for the gaze, never SV 672 for the Trample);
  - trigger 301680 and Eye 301681: the script names, displays, no loot; in the reservation;
  - the boss's binding: boss_immolthar_rework, SmartAI off, immunity set -251 kept, 240,000 on the level 61 base row;
    the Summoners' binding: npc_dm_highborne_summoner, SmartAI off, friendly, not attackable or selectable;
  - the SQL rev drops his nine SmartAI rows and the Summoners' four, upserts the three pylon objects (the dark one a
    goober bound to go_dm_dwell_object), and writes his groups 1-6 and the Summoners' 1-3 (stock groups 0 kept).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_immolthar.py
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
HEADER = MODULE_DIR / "ImmoltharLogic.h"
SCRIPT = MODULE_DIR / "boss_immolthar_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_immolthar_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217840, 217900)
(CHAIN_BEAM, CHAIN_HEAT, STRAIN, SNAP_HIT, SNAP_LOOK, GAZE, GAZE_TICK, BITE, BITE_TICK, PORTAL_HIT, PORTAL_LOOK,
 TRAMPLE_CAST, TRAMPLE_HIT, TRAMPLE_LOOK, FRENZY, PULSE_HIT, PULSE_LOOK) = range(217840, 217857)
TRIGGER = 301680
EYE = 301681
IMMOLTHAR = 11496
SUMMONER = 11466
BASE_HP_61 = 3144
BASE_HP_60 = 3052

AURA_DUMMY, AURA_SLOW, AURA_CAST_SLOW, AURA_DONE, AURA_TAKEN, AURA_HASTE, AURA_SCALE = 4, 33, 65, 79, 87, 138, 61
RESOLVE = "spell_boss_mechanics_resolve"
ATTR1_IS_CHANNELED = 0x00000004


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the wing builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "immolthar.py"):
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


def _header_nhm(name: str) -> tuple[float, float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2)), float(match.group(3))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


def _effect(spell: dict, n: int) -> dict:
    return spell.get(f"effect{n}") or {}


class ImmoltharDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in (TRIGGER, EYE)}
        cls.models = {int(e["CreatureID"]): e for e in getattr(reg, "creature_template_models", [])
                      if int(e["CreatureID"]) in (TRIGGER, EYE)}
        cls.edits = {}
        for e in reg.creature_template_edits:
            if int(e["entry"]) in (IMMOLTHAR, SUMMONER):
                cls.edits.setdefault(int(e["entry"]), {}).update(e)
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CHAIN_BEAM, PULSE_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsImmolthar\.first \+ (\d+)", _header())}
        self.assertEqual({CHAIN_BEAM + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (5568, 16128, 22950, 22899, 22909, 8269):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bars(self):
        strain = self.spells[STRAIN]
        self.assertEqual(strain["cast_time_ms"], int(_header_number("kStrainMs")))
        trample = self.spells[TRAMPLE_CAST]
        self.assertEqual(trample["cast_time_ms"], int(_header_number("kTrampleCastMs")))
        for bar in (STRAIN, TRAMPLE_CAST):
            self.assertEqual(_raw(self.spells[bar], "InterruptFlags"), 0, bar)
            self.assertGreaterEqual(self.spells[bar]["cast_time_ms"], 1500, bar)

    def test_hits(self):
        for resolve in (SNAP_HIT, PORTAL_HIT, TRAMPLE_HIT, PULSE_HIT):
            self.assertIn((resolve, RESOLVE), self.scripts)
        for tick in (GAZE_TICK, BITE_TICK):
            eff = _effect(self.spells[tick], 1)
            self.assertEqual(int(eff["base_points"]), 0, tick)
            self.assertEqual(int(eff.get("die_sides", 0)), 0, tick)
        self.assertEqual(int(self.spells[GAZE_TICK]["school"]), 32)         # Shadow (mask)
        self.assertEqual(int(self.spells[BITE_TICK]["school"]), 8)          # Nature (mask)

    def test_channels(self):
        for beam in (CHAIN_BEAM, CHAIN_HEAT, GAZE):
            spell = self.spells[beam]
            self.assertTrue(_raw(spell, "AttributesEx") & ATTR1_IS_CHANNELED, beam)
            self.assertEqual(_raw(spell, "InterruptFlags"), 0, beam)
            self.assertEqual(_raw(spell, "ChannelInterruptFlags"), 0, beam)
        self.assertGreaterEqual(self.spells[CHAIN_HEAT]["duration_ms"], int(_header_number("kStrainMs")))

    def test_auras(self):
        gaze = self.spells[GAZE]
        self.assertEqual(_effect(gaze, 1)["apply_aura"], AURA_SLOW)
        self.assertEqual(_effect(gaze, 1)["base_points"] + 1, -int(_header_number("kGazeSlowPct")))
        self.assertEqual(_effect(gaze, 2)["apply_aura"], AURA_CAST_SLOW)
        self.assertEqual(_effect(gaze, 2)["base_points"] + 1, -int(_header_number("kGazeCastSlowPct")))
        self.assertEqual(gaze["dispel"], 0)
        bite = self.spells[BITE]
        self.assertEqual(bite["dispel"], 3)                                 # Disease
        self.assertEqual(bite["duration_ms"], int(_header_number("kBiteMs")))
        self.assertEqual(_effect(bite, 1)["apply_aura"], AURA_TAKEN)
        self.assertEqual(int(_effect(bite, 1)["misc_value"]), 1)            # physical only
        self.assertEqual(int(_effect(bite, 1)["base_points"]), 0)           # the script sets it
        frenzy = self.spells[FRENZY]
        self.assertEqual(_effect(frenzy, 1)["apply_aura"], AURA_DONE)
        self.assertEqual(_effect(frenzy, 2)["apply_aura"], AURA_HASTE)
        for n in (1, 2):
            self.assertEqual(int(_effect(frenzy, n)["base_points"]), 0)
        self.assertEqual(_effect(frenzy, 3)["apply_aura"], AURA_SCALE)
        self.assertEqual(_effect(frenzy, 3)["base_points"] + 1, int(_header_number("kFrenzyScalePct")))
        self.assertEqual(frenzy["dispel"], 0)
        self.assertEqual(self.spells[CHAIN_BEAM]["effect1"]["apply_aura"], AURA_DUMMY)

    def test_looks(self):
        looks = {
            CHAIN_BEAM: "IM_CHAIN", CHAIN_HEAT: "IM_CHAIN_HEAT", SNAP_LOOK: "IM_SNAP", GAZE: "IM_GAZE",
            BITE: "IM_BITE", PORTAL_LOOK: "IM_PORTAL", TRAMPLE_LOOK: "IM_TRAMPLE", FRENZY: "IM_FRENZY",
            PULSE_LOOK: "IM_PULSE",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        self.assertNotEqual(_raw(self.spells[GAZE], "SpellVisualID_1"), 7434)          # a hand glow, no beam
        self.assertNotEqual(_raw(self.spells[TRAMPLE_LOOK], "SpellVisualID_1"), 672)   # the taunt glyph

    def test_creatures(self):
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": [TRIGGER, EYE]}), [])
        header = _header()
        self.assertIn(f"NPC_PYLON_TRIGGER   = {TRIGGER}", header)
        self.assertIn(f"NPC_EYE             = {EYE}", header)
        trigger = self.creatures[TRIGGER]
        self.assertEqual(trigger["ScriptName"], "")
        self.assertTrue(int(trigger["unit_flags"]) & 0x02000000)            # not selectable
        eye = self.creatures[EYE]
        self.assertEqual(eye["name"], "Eye of Immol'thar")
        self.assertEqual(eye["ScriptName"], "npc_dm_eye_of_immolthar")
        self.assertEqual(int(eye["type"]), 3)                               # demon
        self.assertEqual(float(eye["DamageModifier"]), 0.0)
        n, _, _ = _header_nhm("kEyeHealth")
        self.assertEqual(math.ceil(BASE_HP_60 * float(eye["HealthModifier"])), int(n))
        for entry in (TRIGGER, EYE):
            self.assertEqual(int(self.creatures[entry]["lootid"]), 0, entry)
        for ai in ("boss_immolthar_rework", "npc_dm_eye_of_immolthar", "npc_dm_highborne_summoner"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({ai}", self.cpp)
        if self.models:
            self.assertEqual(int(self.models[TRIGGER]["CreatureDisplayID"]), _visual("DISPLAY_INVISIBLE_STALKER"))
            self.assertEqual(int(self.models[EYE]["CreatureDisplayID"]), _visual("DISPLAY_EYE"))

    def test_templates(self):
        boss = self.edits[IMMOLTHAR]
        self.assertEqual(boss["ScriptName"], "boss_immolthar_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(int(boss["CreatureImmunitiesId"]), -251)           # set -251 kept
        self.assertNotIn("DamageModifier", boss)                            # his stock melee
        n, _, _ = _header_nhm("kBossHealth")
        self.assertEqual(math.ceil(BASE_HP_61 * float(boss["HealthModifier"])), int(n))
        summoner = self.edits[SUMMONER]
        self.assertEqual(summoner["ScriptName"], "npc_dm_highborne_summoner")
        self.assertEqual(summoner["AIName"], "")
        self.assertEqual(int(summoner["faction"]), 35)
        self.assertEqual(int(summoner["unit_flags"]), 0x2 | 0x02000000)

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11496 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 8;", sql)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11466 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 3;", sql)
        self.assertNotIn("14396", sql.split("-- The Binding Pylons")[1])     # the stock Eye keeps its rows
        self.assertNotIn("DELETE FROM `gameobject_template` ", sql)
        rows = re.findall(r"^\((30150[678]), (\d+), (\d+), '[^']*Pylon'", sql, re.M)
        objects = {int(e): (int(t), int(d)) for e, t, d in rows}
        self.assertEqual(objects, {301506: (5, 4714), 301507: (10, 4714), 301508: (5, 5746)})
        self.assertIn("'go_dm_dwell_object'", sql)
        for state, entry in (("GO_PYLON_LIT", 301506), ("GO_PYLON_DARK", 301507), ("GO_PYLON_SHATTERED", 301508)):
            match = re.search(rf"{state} = DireMaulRework::GO_BINDING_PYLON_FIRST \+ (\d+);\s*// (\d+)", _header())
            self.assertTrue(match, state)
            self.assertEqual(int(match.group(2)), entry)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 11496 AND `GroupID` BETWEEN 1 AND 6;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 11466 AND `GroupID` BETWEEN 1 AND 3;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        his = {int(g): int(t) for e, g, _, t in lines if int(e) == IMMOLTHAR}
        theirs = {int(g): int(t) for e, g, _, t in lines if int(e) == SUMMONER}
        self.assertEqual(his, {1: 41, 2: 41, 3: 41, 4: 41, 5: 41, 6: 41})
        self.assertEqual(theirs, {1: 14, 2: 14, 3: 14})
        for name, group in (("EMOTE_FRENZY", 0), ("EMOTE_STRAIN_FIRST", 1), ("EMOTE_HM_SNAP", 6),
                            ("YELL_SUMMONER_LOOSE", 0), ("YELL_SUMMONER_PULL", 1), ("YELL_SUMMONER_HM_PULL", 2),
                            ("YELL_SUMMONER_SPENT", 3)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)


if __name__ == "__main__":
    unittest.main()
