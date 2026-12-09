"""
Dire Maul build WP-D12, Guard Fengus: source/npcs/dire_maul/guard_fengus.py against its C++
(modules/mod-dungeon-bosses src/DireMaul/FengusLogic.h, boss_guard_fengus_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Fengus's slice (218080-218091 of 218080-218139) and FengusLogic.h names the same ids; the stock
    Shield Charge 15749, Shield Bash 11972, Strike 15580, Frenzy 8269 and his gossip buff 22817 are never declared;
  - the bars (Shield Charge 2 s, Whirlwind 1 s) are not kickable; the registry hits are resolve copies; Strike is a
    Physical melee-class hit with the script's exact amount (dodge, parry and miss apply); Winded is the header's 5 s
    stun with 50% more damage taken; the mark is not dispellable and drops on a map change; the looks carry WP-V's
    GF_ ids;
  - the boss's binding: boss_guard_fengus_rework, SmartAI off, immunity set 1976 (the rev's row), 180,000 on the base
    row;
  - the SQL rev drops his eight SmartAI rows, writes text groups 1-7 (stock group 0 kept), the immunity row (-248
    without root, snare, freeze and daze, no stun) and trims his patrol to the twelve courtyard nodes.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_fengus.py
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
HEADER = MODULE_DIR / "FengusLogic.h"
SCRIPT = MODULE_DIR / "boss_guard_fengus_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_guard_fengus_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(218080, 218140)
(MARK, FEROCITY, STRIKE, CHARGE_CAST, CHARGE_HIT, CHARGE_LOOK, WINDED, SHRUG_LOOK, BLOOD_HEAL, WHIRL_CAST, WHIRL_HIT,
 WHIRL_LOOK) = range(218080, 218092)
FENGUS = 14321
BASE_HP = 2961
IMMUNITY = 1976
STOCK_MASK_248 = 1226206902

AURA_DUMMY, AURA_STUN, AURA_TAKEN = 4, 12, 87
EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL = 2, 10
RESOLVE = "spell_boss_mechanics_resolve"
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
MECH_ROOT, MECH_SNARE, MECH_FREEZE, MECH_DAZE, MECH_STUN = 1 << 7, 1 << 11, 1 << 13, 1 << 27, 1 << 12


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the wing builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "guard_fengus.py"):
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


class FengusDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == FENGUS]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(MARK, WHIRL_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsFengus\.first \+ (\d+)", _header())}
        self.assertEqual({MARK + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (15749, 11972, 15580, 8269, 22817):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bars(self):
        charge = self.spells[CHARGE_CAST]
        self.assertEqual(charge["cast_time_ms"], int(_header_number("kChargeWarnMs")))
        whirl = self.spells[WHIRL_CAST]
        self.assertEqual(whirl["cast_time_ms"], int(_header_number("kCourtWhirlWarnMs")))
        for bar in (CHARGE_CAST, WHIRL_CAST):
            self.assertEqual(_raw(self.spells[bar], "InterruptFlags"), 0, bar)
            self.assertEqual(_raw(self.spells[bar], "PreventionType"), 0, bar)
        self.assertGreaterEqual(charge["cast_time_ms"], 1500)              # the 1.5 s floor (ruling 102: HM7 1 s)

    def test_hits(self):
        for resolve in (CHARGE_HIT, WHIRL_HIT):
            self.assertIn((resolve, RESOLVE), self.scripts)
        strike = self.spells[STRIKE]
        self.assertEqual(strike["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(strike["effect1"]["base_points"], 0)
        self.assertEqual(_raw(strike, "DefenseType"), 2)                   # melee class: dodge, parry, miss
        self.assertFalse(_raw(strike, "Attributes") & 0x00200000)          # no NO_ACTIVE_DEFENSE
        self.assertFalse(_raw(strike, "AttributesEx3") & 0x00040000)       # no ALWAYS_HIT
        self.assertTrue(_raw(strike, "AttributesEx3") & 0x20000000)        # ignores his modifiers (rule 2)
        self.assertNotIn((STRIKE, RESOLVE), self.scripts)
        heal = self.spells[BLOOD_HEAL]
        self.assertEqual(heal["effect1"]["type"], EFFECT_HEAL)
        self.assertEqual(heal["effect1"]["base_points"], 0)

    def test_auras(self):
        mark = self.spells[MARK]
        self.assertEqual(mark["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(mark["dispel"], 0)
        self.assertTrue(_raw(mark, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        self.assertGreaterEqual(mark["duration_ms"],
                                int(_header_number("kMarkWaitMs")) + int(_header_number("kChaseMs")))
        winded = self.spells[WINDED]
        self.assertEqual(winded["effect1"]["apply_aura"], AURA_STUN)
        self.assertEqual(winded["effect2"]["apply_aura"], AURA_TAKEN)
        self.assertEqual(winded["effect2"]["base_points"] + 1, int(_header_number("kWindedDamageTakenPct")))
        self.assertEqual(winded["duration_ms"], int(_header_number("kWindedMs")))
        ferocity = self.spells[FEROCITY]
        self.assertEqual(ferocity["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(_raw(ferocity, "CumulativeAura"), int(_header_number("kStackCeiling")))

    def test_r20_ferocity_notes_match_the_header(self):
        # R20 D (user 2026-12-08, CLEAR1): heroic Blood in the Air gives one stack a blow and every mark drops every
        # stack (no half carry); the notes state the header's numbers.
        self.assertEqual(int(_header_number("kBloodStacksPerBlow")), 1)
        self.assertNotIn("_kept", _header())
        ferocity = self.spells[FEROCITY]["notes"]
        self.assertNotIn("half kept", ferocity)
        self.assertIn("one more a blow landed", ferocity)
        self.assertIn("one Ferocity stack", self.spells[BLOOD_HEAL]["notes"])

    def test_looks(self):
        looks = {
            MARK: "GF_MARK", FEROCITY: "GF_FEROCITY", CHARGE_LOOK: "GF_CHARGE", WINDED: "GF_WINDED",
            SHRUG_LOOK: "GF_SHRUG", BLOOD_HEAL: "GF_BLOOD_AIR", WHIRL_LOOK: "SK_WHIRL",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)

    def test_template(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_guard_fengus_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), IMMUNITY)
        self.assertNotIn("DamageModifier", cols)                         # the stock 7
        n, _ = _header_nh("kBossHealth")
        self.assertEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), int(n))
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_guard_fengus_rework", self.cpp)

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 14321 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 7;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 14321 AND `GroupID` BETWEEN 1 AND 7;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {FENGUS})
        groups = {int(g): int(t) for _, g, _, t in lines}
        self.assertEqual(groups, {1: 14, 2: 14, 3: 14, 4: 41, 5: 14, 6: 14, 7: 14})
        for name, group in (("EMOTE_STOCK_FRENZY", 0), ("YELL_AGGRO", 1), ("YELL_CHASE", 2), ("YELL_SHRUG", 3),
                            ("EMOTE_WINDED", 4), ("YELL_BLOOD", 5), ("YELL_YIELD", 6), ("YELL_DEATH", 7)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)

        immunity = re.search(r"\(1976, 0, 0, (\d+), ''", sql)
        self.assertTrue(immunity)
        mask = int(immunity.group(1))
        self.assertEqual(mask, STOCK_MASK_248 & ~(MECH_ROOT | MECH_SNARE | MECH_FREEZE | MECH_DAZE))
        self.assertFalse(mask & MECH_STUN)

        nodes = re.findall(r"\(2480790, (\d+), ([\d.]+), ([\d.]+), ([\d.]+), NULL,", sql)
        self.assertEqual([int(p) for p, _, _, _ in nodes], list(range(1, 13)))
        for _, x, y, z in nodes:
            self.assertTrue(9.0 <= float(z) <= 14.0, (x, y, z))              # the courtyard band
            self.assertTrue(313.8 <= float(x) <= 458.2 and 192.2 <= float(y) <= 319.8, (x, y))
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` = 2480790;", sql)


if __name__ == "__main__":
    unittest.main()
