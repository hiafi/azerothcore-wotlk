"""
Stormwind Stockade build WP-D3, Dextren Ward: source/npcs/stormwind_stockade/dextren_ward.py against its C++
(modules/mod-dungeon-bosses src/Stockade/DextrenLogic.h, boss_dextren_ward_rework.cpp, HostageTrickGnaw.cpp) and its
SQL rev.

Checks:
  - the spells sit in his slice (216690-216703 of 216690-216749) and DextrenLogic.h names the same ids;
  - Dextren 1663 is bound (S0's boss_columns) at 36,000 on the level 25 warrior base;
  - the Risen Inmate (900 at 24) and the Risen Stockade Guard (35,625 at 60) templates: undead, Defias, 3 yd/s, no
    swing, no loot, the puppet script, the ghoul look (x1.3 for the guard);
  - the bars are not interruptible and last the header's times; Gnaw is a kickable 8 s Physical channel;
  - the fumes and the plague carry the header's percents (hundredths, heroic in EffectMiscValueB) and the refflat
    scripts; the plague is a Disease, the fear Magic, Hungry not dispellable; the hits are resolve copies (Shadow);
  - the looks are V's (never Acid Splash's SV 712 or Dust Cloud's SV 804); the stock Frightening Shout is never cast;
  - the SQL rev writes his five lines and the guards' two in Dextren's 301520 band (20-29) and nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_dextren.py
"""

from __future__ import annotations

import math
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
HEADER = MODULE_DIR / "DextrenLogic.h"
REWORK = MODULE_DIR / "StockadeRework.h"
SCRIPT = MODULE_DIR / "boss_dextren_ward_rework.cpp"
TRICK = MODULE_DIR / "HostageTrickGnaw.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_dextren_ward_stormwind_stockade.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"

SLICE = range(216690, 216750)
(DRAUGHT_CAST, VIAL, RISE, GNAW, FUMES, PLAGUE, PLAGUE_FLASH, DUST_CAST, DUST, FEAR, HUNGRY, BITE, CLOUD,
 DUST_TO_DUST) = range(216690, 216704)
DEXTREN, RISEN, RISEN_GUARD = 1663, 301521, 301522
WARRIOR_24, WARRIOR_25, WARRIOR_60 = 651, 699, 3052

SCHOOL_NORMAL, SCHOOL_SHADOW = 1, 32
SCHOOL_DAMAGE, APPLY_AURA, DUMMY_EFFECT = 2, 6, 3
AURA_DUMMY, AURA_PERIODIC_DAMAGE, AURA_MOD_FEAR = 4, 3, 7
DISPEL_MAGIC, DISPEL_DISEASE = 1, 3
ATTR1_IS_CHANNELED = 0x4
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT_DAMAGE = "spell_dungeon_refflat_damage"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"
# V's picks (_visuals.py DW_*): flask, rise, Cannibalize, Plague Cloud, the plague flash and State, Scouring Sands, the
# fear, Hunter's Mark, the white fog. WRONG (VR): SV 712 (no missile) and SV 804 (one-shot puffs).
SV = {VIAL: 10712, RISE: 14312, GNAW: 5724, FUMES: 761, PLAGUE_FLASH: 346, PLAGUE: 90854, DUST_CAST: 7431,
      FEAR: 247, HUNGRY: 3239, CLOUD: 14902}
SV_WRONG = {712, 804}


def _load():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _raw(spell: dict, column: str) -> int | float:
    return (spell.get("raw_overrides") or {}).get(column, 0) or 0


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _nh(name: str) -> tuple[float, float]:
    match = re.search(rf"{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _value(name: str) -> float:
    match = re.search(rf"{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _code(text: str) -> str:
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith(("//", "*", "/*")))


class DextrenDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits if int(e["entry"]) == DEXTREN}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in (RISEN, RISEN_GUARD)}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models
                      if int(e["CreatureID"]) in (RISEN, RISEN_GUARD)}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")
        cls.trick = TRICK.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(DRAUGHT_CAST, DUST_TO_DUST + 1)))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"spell": mine}), [])
        first = re.search(r"kSpellsDextren\{\s*(\d+),\s*(\d+)\s*\}", REWORK.read_text(encoding="utf-8"))
        self.assertIsNotNone(first)
        self.assertEqual((int(first.group(1)), int(first.group(2))), (SLICE.start, SLICE.stop - 1))
        offsets = re.findall(r"SPELL_DW_\w+\s*=\s*kSpellsDextren\.first \+ (\d+),", _header())
        self.assertEqual({SLICE.start + int(o) for o in offsets}, set(mine))

    def test_dextren_is_bound(self):
        boss = self.edits[DEXTREN]
        self.assertEqual(boss["ScriptName"], "boss_dextren_ward_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertLessEqual(abs(math.ceil(WARRIOR_25 * boss["HealthModifier"]) - 36000), 2)
        self.assertEqual(boss["CreatureImmunitiesId"], 1972)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_dextren_ward_rework,", self.cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_stockade_risen_rework,", self.cpp)
        self.assertIn('StockadeTest::RegisterBoss("dextren"', self.cpp)

    def test_the_risen(self):
        inmate, guard = self.creatures[RISEN], self.creatures[RISEN_GUARD]
        self.assertEqual((inmate["minlevel"], inmate["maxlevel"]), (24, 24))
        self.assertEqual(math.ceil(WARRIOR_24 * inmate["HealthModifier"]), 900)
        self.assertEqual((guard["minlevel"], guard["maxlevel"]), (60, 60))
        self.assertEqual(math.ceil(WARRIOR_60 * guard["HealthModifier"]), 35625)
        self.assertEqual(guard["name"], "Risen Stockade Guard")
        for row in (inmate, guard):
            self.assertEqual(row["ScriptName"], "npc_stockade_risen_rework")
            self.assertEqual(row["faction"], 17)
            self.assertEqual(row["type"], 6)
            self.assertAlmostEqual(row["speed_run"] * 7.0, 3.0, places=3)
            self.assertEqual(row["DamageModifier"], 0.0)
            self.assertEqual(row["lootid"], 0)
            self.assertEqual(row["CreatureImmunitiesId"], 0)
            self.assertEqual(row["unit_flags"], 0)
        self.assertEqual(self.models[RISEN]["CreatureDisplayID"], 987)
        self.assertEqual(self.models[RISEN_GUARD]["CreatureDisplayID"], 987)
        self.assertAlmostEqual(self.models[RISEN_GUARD]["DisplayScale"], 1.3)
        self.assertNotEqual(self.models[RISEN_GUARD]["CreatureDisplayID"], 7848)

    def test_the_bars(self):
        for spell_id, name in ((DRAUGHT_CAST, "kDraughtCastMs"), (DUST_CAST, "kDustCastMs")):
            bar = self.spells[spell_id]
            self.assertEqual(bar["effect1"]["type"], DUMMY_EFFECT, spell_id)
            self.assertEqual(_raw(bar, "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(bar, "PreventionType"), 0, spell_id)
            self.assertEqual(bar["cast_time_ms"], int(_value(name)), spell_id)
            self.assertGreaterEqual(bar["cast_time_ms"], 1500, spell_id)

    def test_gnaw_is_a_kickable_physical_channel(self):
        gnaw = self.spells[GNAW]
        self.assertEqual(gnaw["school"], SCHOOL_NORMAL)
        self.assertEqual(gnaw["duration_ms"], int(_value("kGnawMs")))
        self.assertTrue(_raw(gnaw, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(_raw(gnaw, "ChannelInterruptFlags"), 0x08)
        self.assertEqual(_raw(gnaw, "PreventionType"), 1)
        self.assertEqual(gnaw["effect1"]["implicit_target_a"], 25)    # the guard is friendly

    def test_the_percent_spells(self):
        fumes, plague = self.spells[FUMES], self.spells[PLAGUE]
        n, h = _nh("kFumesPct")
        self.assertEqual(fumes["effect1"]["base_points"], round(n * 100))
        self.assertEqual(_raw(fumes, "EffectMiscValueB_1"), round(h * 100))
        self.assertIn((FUMES, REFFLAT_DAMAGE), self.scripts)
        n, h = _nh("kPlagueTotalPct")
        ticks = _value("kPlagueMs") / _value("kPlagueTickMs")
        self.assertEqual(plague["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(plague["effect1"]["base_points"], round(n * 100 / ticks))
        self.assertEqual(_raw(plague, "EffectMiscValueB_1"), round(h * 100 / ticks))
        self.assertEqual(plague["effect1"]["amplitude"], int(_value("kPlagueTickMs")))
        self.assertEqual(plague["duration_ms"], int(_value("kPlagueMs")))
        self.assertEqual(plague["dispel"], DISPEL_DISEASE)
        self.assertIn((PLAGUE, REFFLAT_PERIODIC), self.scripts)
        for spell_id in (FUMES, PLAGUE, BITE):
            self.assertTrue(_raw(self.spells[spell_id], "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)

    def test_the_debuffs_and_hits(self):
        fear = self.spells[FEAR]
        self.assertEqual(fear["effect1"]["apply_aura"], AURA_MOD_FEAR)
        self.assertEqual(fear["duration_ms"], int(_value("kFearMs")))
        self.assertEqual(fear["dispel"], DISPEL_MAGIC)
        self.assertEqual(self.spells[HUNGRY]["dispel"], 0)
        for spell_id in (DUST, DUST_TO_DUST):
            self.assertEqual(self.spells[spell_id]["school"], SCHOOL_SHADOW)
            self.assertIn((spell_id, RESOLVE), self.scripts)

    def test_the_looks(self):
        for spell_id, visual in SV.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), visual, spell_id)
        for spell_id, spell in self.spells.items():
            self.assertNotIn(_raw(spell, "SpellVisualID_1"), SV_WRONG, spell_id)
        self.assertNotIn("19134", _code(self.cpp).replace("SPELL_STOCK_FRIGHTENING_SHOUT", ""))
        self.assertNotIn("SPELL_STOCK_FRIGHTENING_SHOUT", _code(self.cpp))

    def test_the_cpp_registers_the_mechanics(self):
        code = _code(self.cpp)
        self.assertIn("StockadeRework::NoAssist(me);", self.cpp)
        # rule 47 (RB-71): full health on a reset and an evade (R-1-A M2)
        self.assertEqual(self.cpp.count("me->SetFullHealth();    // rule 47 (RB-71)"), 2)
        # heroic counts only the bodies that rose before (R-1-A M1); rule 43 reads both tricks (m3)
        self.assertIn("HeroicLyingCount(views)", code)
        self.assertIn("b.raisedBefore = true;", code)
        self.assertIn("HostageTricks::SetGnawPeerHolds(*_inmates", code)
        self.assertIn("HostageTricks::SetGnawPeerHolds(*_guards", code)
        self.assertNotIn("_assign", code)
        self.assertIn(".TankDamage(pct)", code)                       # DW4 includes the tank (rule 17)
        self.assertIn("Rider(SPELL_DW_GRAVE_DUST_FEAR)", code)
        self.assertIn("Weakened()", code)
        self.assertIn("Tag(TAG_DW4_GRAVE_DUST)", code)
        self.assertIn("Persistent(Ms(Tune::kCloudMs), Ms(Tune::kCloudTickMs))", code)
        self.assertIn("d.interrupts.emplace_back(uint32(NPC_RISEN_INMATE), uint32(SPELL_DW_GNAW)", code)
        self.assertIn("d.dispels.push_back(BossMechanics::DispelEntry(SPELL_DW_PLAGUE", code)
        self.assertIn("ReportHostageLost(instance, bit)", code)
        trick = _code(self.trick)
        self.assertIn("::Unit::DealDamage(raised, victim, victim->GetHealth()", trick)
        self.assertIn("nullptr, false, false, nullptr, true);", trick)  # skipCombat (rule 30)

    def test_the_sql_rev(self):
        sql = SQL.read_text(encoding="utf-8")
        body = "\n".join(line for line in sql.splitlines() if not line.startswith("--"))
        self.assertEqual(re.findall(r"DELETE FROM `(\w+)`", body), ["creature_text", "creature_text"])
        self.assertIn("WHERE `CreatureID` = 1663;", body)
        self.assertIn("WHERE `CreatureID` = 301520 AND `GroupID` BETWEEN 20 AND 29;", body)
        rows = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", body)
        self.assertEqual([(int(c), int(g)) for c, g, _, _ in rows],
                         [(1663, 0), (1663, 1), (1663, 2), (1663, 3), (1663, 4), (301520, 20), (301520, 21)])
        types = {(int(c), int(g)): int(t) for c, g, _, t in rows}
        self.assertEqual(types[(1663, 2)], 41)                       # boss emote (rule 33)
        self.assertEqual(types[(301520, 21)], 12)
        guard_enum = re.search(r"enum DextrenGuardTexts[^}]*\}", _header())
        self.assertIsNotNone(guard_enum)
        for group in re.findall(r"=\s*(\d+),", guard_enum.group(0)):
            self.assertTrue(20 <= int(group) <= 29)
        self.assertNotIn(chr(0x2014), sql)


if __name__ == "__main__":
    unittest.main()
