"""
Zul'Gurub build WP-D1H, High Priestess Jeklik's hard mode (The low flight): source/npcs/zul_gurub/jeklik_hard_mode.py
(the spell 215470), the D1H rev (the low flight's yell) and the C++ they must agree with (modules/mod-dungeon-bosses
src/ZulGurub/JeklikHardModeLogic.h and jeklik_hard_mode.cpp; D1's JeklikLogic.h names the text group).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_jeklik_hard_mode.py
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
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "jeklik_hard_mode.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "JeklikHardModeLogic.h"
D1_LOGIC = MDB / "JeklikLogic.h"
SCRIPT = MDB / "jeklik_hard_mode.cpp"
PENDING_SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"

SLICE = range(215470, 215500)
D1H_CREATURES = range(301404, 301410)
EFFECT_APPLY_AURA, AURA_DUMMY = 6, 4
WRONG_VISUALS = {0, 4251, 7305}


def _dt_constants() -> SimpleNamespace:
    """jeklik_hard_mode.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


hm = _dt_constants()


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


def _d1h_rev() -> str:
    for path in sorted(PENDING_SQL.glob("rev_*.sql")):
        text = path.read_text(encoding="utf-8")
        if text.startswith("-- Zul'Gurub build WP-D1H:"):
            return text
    raise AssertionError("no D1H rev in data/sql/updates/pending_db_world")


class JeklikHardModeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]) for e in reg.creature_templates}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.d1_logic = D1_LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = _d1h_rev()
        cls.ids = {name: int(v) for name, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+),", cls.logic)}

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "").rstrip("f")

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), [hm.SPELL_HIREEKS_EMBRACE])
        self.assertEqual(sorted(self.spells), list(range(SLICE.start, SLICE.start + len(self.spells))))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(self.ids, {"SPELL_HIREEKS_EMBRACE": hm.SPELL_HIREEKS_EMBRACE})
        self.assertIn("kSpellSlice = ZulGurubRework::kSpellsJeklikHardMode", self.logic)

    def test_no_creature_is_minted(self):
        # The shade, riders, bats and fire stalkers are D1's; the top of Jeklik's range stays free.
        self.assertEqual(self.creatures & set(D1H_CREATURES), set())

    def test_the_embrace(self):
        spell = self.spells[hm.SPELL_HIREEKS_EMBRACE]
        self.assertEqual(spell["effect1"]["type"], EFFECT_APPLY_AURA)
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(spell["dispel"], 0)
        self.assertEqual(spell["duration_ms"], -1)
        self.assertEqual(spell["raw_overrides"]["SpellVisualID_1"], visuals.JK_SHADE_AURA)
        self.assertNotIn(spell["raw_overrides"]["SpellVisualID_1"], WRONG_VISUALS)
        self.assertEqual(self.scripts, set())       # look only: no spell script
        # Cast at the takeover, reasserted each beat, removed at the end (RB-1).
        self.assertIn("me->CastSpell(me, SPELL_HIREEKS_EMBRACE, true)", self.script)
        self.assertIn("RemoveAurasDueToSpell(SPELL_HIREEKS_EMBRACE)", self.script)

    def test_the_hooks_are_registered(self):
        self.assertIn("ZgJeklik::RegisterJeklikHardMode(", self.script)
        self.assertIn("ZgTest::RegisterBoss(ZgJeklikHardMode::kKey,", self.script)
        self.assertIn('char constexpr kKey[] = "jeklikhm";', self.logic)

    def test_the_rulings_numbers(self):
        # Rulings 31, 35, 36, 38: the threshold, the fire, the lanes, the Shriek, the wake.
        self.assertEqual(self._tune("kThresholdPct"), "30.")
        self.assertEqual(self._tune("kFireLifeMs"), "300000")
        self.assertEqual(self._tune("kLowFlightFireLifeMs"), "60000")  # GAP-1, ruling 2 A
        self.assertEqual(self._tune("kLowFlightMaxFirePatches"), "225")
        self.assertEqual(self._tune("kLaneLengthYd"), "20.")
        self.assertEqual(self._tune("kDiveEveryMs"), "8000")
        self.assertEqual(self._tune("kShriekEveryMs"), "30000")
        self.assertEqual(self._tune("kWakeLifeMs"), "D1::kWakeMs")
        self.assertEqual(self._tune("kDivesPerSnatch"), "3")
        self.assertEqual(self._tune("kSnatchDamageTakenPct"), "200.")
        self.assertEqual(self._tune("kSnatchDropPct"), "0.")

    def test_the_yell(self):
        rows = re.findall(r"\(14517, (\d+), 0, '((?:[^']|'')*)', (\d+), 0, 100, 0, 0, 0, (\d+), (\d+),", self.sql)
        self.assertEqual(len(rows), 1)
        group, text, kind, broadcast, rng = rows[0]
        self.assertEqual(int(group), 10)
        self.assertEqual(text.replace("''", "'"), "Hir'eek... take me!")
        self.assertEqual(int(kind), 14)         # a yell (SPEC Lines: "New yell")
        self.assertEqual(int(broadcast), 0)
        self.assertEqual(int(rng), 3)           # the whole instance (Df-27)
        self.assertIn("`GroupID` = 10;", self.sql)
        self.assertRegex(self.d1_logic, r"\bSAY_LOW_FLIGHT\s*=\s*10,")
        self.assertIn("fight.Say(ZgJeklik::SAY_LOW_FLIGHT)", self.script)


if __name__ == "__main__":
    unittest.main()
