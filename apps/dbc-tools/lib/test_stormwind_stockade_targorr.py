"""
Stormwind Stockade build WP-D1, Targorr the Dread: source/npcs/stormwind_stockade/targorr.py against its C++
(modules/mod-dungeon-bosses src/Stockade/TargorrLogic.h, boss_targorr_rework.cpp, HostageTrickExecution.cpp) and its
SQL rev.

Checks:
  - the spells sit in his slice (216580-216639) and TargorrLogic.h names the same ids;
  - Targorr 1696 is bound (S0's binding: the script, SmartAI off, stun immunity 1972);
  - the Chop's bar is Physical and must land (InterruptFlags 0); its hit is a Physical resolve copy;
  - the Execution is a Shadow self channel a kick or a silence stops, his only Shadow spell (the kick lockout, rule
    26); the shield is an all-school absorb with a script amount; Staggered is a DUMMY (no stun mechanic, rule 8);
  - Blood on the Axe is +15% damage done a stack with the client's 255 counter; the shatter is the header's 15% through
    the kit's refflat script; the grip's stun and the mark are not dispellable (rule 27);
  - the looks are V's names (never SV 121 as the channel, never SV 68 as a chain);
  - the C++ registers the lanes with the tank's row and the bots' bounds, the interrupt list and the hold on the
    shield, kills a guard with skipCombat and a player with the kit's lethal strike;
  - the SQL rev writes his lines 1-6 (emotes type 41) and the guard's lines in D1's groups 10-11 of 301520, nothing
    else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_targorr.py
"""

from __future__ import annotations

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
HEADER = MODULE_DIR / "TargorrLogic.h"
SCRIPT = MODULE_DIR / "boss_targorr_rework.cpp"
TRICK = MODULE_DIR / "HostageTrickExecution.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_targorr_stormwind_stockade.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(216580, 216640)
(CHOP_CAST, CHOP_HIT, HEADSMANS_GUARD, GUARD_RAISE, EXECUTION, EXECUTION_KILL, STAGGERED, STAGGER_SHAKE,
 BLOOD_ON_THE_AXE, DRAGGED_GRIP, DRAGGED_STUN, ON_THE_BLOCK, SHATTER, SHATTER_LOOK) = range(216580, 216594)
TARGORR = 1696

SCHOOL_NORMAL, SCHOOL_SHADOW = 1, 32
SCHOOL_DAMAGE, APPLY_AURA, DUMMY_EFFECT = 2, 6, 3
AURA_DUMMY, AURA_MOD_STUN, AURA_SCHOOL_ABSORB, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 12, 69, 79
ATTR1_IS_SELF_CHANNELED = 0x40
RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT = "spell_dungeon_refflat_damage"
SV_DECAPITATE = 121
SV_SHACKLE = 68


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


def _school(spell: dict) -> int:
    value = spell["school"]
    return int(getattr(value, "value", value))


def _visual(name: str) -> int:
    match = re.search(rf"^{name}\s*=\s*(\w+)", VISUALS.read_text(encoding="utf-8"), re.M)
    assert match, name
    token = match.group(1)
    return int(token) if token.isdigit() else _visual(token)


def _code(text: str) -> str:
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith(("//", "*", "/*")))


class TargorrDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits if int(e["entry"]) == TARGORR}
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.cpp = _code(SCRIPT.read_text(encoding="utf-8"))
        cls.trick = _code(TRICK.read_text(encoding="utf-8"))

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CHOP_CAST, SHATTER_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"spell": mine}), [])
        offsets = re.findall(r"SPELL_\w+\s*=\s*kSpellsTargorr\.first \+ (\d+),", self.header)
        self.assertEqual({SLICE.start + int(o) for o in offsets}, set(mine))

    def test_targorr_is_bound(self):
        boss = self.edits[TARGORR]
        self.assertEqual(boss["ScriptName"], "boss_targorr_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(boss["CreatureImmunitiesId"], 1972)
        self.assertNotIn("DamageModifier", boss)       # the stock 1.7 (TG6)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_targorr_rework,", self.cpp)
        self.assertIn('StockadeTest::RegisterBoss("targorr"', self.cpp)

    def test_the_chop(self):
        bar = self.spells[CHOP_CAST]
        self.assertEqual(bar["effect1"]["type"], DUMMY_EFFECT)
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(bar["cast_time_ms"], 2000)
        self.assertEqual(_school(bar), SCHOOL_NORMAL)
        hit = self.spells[CHOP_HIT]
        self.assertEqual(hit["effect1"]["type"], SCHOOL_DAMAGE)
        self.assertEqual(_school(hit), SCHOOL_NORMAL)
        self.assertIn((CHOP_HIT, RESOLVE), self.scripts)
        self.assertEqual(_raw(hit, "SpellVisualID_1"), _visual("TG_CHOP_IMPACT"))
        # the lanes: his row on the tank (rule 17), Weakened, the bots' bounds (rule 14), G1's tags
        self.assertIn(".TankDamage(pct)", self.cpp)
        self.assertIn(".Weakened()", self.cpp)
        self.assertIn(".Within(TargorrFloorBounds())", self.cpp)
        self.assertIn(".Spell(SPELL_CHOP_HIT)", self.cpp)

    def test_the_execution(self):
        channel = self.spells[EXECUTION]
        self.assertEqual(_school(channel), SCHOOL_SHADOW)
        self.assertEqual(channel["duration_ms"], 5000)
        self.assertTrue(_raw(channel, "AttributesEx") & ATTR1_IS_SELF_CHANNELED)
        self.assertEqual(_raw(channel, "ChannelInterruptFlags") & 0x08, 0x08)
        self.assertEqual(_raw(channel, "InterruptFlags") & 0x08, 0x08)
        self.assertEqual(_raw(channel, "PreventionType"), 1)
        self.assertEqual(_raw(channel, "SpellVisualID_1"), _visual("TG_EXECUTION_CHANNEL"))
        self.assertNotEqual(_raw(channel, "SpellVisualID_1"), SV_DECAPITATE)   # VR: SV 121 as a channel is WRONG
        # rule 26: his only Shadow spell
        shadow = [i for i, s in self.spells.items() if _school(s) == SCHOOL_SHADOW]
        self.assertEqual(shadow, [EXECUTION])
        # every other bar of his must land
        for spell_id, s in self.spells.items():
            if spell_id != EXECUTION:
                self.assertEqual(_raw(s, "InterruptFlags") & 0x08, 0, spell_id)
        shield = self.spells[HEADSMANS_GUARD]
        self.assertEqual(shield["effect1"]["apply_aura"], AURA_SCHOOL_ABSORB)
        self.assertEqual(shield["effect1"]["misc_value"], 127)
        self.assertEqual(_raw(shield, "SpellVisualID_1"), _visual("TG_SHIELD"))
        self.assertEqual(self.spells[GUARD_RAISE]["raw_overrides"]["SpellVisualID_1"], _visual("TG_SHIELD_START"))
        self.assertEqual(self.spells[EXECUTION_KILL]["raw_overrides"]["SpellVisualID_1"],
                         _visual("TG_EXECUTION_KILL"))
        # rule 8: Staggered is a DUMMY, the stun is SetControlled
        stagger = self.spells[STAGGERED]
        self.assertEqual(stagger["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(stagger["duration_ms"], 3000)
        self.assertEqual(stagger["mechanic"], 0)
        self.assertIn("SetControlled(true, UNIT_STATE_STUNNED)", self.trick)
        # rule 30: a guard dies by DealDamage with skipCombat; a player by the kit's lethal strike
        self.assertRegex(self.trick, r"DealDamage\(owner, victim, victim->GetHealth\(\),[^;]*, true\);")
        self.assertIn("DungeonKit::FinishLethalStrike(owner, victim)", self.trick)
        # the interrupt immunity while the shield holds (item procs too, SG G9)
        for immunity in ("SPELL_EFFECT_INTERRUPT_CAST", "MECHANIC_INTERRUPT", "MECHANIC_SILENCE"):
            self.assertIn(immunity, self.trick)
        # ... dropped with the aura itself, in the same call as the used-up absorb (R-1-A m1)
        self.assertIn((HEADSMANS_GUARD, "spell_stockade_headsmans_guard"), self.scripts)
        self.assertIn("RegisterSpellScript(spell_stockade_headsmans_guard);", self.cpp)
        self.assertRegex(self.cpp, r"AfterEffectRemove \+= AuraEffectRemoveFn\(spell_stockade_headsmans_guard::"
                                   r"AfterRemove, EFFECT_0,\s+SPELL_AURA_SCHOOL_ABSORB, AURA_EFFECT_HANDLE_REAL\);")
        self.assertIn("HostageTricks::DropExecutionImmunities(GetTarget());", self.cpp)
        # the boss data: the interrupt list and the hold on the shield (SP "Bots")
        self.assertIn("d.interrupts.emplace_back(NPC_TARGORR, SPELL_EXECUTION,", self.cpp)
        self.assertIn("HoldEntry::Interrupts(NPC_TARGORR, SPELL_HEADSMANS_GUARD)", self.cpp)
        self.assertIn("_execution->OnInterrupted()", self.cpp)

    def test_blood_shatter_grip(self):
        blood = self.spells[BLOOD_ON_THE_AXE]
        self.assertEqual(blood["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(blood["effect1"]["base_points"] + 1, 15)
        self.assertEqual(_raw(blood, "CumulativeAura"), 255)
        self.assertEqual(blood["dispel"], 0)
        self.assertRegex(self.header, r"kBloodPctPerStack = 15\.f;")
        self.assertRegex(self.header, r"kBloodTechnicalCeiling = 255;")
        self.assertRegex(self.header, r"kBloodCap\{ 3, 0 \}")
        shatter = self.spells[SHATTER]
        self.assertEqual(shatter["effect1"]["type"], SCHOOL_DAMAGE)
        self.assertEqual(shatter["effect1"]["base_points"] + 1, 1500)
        self.assertRegex(self.header, r"kShatterPct = 15\.f;")
        self.assertIn((SHATTER, REFFLAT), self.scripts)
        self.assertTrue(_raw(shatter, "AttributesEx3") & 0x20000000)      # rule 2
        self.assertEqual(self.spells[SHATTER_LOOK]["raw_overrides"]["SpellVisualID_1"], _visual("TG_SHATTER_PULSE"))
        stun = self.spells[DRAGGED_STUN]
        self.assertEqual(stun["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(stun["duration_ms"], 2000)
        self.assertEqual(stun["dispel"], 0)
        self.assertEqual(self.spells[DRAGGED_GRIP]["raw_overrides"]["SpellVisualID_1"], _visual("TG_GRIP"))
        mark = self.spells[ON_THE_BLOCK]
        self.assertEqual(mark["duration_ms"], 5000)
        self.assertEqual(mark["dispel"], 0)
        # no spell of his wears the Shackle's beamless SV 68
        for spell_id, s in self.spells.items():
            self.assertNotEqual(_raw(s, "SpellVisualID_1"), SV_SHACKLE, spell_id)


class TargorrSqlTest(unittest.TestCase):
    def test_the_rev_writes_his_lines_only(self):
        sql = SQL.read_text(encoding="utf-8")
        body = "\n".join(line for line in sql.splitlines() if not line.startswith("--"))
        statements = [s.strip() for s in body.split(";\n") if s.strip()]
        heads = [s.split("\n")[0] for s in statements]
        self.assertEqual(heads, [
            "DELETE FROM `creature_text` WHERE `CreatureID` = 1696 AND `GroupID` BETWEEN 1 AND 6",
            "INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, "
            "`Emote`,",
            "DELETE FROM `creature_text` WHERE `CreatureID` = 301520 AND `GroupID` IN (10, 11)",
            "INSERT INTO `creature_text` (`CreatureID`, `GroupID`, `ID`, `Text`, `Type`, `Language`, `Probability`, "
            "`Emote`,",
        ])
        rows = re.findall(r"^\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql, re.M)
        lines = {(int(c), int(g)): (t, int(k)) for c, g, t, k in rows}
        self.assertEqual(sorted(lines), [(1696, g) for g in range(1, 7)] + [(301520, 10), (301520, 11)])
        for group in (1, 3, 6):
            self.assertEqual(lines[(1696, group)][1], 41, group)          # boss emotes (rule 2)
        self.assertEqual(lines[(1696, 5)][0], "Next!")
        # the header's groups
        header = HEADER.read_text(encoding="utf-8")
        for name, group in (("EMOTE_CHOP", 1), ("YELL_EXECUTION", 2), ("EMOTE_SHIELD", 3), ("YELL_AGGRO", 4),
                            ("YELL_NEXT", 5), ("EMOTE_BLOCK", 6), ("GUARD_YELL_FREE", 10), ("GUARD_SAY_SAVED", 11)):
            self.assertRegex(header, rf"{name}\s*=\s*{group},")


if __name__ == "__main__":
    unittest.main()
