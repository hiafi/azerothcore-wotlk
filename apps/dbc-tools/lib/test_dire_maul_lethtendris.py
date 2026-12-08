"""
Dire Maul build WP-D3, Lethtendris with Pimgib: source/npcs/dire_maul/lethtendris.py against the fight's C++
(modules/mod-dungeon-bosses src/DireMaul/LethtendrisLogic.h, boss_lethtendris_rework.cpp) and its rev
(data/sql/updates/pending_db_world/rev_lethtendris_dire_maul.sql).

Checks:
  - every spell id equals LethtendrisLogic.h's and sits in the lethtendris slice; the stalker id agrees;
  - her three loop bars are kickable (InterruptFlags 0x08, PreventionType 1), Shadow, with the spec's cast times; the
    summon and Pimgib's Blast Wave bar are not kickable;
  - the hits are resolve copies of the right school; Void Arc and the Missiles carry the ruled looks (SV 8990, SV 271;
    never SV 36 or SV 262);
  - Gorged is +15% damage done a stack, permanent, 255 stacks, not dispellable; Withdrawal a 20 s script-amount
    damage-taken aura; the Flow channels keep running through an action;
  - the boss and Pimgib bind the scripts the C++ registers, with the s3.6 health modifiers;
  - the rev drops both SmartAI scripts, the patrol and the formation, and writes the six text groups;
  - the Web and its Flow stalker spawn with spawnMask 3 (rule 21: the generated heroic rev sorts before this file);
  - every hand INSERT row in the East revs has as many values as the INSERT names columns (R-1-W B1).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_lethtendris.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_dire_maul_kit as skeleton  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
LOGIC = MODULE_DIR / "LethtendrisLogic.h"
BOSS = MODULE_DIR / "boss_lethtendris_rework.cpp"
PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
REV = PENDING / "rev_lethtendris_dire_maul.sql"
EAST_REVS = (
    "rev_zevrim_thornhoof_dire_maul.sql", "rev_hydrospawn_dire_maul.sql", "rev_lethtendris_dire_maul.sql",
    "rev_alzzin_dire_maul.sql", "rev_alzzin_hard_mode_dire_maul.sql",
)

_AURA_DUMMY = 4
_AURA_MOD_DECREASE_SPEED = 33
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_EFFECT_APPLY_AURA = 6
_EFFECT_SCHOOL_DAMAGE = 2
_SCHOOL_FIRE = 4             # the row's school is a mask (1 << SpellSchools)
_SCHOOL_SHADOW = 32
_SCHOOL_ARCANE = 64

_NAMES = (
    "VOID_BOLT", "VOID_BOLT_HIT", "VOID_ARC", "VOID_ARC_HIT", "VOID_ARC_JUMP_HIT", "VOID_ARC_LOOK", "VOLLEY",
    "VOLLEY_HIT", "GORGED", "FLOW", "FLOW_WEB", "WITHDRAWAL", "MISSILES_HIT", "COME_BACK", "BLAST_WAVE",
    "BLAST_WAVE_HIT", "BLAST_WAVE_SLOW", "BLAST_WAVE_LOOK", "STARVED", "STARVED_HIT", "WEB_FLOOR",
)


def _logic_offset(name: str) -> int:
    found = re.findall(rf"\bSPELL_{name}\s*=\s*kSpellsLethtendris\.first \+ (\d+),", LOGIC.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0])


def _logic_int(name: str) -> int:
    found = re.findall(rf"\b{name}\s*=\s*(\d+)[;,]", LOGIC.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0])


def _field(effect, name):
    return effect[name] if isinstance(effect, dict) else getattr(effect, name)


def _effects(row) -> list:
    return [row[k] for k in ("effect1", "effect2", "effect3") if row.get(k)]


def _raw(row, key, default=0):
    return int(row["raw_overrides"].get(key, default))


def _top_level_groups(text: str) -> list:
    """The parenthesized groups at depth 0 of `text`, quotes respected ('' is an escaped quote)."""
    groups, depth, start, quoted = [], 0, 0, False
    for i, ch in enumerate(text):
        if quoted:
            quoted = ch != "'"
            continue
        if ch == "'":
            quoted = True
        elif ch == "(":
            depth += 1
            if depth == 1:
                start = i + 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                groups.append(text[start:i])
    return groups


def _value_count(row: str) -> int:
    """The number of comma-separated values in one VALUES row, quotes and nested parentheses respected."""
    count, depth, quoted = 1, 0, False
    for ch in row:
        if quoted:
            quoted = ch != "'"
            continue
        if ch == "'":
            quoted = True
        elif ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif ch == "," and depth == 0:
            count += 1
    return count


def insert_shape_problems(sql: str) -> list:
    """Every INSERT row whose value count differs from its column list, as (table, columns, values, row head)."""
    sql = re.sub(r"--[^\n]*", "", sql)
    problems = []
    for m in re.finditer(r"INSERT INTO `(\w+)` \((.*?)\) VALUES(.*?);", sql, re.S):
        columns = len(m.group(2).split(","))
        body = re.split(r"\bON DUPLICATE KEY\b", m.group(3))[0]
        for row in _top_level_groups(body):
            values = _value_count(row)
            if values != columns:
                problems.append((m.group(1), columns, values, row.strip()[:40]))
    return problems


class LethtendrisDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = skeleton._common()
        cls.reg = skeleton._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.creatures = {int(r["entry"]) for r in cls.reg.creature_templates}
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.src = (skeleton.PACKAGE / "lethtendris.py").read_text()

    def _id(self, name: str) -> int:
        found = re.findall(rf"^{name} = (\d+)", self.src, re.M)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def _spell(self, name: str):
        return self.spells[self._id(name)]

    def test_ids_agree_and_sit_in_the_slice(self):
        first, last = self.common.SPELL_SLICES["lethtendris"]
        self.assertEqual(first, 217370)
        for name in _NAMES:
            with self.subTest(name=name):
                value = self._id(name)
                self.assertEqual(value, first + _logic_offset(name))
                self.assertTrue(first <= value <= last)
                self.assertIn(value, self.spells)
        self.assertEqual(_logic_int("kSpellsUsed"), len(_NAMES))
        npc = self._id("NPC_WEB_FLOW")
        self.assertEqual(npc, _logic_int("NPC_WEB_FLOW"))
        self.assertIn(npc, self.creatures)
        self.assertTrue(301640 <= npc <= 301644)

    def test_loop_bars_are_kickable_shadow(self):
        for name, cast_ms in (("VOID_BOLT", 3000), ("VOID_ARC", 2500), ("VOLLEY", 3000)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(row["cast_time_ms"]), cast_ms)
                self.assertEqual(_raw(row, "InterruptFlags") & 0x08, 0x08)
                self.assertEqual(_raw(row, "PreventionType"), 1)
                self.assertEqual(int(row["school"]), _SCHOOL_SHADOW)
        for name, cast_ms in (("COME_BACK", 3000), ("BLAST_WAVE", 2000)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(row["cast_time_ms"]), cast_ms)
                self.assertEqual(_raw(row, "InterruptFlags"), 0)
                self.assertNotEqual(int(row["school"]), _SCHOOL_SHADOW, "never shares her kickable school")

    def test_hits_are_resolve_copies(self):
        for name, school in (("VOID_BOLT_HIT", _SCHOOL_SHADOW), ("VOID_ARC_HIT", _SCHOOL_SHADOW),
                             ("VOID_ARC_JUMP_HIT", _SCHOOL_SHADOW), ("VOLLEY_HIT", _SCHOOL_SHADOW),
                             ("MISSILES_HIT", _SCHOOL_ARCANE), ("BLAST_WAVE_HIT", _SCHOOL_FIRE),
                             ("STARVED_HIT", _SCHOOL_SHADOW)):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(int(row["school"]), school)
                self.assertEqual(int(_field(_effects(row)[0], "type")), _EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_raw(row, "AttributesEx3") & 0x20000000, 0x20000000, "ignores caster modifiers")

    def test_ruled_looks(self):
        self.assertEqual(_raw(self._spell("VOID_ARC_HIT"), "SpellVisualID_1"), 8990)
        self.assertEqual(_raw(self._spell("VOID_ARC_LOOK"), "SpellVisualID_1"), 8990)
        self.assertEqual(_raw(self._spell("MISSILES_HIT"), "SpellVisualID_1"), 271)
        self.assertEqual(_raw(self._spell("FLOW"), "SpellVisualID_1"), 12657)
        self.assertEqual(_raw(self._spell("GORGED"), "SpellVisualID_1"), 4056)
        for name in _NAMES:
            self.assertNotIn(_raw(self._spell(name), "SpellVisualID_1"), (36, 262), name)

    def test_gorged_and_withdrawal(self):
        gorged = self._spell("GORGED")
        eff = _effects(gorged)[0]
        self.assertEqual(int(_field(eff, "apply_aura")), _AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(_field(eff, "base_points")) + 1, 15)
        self.assertEqual(int(gorged["duration_ms"]), -1)
        self.assertEqual(_raw(gorged, "CumulativeAura"), 255)
        self.assertEqual(int(gorged["dispel"]), 0)
        withdrawal = self._spell("WITHDRAWAL")
        self.assertEqual(int(_field(_effects(withdrawal)[0], "apply_aura")), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(withdrawal["duration_ms"]), 20000)
        self.assertEqual(int(withdrawal["dispel"]), 0)
        # The script's base point is the whole amount (R-1-E nit: die_sides 1 made 4 stacks +201%).
        self.assertEqual(int(_field(_effects(withdrawal)[0], "die_sides")), 0)
        slow = self._spell("BLAST_WAVE_SLOW")
        self.assertEqual(int(_field(_effects(slow)[0], "apply_aura")), _AURA_MOD_DECREASE_SPEED)
        self.assertEqual(int(_field(_effects(slow)[0], "base_points")) + 1, -50)
        self.assertEqual(int(slow["duration_ms"]), 6000)

    def test_flow_channels(self):
        for name in ("FLOW", "FLOW_WEB"):
            with self.subTest(name=name):
                row = self._spell(name)
                self.assertEqual(_raw(row, "AttributesEx") & 0x4, 0x4, "channeled")
                self.assertEqual(_raw(row, "AttributesEx5") & 0x1, 0x1, "Blast Wave does not break it")
                self.assertEqual(_raw(row, "ChannelInterruptFlags"), 0)
                self.assertEqual(int(_field(_effects(row)[0], "apply_aura")), _AURA_DUMMY)

    def test_bindings(self):
        boss = self.edits[14327]
        self.assertEqual(boss["ScriptName"], "boss_lethtendris_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(boss["CreatureImmunitiesId"], -251)
        self.assertAlmostEqual(boss["HealthModifier"] * 2227, 415000, delta=50)
        pimgib = self.edits[14349]
        self.assertEqual(pimgib["ScriptName"], "npc_pimgib_rework")
        self.assertEqual(pimgib["AIName"], "")
        self.assertAlmostEqual(pimgib["HealthModifier"] * 2159, 5000, delta=10)
        cpp = BOSS.read_text()
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_lethtendris_rework,", cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_pimgib_rework,", cpp)
        self.assertIn('DireMaulTest::RegisterBoss("lethtendris"', cpp)

    def test_rev(self):
        sql = REV.read_text()
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 14327", sql)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 14349", sql)
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` = 2482990;", sql)
        self.assertIn("DELETE FROM `creature_formations` WHERE `leaderGUID` = 248299", sql)
        self.assertIn("(301499, 5, 6688, 'The Web'", sql)
        self.assertIn("(3016400, 301640, 429,", sql)
        groups = re.findall(r"^\(14327, (\d), 0, '", sql, re.M)
        self.assertEqual(sorted(int(g) for g in groups), list(range(6)))
        for line in sql.splitlines():
            self.assertLessEqual(len(line), 120, line)

    def test_off_floor_never_picked(self):
        # Rule 5 (R-1-E MINOR-3): Void Arc's first target and the missiles pick from her floor only.
        cpp = BOSS.read_text()
        body = cpp[cpp.index("Player* PickFight(ObjectGuid avoid) const"):]
        body = body[:body.index("\n    }\n")]
        self.assertIn("ExcludeOffFloor(anyone);", body)
        self.assertIn("_floor.Contains(DungeonKit::PlaneOf(unit), unit->GetPositionZ())", cpp)

    def test_pimgib_loot_once_per_fight(self):
        # R13 A: his deaths while she fights are emptied; her death fills the standing corpse once.
        cpp = BOSS.read_text()
        pimgib = cpp[cpp.index("struct npc_pimgib_rework"):]
        self.assertIn("me->loot.clear();", pimgib)
        self.assertIn("me->RemoveDynamicFlag(UNIT_DYNFLAG_LOOTABLE);", pimgib)
        self.assertIn("FillPimgibCorpse(pimgib, killer);", cpp)
        self.assertIn("loot.FillLoot(lootId, LootTemplates_Creature, looter, false, false, pimgib->GetLootMode(), "
                      "pimgib)", cpp)

    def test_web_and_stalker_spawn_on_heroic(self):
        sql = REV.read_text()
        self.assertIn("(3014990, 301499, 429, 0, 0, 3, 1,", sql)
        self.assertIn("(3016400, 301640, 429, 0, 0, 3, 1,", sql)

    def test_east_rev_insert_shapes(self):
        self.assertEqual(insert_shape_problems("INSERT INTO `t` (`a`, `b`) VALUES (1, 'x,(it''s'), (2);"),
                         [("t", 2, 1, "2")])
        for name in EAST_REVS:
            with self.subTest(rev=name):
                self.assertEqual(insert_shape_problems((PENDING / name).read_text()), [])


if __name__ == "__main__":
    unittest.main()
