"""
Dire Maul build WP-D10, Guard Mol'dar: source/npcs/dire_maul/guard_moldar.py against its C++
(modules/mod-dungeon-bosses src/DireMaul/MoldarLogic.h, boss_guard_moldar_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Mol'dar's slice (217960-217979 of 217960-218019) and MoldarLogic.h names the same ids; the stock
    Shield Charge 15749, Shield Bash 11972, Frenzy 8269 and Strike 15580 are never declared;
  - the Bash's bar is the header's 2 s and not kickable; the registry hits are resolve copies; the Charge's hit is a
    script hit (base 0, single target, no resolve script); the lock riders interrupt a cast for the header's 4 s / 6 s;
  - Moxie, the frenzy, the knee, the Dazed look and the mark at the header's numbers; Moxie holds every heroic rise;
    the over-full heal is MOD_INCREASE_HEALTH with base 0; no fight aura is dispellable;
  - the boss's binding: boss_guard_moldar_rework, SmartAI off, immunity -251 (stock -248 + stun), 100,000 on the base
    row;
  - the SQL rev drops his eight SmartAI rows, keeps his stock text group 0 and writes groups 1-9 (yells, the crack a
    boss emote), and upserts the pillar and rubble objects with WP-V's displays.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_moldar.py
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
HEADER = MODULE_DIR / "MoldarLogic.h"
SCRIPT = MODULE_DIR / "boss_guard_moldar_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_guard_moldar_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217960, 218020)
(CHARGE_MARK, CHARGE_HIT, CHARGE_LOOK, PILLAR_HIT_LOOK, DAZED, BASH_CAST, BASH_HIT, BASH_LOCK, BASH_LOCK_HEROIC, MOXIE,
 MOXIE_HEROIC, KNEE, THE_DOOR, DOOR_FRENZY, DOOR_FRENZY_HEROIC, DOOR_OVERHEAL, DOOR_CRACK_LOOK, COURT_LANE_HIT,
 COURT_STOMP_HIT, COURT_DOOR_LOOK) = range(217960, 217980)
MOLDAR = 14326
BASE_HP = 2961
GO_PILLAR, GO_RUBBLE = 301510, 301511

AURA_DUMMY, AURA_INCREASE_HEALTH, AURA_DAMAGE_DONE, AURA_MELEE_HASTE = 4, 34, 79, 138
EFFECT_SCHOOL_DAMAGE, EFFECT_INTERRUPT_CAST = 2, 68
RESOLVE = "spell_boss_mechanics_resolve"
TARGET_UNIT_TARGET_ENEMY = 6
AURA_INTERRUPT_CHANGE_MAP = 0x00080000


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the wing builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "guard_moldar.py"):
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


def _amount(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect.get("die_sides", 0) or 0)


class MoldarDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == MOLDAR]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CHARGE_MARK, COURT_DOOR_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsMoldar\.first \+ (\d+)", _header())}
        self.assertEqual({CHARGE_MARK + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for name, spell_id in (("SPELL_CHARGE_HIT", CHARGE_HIT), ("SPELL_BASH_LOCK_HEROIC", BASH_LOCK_HEROIC),
                               ("SPELL_DOOR_OVERHEAL", DOOR_OVERHEAL), ("SPELL_COURT_DOOR_LOOK", COURT_DOOR_LOOK)):
            match = re.search(rf"\b{name}\s*=\s*kSpellsMoldar\.first \+ (\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(CHARGE_MARK + int(match.group(1)), spell_id, name)
        for stock in (15749, 11972, 8269, 15580, 22818):
            self.assertNotIn(stock, self.all_spell_ids)
        self.assertEqual(int(_header_number("SPELL_STOCK_STRIKE")), 15580)

    def test_bar(self):
        bar = self.spells[BASH_CAST]
        self.assertEqual(bar["cast_time_ms"], int(_header_number("kBashCastMs")))
        self.assertGreaterEqual(bar["cast_time_ms"], 1500)
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)

    def test_hits(self):
        for resolve in (BASH_HIT, COURT_LANE_HIT, COURT_STOMP_HIT):
            self.assertIn((resolve, RESOLVE), self.scripts)
        hit = self.spells[CHARGE_HIT]
        self.assertNotIn((CHARGE_HIT, RESOLVE), self.scripts)
        self.assertEqual(hit["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(hit["effect1"]["base_points"], 0)
        self.assertEqual(hit["effect1"]["implicit_target_a"], TARGET_UNIT_TARGET_ENEMY)
        self.assertIn("SPELL_CHARGE_HIT, &amount", self.cpp)               # CastCustomSpell with RefFlatOn
        for lock, name, heroic in ((BASH_LOCK, "kBashLockMs", False), (BASH_LOCK_HEROIC, "kBashLockMs", True)):
            s = self.spells[lock]
            self.assertEqual(s["effect1"]["type"], EFFECT_INTERRUPT_CAST)
            self.assertEqual(s["duration_ms"], int(_header_nh(name)[1 if heroic else 0]))

    def test_auras(self):
        n_moxie, h_moxie = _header_nh("kMoxiePct")
        for spell_id, pct in ((MOXIE, n_moxie), (MOXIE_HEROIC, h_moxie)):
            s = self.spells[spell_id]
            self.assertEqual(s["effect1"]["apply_aura"], AURA_DAMAGE_DONE)
            self.assertEqual(_amount(s["effect1"]), int(pct))
            self.assertEqual(s["effect2"]["apply_aura"], AURA_MELEE_HASTE)
            self.assertEqual(_amount(s["effect2"]), int(pct))
            self.assertGreaterEqual(_raw(s, "CumulativeAura"), int(_header_nh("kRises")[1]))
        n_haste, h_haste = _header_nh("kFrenzyHastePct")
        n_dmg, h_dmg = _header_nh("kFrenzyDamagePct")
        for spell_id, haste, dmg in ((DOOR_FRENZY, n_haste, n_dmg), (DOOR_FRENZY_HEROIC, h_haste, h_dmg)):
            s = self.spells[spell_id]
            self.assertEqual(s["effect1"]["apply_aura"], AURA_MELEE_HASTE)
            self.assertEqual(_amount(s["effect1"]), int(haste))
            self.assertEqual(s["effect2"]["apply_aura"], AURA_DAMAGE_DONE)
            self.assertEqual(_amount(s["effect2"]), int(dmg))
        self.assertEqual(self.spells[KNEE]["duration_ms"], int(_header_number("kKneeMs")))
        self.assertEqual(self.spells[DAZED]["duration_ms"], int(_header_number("kPillarStunMs")))
        self.assertEqual(self.spells[CHARGE_MARK]["duration_ms"], int(_header_number("kChargeMarkMs")))
        self.assertTrue(_raw(self.spells[CHARGE_MARK], "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        over = self.spells[DOOR_OVERHEAL]
        self.assertEqual(over["effect1"]["apply_aura"], AURA_INCREASE_HEALTH)
        self.assertEqual(over["effect1"]["base_points"], 0)
        for spell_id in (CHARGE_MARK, DAZED, MOXIE, MOXIE_HEROIC, KNEE, THE_DOOR, DOOR_FRENZY, DOOR_FRENZY_HEROIC,
                         DOOR_OVERHEAL):
            self.assertEqual(self.spells[spell_id]["dispel"], 0, spell_id)
            self.assertIsNotNone(self.spells[spell_id]["effect1"].get("apply_aura"), spell_id)
        for spell_id in (DAZED, KNEE, THE_DOOR):
            self.assertEqual(self.spells[spell_id]["effect1"]["apply_aura"], AURA_DUMMY, spell_id)

    def test_looks(self):
        looks = {
            CHARGE_MARK: "GM_MARK", CHARGE_LOOK: "GM_CHARGE", PILLAR_HIT_LOOK: "GM_PILLAR_HIT", BASH_CAST: "GM_BASH",
            MOXIE: "GM_MOXIE", MOXIE_HEROIC: "GM_MOXIE", KNEE: "GM_KNEE", DOOR_FRENZY: "GM_BREAK",
            DOOR_FRENZY_HEROIC: "GM_BREAK", DOOR_CRACK_LOOK: "GM_BREAK_2", COURT_DOOR_LOOK: "GM_PILLAR_HIT_2",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)

    def test_template(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_guard_moldar_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), -251)       # stock -248 + STUN (s3.5 D10)
        self.assertNotIn("DamageModifier", cols)                         # GM8: the stock melee and Strike
        n, _ = _header_nh("kBossHealth")
        self.assertEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), int(n))
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_guard_moldar_rework", self.cpp)

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 14326 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 7;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 14326 AND `GroupID` BETWEEN 1 AND 9;", sql)
        # R5 A: the inert stock option 5735/0 is hidden (deleted with its show conditions); the menu stays.
        self.assertIn("DELETE FROM `gossip_menu_option` WHERE `MenuID` = 5735 AND `OptionID` = 0;", sql)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 5735 AND "
                      "`SourceEntry` = 0;", sql)
        self.assertNotIn("INSERT INTO `gossip_menu_option`", sql)
        self.assertNotIn("DELETE FROM `gossip_menu`", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {MOLDAR})
        groups = {int(g): int(t) for _, g, _, t in lines}
        self.assertEqual(sorted(groups), list(range(1, 10)))
        self.assertEqual(groups.pop(6), 41)                              # the crack: a boss emote (rule 33)
        self.assertEqual(set(groups.values()), {14})
        for name, group in (("EMOTE_FRENZY", 0), ("YELL_AGGRO", 1), ("YELL_CHARGE", 2), ("YELL_PILLAR", 3),
                            ("YELL_RISE_FIRST", 4), ("YELL_RISE_LATER", 5), ("EMOTE_CRACK", 6), ("YELL_BREAK", 7),
                            ("YELL_YIELD", 8), ("YELL_DEATH", 9)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)
        objects = {int(e): (int(d), float(s)) for e, d, s in
                   re.findall(r"\((30151[01]), 5, (\d+), '[^']*', '', '', '', ([\d.]+),", sql)}
        self.assertEqual(objects[GO_PILLAR], (_visual("GODI_OGRE_POST"), _header_number("kPillarGoSize")))
        self.assertEqual(objects[GO_RUBBLE][0], _visual("GODI_GROUND_RUBBLE"))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"gameobject": [GO_PILLAR, GO_RUBBLE]}), [])


if __name__ == "__main__":
    unittest.main()
