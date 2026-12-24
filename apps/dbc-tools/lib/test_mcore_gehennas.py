"""
Molten Core build D3, Gehennas: source/npcs/molten_core/gehennas.py and data/sql/updates/pending_db_world/
rev_gehennas_molten_core.sql against the C++ they must agree with (modules/mod-dungeon-bosses src/MoltenCore/
GehennasLogic.h and boss_gehennas_rework.cpp). The slices, the script names and the skeleton's rev are
lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_gehennas.py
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
FILE = PACKAGE / "gehennas.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_gehennas_molten_core.sql"

SPELLS = range(225080, 225094)
AURA_STUN, AURA_RESISTANCE_PCT, AURA_HEALING_PCT = 12, 101, 118
EFFECT_SCHOOL_DAMAGE = 2
FIRE, SHADOW = 1 << 2, 1 << 5
CHANGE_MAP = 0x00080000
NO_IMMUNITIES = 0x20000000


def _constants() -> SimpleNamespace:
    """gehennas.py's top-level literals (the module itself only loads inside the registry)."""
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


def _amount(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect.get("die_sides") or 0)


class GehennasDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.reg = reg
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.logic = (MDB / "GehennasLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "boss_gehennas_rework.cpp").read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(dt, name)]

    def _tune(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D3:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.logic)}
        self.assertEqual(sorted(ids.values()), list(SPELLS))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                self.assertIn(name, self.cpp)
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertEqual(id_blocks.out_of_reservation("molten_core", {"spell": list(SPELLS)}), [])

    def test_the_bindings(self):
        edits = {}
        for value in vars(self.reg).values():
            if isinstance(value, list):
                for row in value:
                    if isinstance(row, dict) and row.get("entry") in (dt.GEHENNAS, dt.FLAMEWAKER) \
                            and "ScriptName" in row:
                        edits[int(row["entry"])] = row
        self.assertEqual({e: r["ScriptName"] for e, r in edits.items()},
                         {dt.GEHENNAS: common.SCRIPT_NAMES[dt.GEHENNAS], dt.FLAMEWAKER: dt.SCRIPT_FLAMEWAKER})
        for row in edits.values():
            self.assertEqual(row["AIName"], "")
        for script in (common.SCRIPT_NAMES[dt.GEHENNAS], dt.SCRIPT_FLAMEWAKER):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.cpp)

    def test_the_curse(self):
        curse = self._spell("SPELL_CURSE")
        self.assertEqual(int(curse["dispel"]), 2)
        self.assertEqual(curse["effect1"]["apply_aura"], AURA_HEALING_PCT)
        self.assertEqual(-_amount(curse["effect1"]), self._tune("kCurseHealingPct"))
        self.assertEqual(curse["raw_overrides"]["CumulativeAura"], self._tune("kCurseCap"))
        self.assertGreater(int(curse["duration_ms"]), 0)            # it must run out if a script ever fails
        self.assertIn((dt.SPELL_CURSE, dt.SCRIPT_CURSE), self.scripts)
        self.assertIn("RegisterBurnableCurse(SPELL_CURSE)", self.cpp)

    def test_the_drought_cannot_be_bought_off(self):
        drought = self._spell("SPELL_DROUGHT")
        self.assertEqual((drought["effect1"]["apply_aura"], _amount(drought["effect1"])), (AURA_HEALING_PCT, -100))
        self.assertTrue(int(drought["attributes"]) & NO_IMMUNITIES)
        self.assertEqual(int(drought["duration_ms"]), self._tune("kDroughtMs"))

    def test_only_the_curse_can_be_dispelled(self):
        for spell_id, row in self.spells.items():
            if spell_id != dt.SPELL_CURSE:
                with self.subTest(spell=spell_id):
                    self.assertFalse(int(row.get("dispel") or 0))

    def test_every_debuff_ends_with_the_map(self):
        for name in ("SPELL_CURSE", "SPELL_DROUGHT", "SPELL_FIST_STUN", "SPELL_SUNDER"):
            with self.subTest(spell=name):
                self.assertTrue(self._spell(name)["raw_overrides"]["AuraInterruptFlags"] & CHANGE_MAP)
                self.assertIn(name, re.search(r"void FightAuras.*?\n        }", self.cpp, re.S).group(0))

    def test_inspire_reaches_every_hit(self):
        """R-1-3 m-4: no percent hit reads the brand's aura (HANDOFF 3.5 rule 3)."""
        brands = (PACKAGE / "brands.py").read_text(encoding="utf-8")
        self.assertEqual(self._tune("kInspiredPct"),
                         int(re.search(r"^INSPIRE_DAMAGE_PCT = (\d+)", brands, re.M).group(1)))
        for percent in ("kFirePct", "kVolleyPct"):
            uses = [line for line in self.cpp.splitlines() if f"Tune::{percent}" in line
                    and not line.startswith("        float pct = ")]     # Fire's own default
            self.assertTrue(uses and all("Grown(" in line for line in uses), percent)

    def test_the_dead_are_raised_and_late_ones_join(self):
        """R-1-3 M-2, m-1: a corpse may be gone, and a forced spawn may appear only after the next pull."""
        for hook in ("OnReset", "UpdateIdle", "OnPull"):
            body = re.search(rf"void {hook}\(.*?\n        }}", self.cpp, re.S).group(0)
            self.assertIn("RaiseGuards();", body, hook)
        self.assertIn("Join(me->GetVictim())", re.search(r"void OnBeat\(.*?\n        }", self.cpp, re.S).group(0))
        self.assertIn("RaiseSpawns(me->GetMap(), kGuardSpawns", self.cpp)

    def test_the_hits(self):
        # The shared curse counts Fire hits by school: all four fires are Fire, the bolt is not.
        for name, school, resolve in (("SPELL_RAIN", FIRE, True), ("SPELL_RAIN_CURE", FIRE, False),
                                      ("SPELL_FIST", FIRE, True), ("SPELL_FIST_CURE", FIRE, False),
                                      ("SPELL_VOLLEY", SHADOW, False)):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["school"]), school)
                self.assertEqual(int(self._spell(name)["effect1"]["type"]), EFFECT_SCHOOL_DAMAGE)
                self.assertEqual((getattr(dt, name), RESOLVE_SCRIPT) in self.scripts, resolve)

    def test_the_clocks(self):
        for name, ms, constant in (("SPELL_RAIN_LOOK", dt.RAIN_BURN_MS, "kRainBurnMs"),
                                   ("SPELL_FIST_STUN", dt.FIST_STUN_MS, "kFistStunMs"),
                                   ("SPELL_SUNDER", dt.SUNDER_MS, "kSunderMs")):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["duration_ms"]), ms)
                self.assertEqual(self._tune(constant), ms)
        self.assertEqual(int(self._spell("SPELL_FIST_BAR")["cast_time_ms"]), self._tune("kFistWindupMs"))

    def test_the_sunder_and_the_stun(self):
        sunder = self._spell("SPELL_SUNDER")
        self.assertEqual((sunder["effect1"]["apply_aura"], -_amount(sunder["effect1"])),
                         (AURA_RESISTANCE_PCT, self._tune("kSunderArmorPct")))
        self.assertEqual(sunder["raw_overrides"]["CumulativeAura"], self._tune("kSunderMax"))
        self.assertEqual(self._spell("SPELL_FIST_STUN")["effect1"]["apply_aura"], AURA_STUN)

    def test_the_looks(self):
        for name, visual in (("SPELL_CURSE", visuals.GEH_SV_CURSE), ("SPELL_BURN_OFF", visuals.GEH_SV_BURN_OFF),
                             ("SPELL_RAIN_LOOK", visuals.GEH_SV_FIREFALL), ("SPELL_VOLLEY", visuals.GEH_SV_BOLT),
                             ("SPELL_VOLLEY_CAST", visuals.GEH_SV_VOLLEY), ("SPELL_FIST_BAR", visuals.GEH_SV_FIST)):
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    def test_the_parks_are_for_tanks(self):
        # Without the role every other bot sees the circle as ground to leave; who parks never asks it.
        parks = re.findall(r"\.Park\([^;]*;", self.cpp)
        self.assertTrue(parks)
        for park in parks:
            self.assertIn(".Eligible(tanks)", park)

    def test_the_flamewakers_are_tracked(self):
        join = re.search(r"uint32 Join\(.*?\n        }", self.cpp, re.S).group(0)
        self.assertIn("Mechanic::TrackUnit(me, guard);", join)

    def test_the_rev(self):
        texts = {"EMOTE_DROUGHT": "%s begins to wither the raid's life!",
                 "EMOTE_DROUGHT_ENDS": "%s releases his curse!", "EMOTE_DARK": "%s begins to gather the dark!"}
        groups = {n: int(v) for n, v in re.findall(r"\b(EMOTE_[A-Z_]+)\s*=\s*(\d+)", self.logic)}
        self.assertEqual(set(groups), set(texts))
        rendered = common.creature_text_sql(
            dt.GEHENNAS, [common.boss_emote(groups[n], t) for n, t in texts.items()], "Molten Core D3: Gehennas")
        self.assertIn(rendered, self.sql)
        rest = re.sub(r"^--.*$", "", self.sql.replace(rendered, ""), flags=re.M)
        self.assertEqual([" ".join(s.split()) for s in rest.split(";") if s.strip()], [
            f"DELETE FROM `smart_scripts` WHERE `entryorguid` = {dt.FLAMEWAKER} AND `source_type` = 0"])


if __name__ == "__main__":
    unittest.main()
