"""
Molten Core build D2, Magmadar: source/npcs/molten_core/magmadar.py (spells 225000-225013, creature_template 11982)
and data/sql/updates/pending_db_world/rev_magmadar_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/MagmadarLogic.h). The slices, the script names and the skeleton's rev are
lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_magmadar.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl.dungeon_kit import RESOLVE_SCRIPT  # noqa: E402
from source.npcs.molten_core import _common as common  # noqa: E402
from source.npcs.molten_core import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "molten_core"
FILE = PACKAGE / "magmadar.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_magmadar_molten_core.sql"

BOSS = 11982
SPELLS = range(225000, 225014)
AURA_PERIODIC, AURA_DUMMY, AURA_FEAR, AURA_PROC, AURA_SCALE = 3, 4, 7, 42, 61
AURA_TAKEN, AURA_MELEE_HASTE = 87, 138
TAKE_DAMAGE, CHANGE_MAP = 0x2, 0x00080000
NO_IMMUNITIES = common.ATTR0_NO_IMMUNITIES


def _constants() -> SimpleNamespace:
    """magmadar.py's top-level literals (the module itself only loads inside the registry)."""
    values = {}
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


dt = _constants()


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


def _effects(row: dict) -> list[dict]:
    return [row[key] for key in ("effect1", "effect2", "effect3") if row.get(key)]


def _amount(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect.get("die_sides") or 0)


class MagmadarDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.edits = reg.creature_template_edits
        cls.procs = {int(e["SpellId"]): e for e in reg.spell_procs if int(e["SpellId"]) in SPELLS}
        cls.logic = (MDB / "MoltenCore" / "MagmadarLogic.h").read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")

    def _number(self, name: str) -> float:
        found = re.search(rf"\b{name} = (-?[\d.]+)f?;", self.logic)
        self.assertIsNotNone(found, name)
        return float(found.group(1))

    def _raw(self, spell: int) -> dict:
        return self.spells[spell]["raw_overrides"]

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D2:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_ids_match_the_cpp(self):
        cpp = {name: int(value) for name, value in re.findall(r"^\s+(SPELL_\w+)\s+= (\d+),", self.logic, re.M)}
        ours = {name: value for name, value in vars(dt).items() if name.startswith("SPELL_")}
        self.assertEqual(cpp, ours)
        self.assertEqual(sorted(ours.values()), list(SPELLS))
        self.assertEqual(set(self.spells), set(SPELLS))

    def test_numbers_match_the_cpp(self):
        pairs = {
            "kMarkMs": dt.BOMB_MARK_MS, "kFrenzyMs": dt.FRENZY_MS, "kFrenzyHastePct": dt.FRENZY_HASTE_PCT,
            "kBreathCastMs": dt.BREATH_CAST_MS, "kScorchedMs": dt.SCORCHED_MS, "kScorchedPct": dt.SCORCHED_PCT,
            "kHowlCastMs": dt.HOWL_CAST_MS, "kPanicMs": dt.PANIC_MS, "kPanicHeroicMs": dt.PANIC_HEROIC_MS,
            "kSpitChancePct": dt.SPIT_CHANCE_PCT, "kSpitHundredths": dt.SPIT_HUNDREDTHS,
            "kSpitTickMs": dt.SPIT_TICK_MS, "kSpitMs": dt.SPIT_MS, "kSpitStacks": dt.SPIT_STACKS,
        }
        for name, value in pairs.items():
            self.assertEqual(self._number(name), value, name)

    def test_the_boss_is_bound_and_his_health_left_alone(self):
        edits = [e for e in self.edits if int(e["entry"]) == BOSS]
        self.assertEqual(len(edits), 1)
        self.assertIn("boss_magmadar_rework", str(edits[0]))
        self.assertNotIn("HealthModifier", str(edits[0]))

    def test_every_player_spell_reaches(self):
        # A row with no range (range index 0) fails without a word on anyone but the caster.
        for spell in (dt.SPELL_BOMB_MARK, dt.SPELL_SCORCHED, dt.SPELL_PANIC, dt.SPELL_PANIC_HEROIC,
                      dt.SPELL_MAGMA_SPIT_BURN):
            self.assertEqual(self.spells[spell]["range_yards"], 100.0, spell)
            self.assertTrue(self._raw(spell)["AuraInterruptFlags"] & CHANGE_MAP, spell)

    def test_the_hits_are_resolve_copies(self):
        for spell in (dt.SPELL_POOL_BURN, dt.SPELL_BREATH_HIT, dt.SPELL_BURST_HIT):
            self.assertIn((spell, RESOLVE_SCRIPT), self.scripts)
            self.assertEqual(int(self.spells[spell]["school"]), 1 << 2, spell)

    def test_the_bars_cannot_be_kicked(self):
        for spell, ms in ((dt.SPELL_BREATH_BAR, dt.BREATH_CAST_MS), (dt.SPELL_HOWL_BAR, dt.HOWL_CAST_MS)):
            self.assertEqual(self.spells[spell]["cast_time_ms"], ms)
            self.assertEqual(self._raw(spell)["InterruptFlags"], 0)
            self.assertEqual(self._raw(spell)["PreventionType"], 0)

    def test_panic(self):
        for spell, ms in ((dt.SPELL_PANIC, dt.PANIC_MS), (dt.SPELL_PANIC_HEROIC, dt.PANIC_HEROIC_MS)):
            row = self.spells[spell]
            self.assertEqual(row["duration_ms"], ms)
            self.assertEqual(row["dispel"], 1)              # Magic
            self.assertEqual(row["mechanic"], 5)            # Fear: the fear breaks and wards answer it
            self.assertFalse(int(row["attributes"]) & NO_IMMUNITIES)
            self.assertEqual(int(_effects(row)[0]["apply_aura"]), AURA_FEAR)
            self.assertTrue(self._raw(spell)["AuraInterruptFlags"] & TAKE_DAMAGE)
            self.assertIn((spell, dt.SCRIPT_FLIGHT), self.scripts)
        flight = (MDB / "Kit" / "DungeonKitFlight.h").read_text(encoding="utf-8")
        self.assertIn(f'kStraightFlightScript[] = "{dt.SCRIPT_FLIGHT}"', flight)

    def test_frenzy_is_an_enrage_with_no_breath_of_its_own(self):
        row = self.spells[dt.SPELL_FRENZY]
        self.assertEqual(row["dispel"], 9)
        self.assertEqual([int(e["apply_aura"]) for e in _effects(row)], [AURA_MELEE_HASTE, AURA_SCALE])
        self.assertEqual(_amount(_effects(row)[0]), dt.FRENZY_HASTE_PCT)

    def test_scorched(self):
        effect = _effects(self.spells[dt.SPELL_SCORCHED])[0]
        self.assertEqual(int(effect["apply_aura"]), AURA_TAKEN)
        self.assertEqual(effect["misc_value"], 1 << 2)
        self.assertEqual(_amount(effect), dt.SCORCHED_PCT)
        # It has run out before its tank's next turn, 40 s later.
        self.assertLess(dt.SCORCHED_MS, 40000)

    def test_magma_spit(self):
        passive, burn = self.spells[dt.SPELL_MAGMA_SPIT], self.spells[dt.SPELL_MAGMA_SPIT_BURN]
        self.assertEqual(int(_effects(passive)[0]["apply_aura"]), AURA_PROC)
        self.assertEqual(_effects(passive)[0]["trigger_spell"], dt.SPELL_MAGMA_SPIT_BURN)
        proc = self.procs[dt.SPELL_MAGMA_SPIT]
        self.assertEqual((proc["ProcFlags"], proc["Chance"], proc["HitMask"]), (0x28, 20.0, 0x3))
        self.assertEqual(self._raw(dt.SPELL_MAGMA_SPIT)["ProcTypeMask"], proc["ProcFlags"])
        self.assertEqual(int(_effects(burn)[0]["apply_aura"]), AURA_PERIODIC)
        self.assertEqual(_amount(_effects(burn)[0]), dt.SPIT_HUNDREDTHS)
        self.assertEqual(self._raw(dt.SPELL_MAGMA_SPIT_BURN)["EffectMiscValueB_1"], dt.SPIT_HUNDREDTHS)
        self.assertEqual(self._raw(dt.SPELL_MAGMA_SPIT_BURN)["CumulativeAura"], dt.SPIT_STACKS)
        self.assertIn((dt.SPELL_MAGMA_SPIT_BURN, dt.SCRIPT_REFFLAT), self.scripts)

    def test_every_percent_is_out_of_potency(self):
        for spell, row in self.spells.items():
            for effect in _effects(row):
                if int(effect.get("base_points") or 0):
                    self.assertTrue(effect.get("_potency_excluded"), spell)

    def test_the_looks(self):
        looks = {
            dt.SPELL_BOMB_MARK: visuals.MAG_SV_BOMB_STATE, dt.SPELL_FRENZY: visuals.MAG_SV_FRENZY,
            dt.SPELL_BREATH_BAR: visuals.MAG_SV_BREATH, dt.SPELL_SCORCHED: visuals.MAG_SV_SCORCHED,
            dt.SPELL_BURST_LOOK: visuals.MAG_SV_NOVA, dt.SPELL_HOWL_BAR: visuals.MAG_SV_FEAR,
            dt.SPELL_PANIC: visuals.MAG_SV_FEAR_STATE, dt.SPELL_PANIC_HEROIC: visuals.MAG_SV_FEAR_STATE,
            dt.SPELL_FUSE_LOOK: visuals.MAG_SV_FUSE, dt.SPELL_MAGMA_SPIT_BURN: visuals.MAG_SV_SPIT_STACKS,
        }
        for spell, visual in looks.items():
            self.assertEqual(self._raw(spell)["SpellVisualID_1"], visual, spell)

    def test_the_rev(self):
        texts = common.creature_text_sql(BOSS, [
            common.boss_emote(1, '%s begins to howl!'),
            common.boss_emote(2, '%s begins to breathe fire!'),
            common.boss_emote(3, '%s begins to spit molten rock!'),
        ], 'Molten Core build: Magmadar')
        self.assertIn(texts, self.sql)
        groups = {name: int(value) for name, value in re.findall(r"^\s+(EMOTE_\w+)\s+= (\d+),", self.logic, re.M)}
        self.assertEqual(groups, {"EMOTE_FRENZY": 0, "EMOTE_HOWL": 1, "EMOTE_BREATH": 2, "EMOTE_BOMB": 3})
        self.assertIn(f"UPDATE `creature_template_addon` SET `auras` = '{dt.SPELL_MAGMA_SPIT}' WHERE `entry` = {BOSS};",
                      self.sql)
        # Nothing but his own rows.
        statements = [line for line in self.sql.splitlines() if re.match(r"(DELETE|INSERT|UPDATE|REPLACE)\b", line)]
        self.assertEqual(len(statements), 3)
        for row in re.findall(r"^\((\d+),", self.sql, re.M):
            self.assertEqual(int(row), BOSS)


if __name__ == "__main__":
    unittest.main()
