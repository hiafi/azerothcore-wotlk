"""
Molten Core build D6, Baron Geddon: source/npcs/molten_core/geddon.py (spells 225320-225338, the binding of 12056) and
data/sql/updates/pending_db_world/rev_geddon_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/GeddonLogic.h and boss_baron_geddon_rework.cpp). The slices and the
registered script names are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_geddon.py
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
FILE = PACKAGE / "geddon.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_geddon_molten_core.sql"

SPELLS = range(225320, 225339)
SPAWN, PATH = 56655, 566550
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_TAKEN = 3, 4, 87
AURA_IS_DEBUFF = 0x04000000
FIRE = 1 << 2
MAGIC = 1
# creature_immunities -312 is his stock row: these mechanics and every Fire spell. -311 is the row without the school.
STOCK_IMMUNITIES, IMMUNITIES = -312, -311
IMMUNITY_SQL = REPO_ROOT / "data" / "sql" / "base" / "db_world" / "creature_immunities.sql"
MECHANIC_ROOT, MECHANIC_SNARE, MECHANIC_FREEZE = 7, 11, 13

EMOTES = [
    common.boss_emote(1, "%s begins to light another fuse!"),
    common.boss_emote(2, "%s begins to burn with a rising fire!"),
    common.boss_emote(3, "%s begins to call a wave of lava!"),
]


def _constants() -> SimpleNamespace:
    """geddon.py's top-level literals (the module itself only loads inside the registry)."""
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


def _statements(sql: str) -> list[str]:
    return [" ".join(s.split()) for s in re.sub(r"^--.*$", "", sql, flags=re.M).split(";\n") if s.strip()]


class GeddonDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.logic = (MDB / "GeddonLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "boss_baron_geddon_rework.cpp").read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(dt, name)]

    def _raw(self, name: str) -> dict:
        return self._spell(name)["raw_overrides"]

    def _number(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D6:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+),", self.logic)}
        self.assertEqual(sorted(ids.values()), list(SPELLS))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                self.assertRegex(self.cpp, rf"\b{name}\b")
        self.assertEqual(sorted(self.spells), list(SPELLS))

    def test_the_binding(self):
        self.assertIn("creature_template_columns(GEDDON, **boss_binding(GEDDON, CreatureImmunitiesId=IMMUNITY_ROW))",
                      FILE.read_text(encoding="utf-8"))
        self.assertEqual((dt.GEDDON, dt.IMMUNITY_ROW), (12056, IMMUNITIES))
        self.assertIn(f"RegisterSpellScript({dt.SCRIPT_IGNITE});", self.cpp)
        self.assertEqual({(s, script) for s, script in self.scripts if script != RESOLVE_SCRIPT},
                         {(dt.SPELL_IGNITE, dt.SCRIPT_IGNITE)})

    def test_nothing_slows_the_walk(self):
        """He is walked by his tank and walks down the ramp at 8 yd a second: no snare, root or freeze holds him."""
        rows = {int(m[0]): (int(m[1]), int(m[2])) for m in re.findall(
            r"\((-?\d+),(\d+),\d+,(\d+),", IMMUNITY_SQL.read_text(encoding="utf-8"))}
        school, mechanics = rows[IMMUNITIES]
        for mechanic in (MECHANIC_ROOT, MECHANIC_SNARE, MECHANIC_FREEZE):
            with self.subTest(mechanic=mechanic):
                self.assertTrue(mechanics >> mechanic & 1)
        self.assertEqual(school, 0)
        self.assertEqual(rows[STOCK_IMMUNITIES], (FIRE, mechanics))
        self.assertIn("spec.honorSlows = false;", self.cpp)

    def test_the_hits_are_resolve_copies(self):
        hits = {"SPELL_BOMB_BLAST", "SPELL_BOMB_SELF", "SPELL_BOMB_RAID", "SPELL_INFERNO_HIT", "SPELL_ARMAGEDDON_HIT",
                "SPELL_LAVA_HIT"}
        self.assertEqual({s for s, script in self.scripts if script == RESOLVE_SCRIPT},
                         {getattr(dt, name) for name in hits})
        # Seared raises Fire alone, so every hit of his must be it.
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row["school"]), FIRE)

    def test_the_clocks(self):
        for name, constant in (("SPELL_BOMB", "kFuseMs"), ("SPELL_SCORCHED", "kScorchedMs"),
                               ("SPELL_IGNITE", "kIgniteMs"), ("SPELL_SEARED", "kSearedMs"),
                               ("SPELL_INFERNO", "kInfernoMs")):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["duration_ms"]), self._number(constant))
        self.assertEqual(int(self._spell("SPELL_ARMAGEDDON")["cast_time_ms"]), self._number("kArmageddonMs"))
        self.assertEqual(int(self._spell("SPELL_IGNITE")["effect1"]["amplitude"]), self._number("kIgniteTickMs"))

    def test_no_kick_stops_armageddon(self):
        raw = self._raw("SPELL_ARMAGEDDON")
        self.assertEqual((raw["InterruptFlags"], raw["PreventionType"], raw["DefenseType"]), (0, 0, 0))

    def test_the_dispels(self):
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row.get("dispel") or 0), MAGIC if spell_id == dt.SPELL_IGNITE else 0)
        for name in ("SPELL_BOMB", "SPELL_SCORCHED", "SPELL_IGNITE", "SPELL_SEARED"):
            with self.subTest(spell=name):
                self.assertTrue(int(self._spell(name)["attributes"]) & AURA_IS_DEBUFF)

    def test_seared(self):
        effect = self._spell("SPELL_SEARED")["effect1"]
        self.assertEqual((effect["apply_aura"], _amount(effect), int(effect["misc_value"])),
                         (AURA_TAKEN, self._number("kSearedPct"), FIRE))
        self.assertEqual(self._raw("SPELL_SEARED")["CumulativeAura"], self._number("kSearedMax"))

    def test_ignite_is_the_scripts(self):
        self.assertEqual(self._spell("SPELL_IGNITE")["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertRegex(self.cpp, r"EFFECT_0,\s+SPELL_AURA_PERIODIC_DAMAGE")
        for name in ("SPELL_BOMB", "SPELL_SCORCHED", "SPELL_INFERNO", "SPELL_LAVA_FLOOR", "SPELL_LAVA_FLOOR_SMALL"):
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["effect1"]["apply_aura"], AURA_DUMMY)

    def test_every_targeted_spell_has_a_range(self):
        for spell_id, row in self.spells.items():
            if int(row["effect1"].get("implicit_target_a") or 0) in (common.TARGET_UNIT_TARGET_ANY, 6):
                with self.subTest(spell=spell_id):
                    self.assertGreater(float(row["range_yards"]), 0)

    def test_the_rev(self):
        texts = common.creature_text_sql(dt.GEDDON, EMOTES, "Molten Core D6: Baron Geddon")
        self.assertIn(texts, self.sql)
        self.assertEqual(_statements(self.sql.replace(texts, "")), [
            f"UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `guid` = {SPAWN} AND `id` = "
            f"{dt.GEDDON}",
            f"UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = {SPAWN}",
            f"DELETE FROM `waypoint_data` WHERE `id` = {PATH}"])
        # Group 0 is stock and stays.
        for group, name in enumerate(("EMOTE_SERVICE", "EMOTE_BOMB", "EMOTE_INFERNO", "EMOTE_WAVE")):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")

    def test_the_looks(self):
        for name, visual in (("SPELL_BOMB", visuals.GED_SV_BOMB), ("SPELL_BOMB_LOOK", visuals.GED_SV_EXPLOSION),
                             ("SPELL_BOMB_JUMP", visuals.GED_SV_JUMP), ("SPELL_SCORCHED", visuals.GED_SV_SCORCHED),
                             ("SPELL_INFERNO", visuals.GED_SV_INFERNO),
                             ("SPELL_INFERNO_PULSE", visuals.GED_SV_INFERNO_PULSE),
                             ("SPELL_ARMAGEDDON", visuals.GED_SV_ARMAGEDDON_NOVA),
                             ("SPELL_ARMAGEDDON_LOOK", visuals.GED_SV_ARMAGEDDON),
                             ("SPELL_WAVE_LOOK", visuals.GED_SV_LAVA_BREATH),
                             ("SPELL_LAVA_FLOOR", visuals.GED_SV_LAVA_FLOOR),
                             ("SPELL_LAVA_FLOOR_SMALL", visuals.GED_SV_LAVA_FLOOR_SMALL)):
            with self.subTest(spell=name):
                self.assertEqual(self._raw(name)["SpellVisualID_1"], visual)


if __name__ == "__main__":
    unittest.main()
