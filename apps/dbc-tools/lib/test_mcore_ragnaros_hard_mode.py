"""
Molten Core build D10H, the seven runes (Ragnaros, hard mode): source/npcs/molten_core/ragnaros_hard_mode.py and
data/sql/updates/pending_db_world/rev_seven_runes_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/SevenRunesLogic.h, BrandsLogic.h and ragnaros_hard_mode.cpp). The slices,
the script names and the skeleton's rev are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_ragnaros_hard_mode.py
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

from lib import test_mcore_npcs as npcs  # noqa: E402
from lib.dsl.dungeon_kit import RESOLVE_SCRIPT  # noqa: E402
from source.npcs.molten_core import _visuals as visuals  # noqa: E402

FILE = npcs.PACKAGE / "ragnaros_hard_mode.py"
LOGIC = npcs.MODULE_DIR / "SevenRunesLogic.h"
BRANDS = npcs.MODULE_DIR / "BrandsLogic.h"
CPP = npcs.MODULE_DIR / "ragnaros_hard_mode.cpp"
UPDATES = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
SQL = UPDATES / "rev_seven_runes_molten_core.sql"
RAGNAROS_SQL = UPDATES / "rev_ragnaros_molten_core.sql"

RAGNAROS = 11502
SPELLS = range(225800, 225804)
AURA_DUMMY, AURA_TAKEN = 4, 87
FIRE = 1 << 2
FOREVER = -1


def _constants(path: Path) -> SimpleNamespace:
    """A declaration file's top-level literals (the module itself only loads inside the registry)."""
    values = {}
    for node in ast.parse(path.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


dt = _constants(FILE)


def _amount(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect.get("die_sides") or 0)


class RagnarosHardModeDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = npcs.load_package()
        cls.common = npcs.load_common()
        cls.spells = {int(e["id"]): e for e in reg.spells if 225800 <= int(e["id"]) <= 225879}
        cls.scripts = {int(e["spell_id"]): e["ScriptName"] for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.minted = [int(r["entry"]) for r in reg.creature_templates if 302375 <= int(r["entry"]) <= 302384]
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.brands = BRANDS.read_text(encoding="utf-8")
        cls.cpp = CPP.read_text(encoding="utf-8")
        cls.rev = npcs.statements(SQL)

    def _number(self, name: str, text: str | None = None) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", text or self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D10H:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(2258\d\d),", self.logic)}
        self.assertEqual(sorted(ids.values()), list(SPELLS))
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertIn(f"kSpellLast = {SPELLS[-1]};", self.logic)
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                self.assertRegex(self.cpp, rf"\b{name}\b")

    def test_it_mints_no_creature(self):
        self.assertEqual(self.minted, [])

    def test_the_pulse(self):
        self.assertEqual(self.scripts, {dt.SPELL_LIVING_FLAME_HIT: RESOLVE_SCRIPT})
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row["school"]), FIRE)
                self.assertFalse(int(row.get("dispel") or 0))
        self.assertNotRegex(self.cpp, r"[Ww]eakened\s*=\s*true|\.Weakened\(\)|\.Weakened\(true\)")
        # The last stack is the pulse that reaches the ceiling.
        cap = self._number("kFlameStackCap")
        self.assertEqual(self._number("kFlameFirstPct") + (cap - 1) * self._number("kFlameStepPct"),
                         self._number("kFlameCeilingPct"))
        row = self.spells[dt.SPELL_LIVING_FLAME_STATE]
        self.assertEqual(int(row["raw_overrides"]["CumulativeAura"]), cap)
        self.assertEqual(row["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(int(row["duration_ms"]), FOREVER)

    def test_the_broken_runes(self):
        row = self.spells[dt.SPELL_BROKEN_RUNE]
        effect = row["effect1"]
        self.assertEqual((effect["apply_aura"], _amount(effect), effect["misc_value"]),
                         (AURA_TAKEN, self._number("kTakenPct", self.brands), 127))
        self.assertEqual(int(row["raw_overrides"]["CumulativeAura"]), 7)
        self.assertEqual(int(row["duration_ms"]), FOREVER)

    def test_the_looks(self):
        v = visuals
        looks = {s: int(self.spells[s]["raw_overrides"].get("SpellVisualID_1") or 0) for s in SPELLS}
        self.assertEqual(looks, {dt.SPELL_LIVING_FLAME_HIT: v.RAG_SV_LIVING_FLAME, dt.SPELL_LIVING_FLAME_STATE: 0,
                                 dt.SPELL_BROKEN_RUNE: v.RAG_SV_RUNE_BROKEN,
                                 dt.SPELL_RUNE_BURST: v.RAG_SV_TRAP_BURST})

    def test_the_texts(self):
        c = self.common
        texts = {n: int(v) for n, v in re.findall(r"\b((?:SAY|EMOTE)_[A-Z_]+)\s*=\s*(\d+),", self.logic)}
        self.assertEqual(sorted(texts.values()), [16, 17, 18])
        lines = [c.yell(texts["SAY_RISE"], "YOU HAVE BURNED A FIRELORD'S PATIENCE TO ASH! BEHOLD ME, AT MY FULL "
                                           "HEIGHT!"),
                 c.boss_emote(texts["EMOTE_RUNES"], "%s begins to draw the brands out of the raid!"),
                 c.boss_emote(texts["EMOTE_LIVING_FLAME"], "%s begins to burn the world around him!")]
        rendered = [" ".join(s.split()) for s in
                    c.creature_text_sql(RAGNAROS, lines, "Ragnaros - seven runes").split(";\n") if s]
        self.assertEqual(self.rev[:2], rendered)
        # D10's groups end where these begin.
        self.assertNotRegex(RAGNAROS_SQL.read_text(encoding="utf-8"), r"\(11502, 1[678],")
        for name in texts:
            self.assertRegex(self.cpp, rf"Talk\({name}\)")

    def test_blaz_runs_everywhere_but_in_the_phase(self):
        # Engine code no host test can run, so the wiring is read: a goal's bot runs from the Firesworn by default, the
        # brand switches it off only while the brands are being turned on him, and nobody else touches the switch.
        kit = (npcs.MODULE_DIR / "MoltenCoreKit.cpp").read_text(encoding="utf-8")
        header = (npcs.MODULE_DIR / "MoltenCoreKit.h").read_text(encoding="utf-8")
        self.assertRegex(header, r"\bbool flee = true;")
        self.assertRegex(header, r"\bfloat fleeYd = 6\.f;")
        self.assertIn("run.fleeYd = _spec.flee ? _spec.touchYd + 3.f : 0.f;", kit)
        self.assertRegex(kit, r"if \(_spec\.fleeYd > 0\.f\)\s*\{[^}]*_flee = Mechanic::Circle\(")
        switches = {path.name: re.findall(r"\.flee\s*=[^=;]*;", path.read_text(encoding="utf-8"))
                    for path in npcs.MODULE_DIR.glob("*.cpp")}
        self.assertEqual({name: found for name, found in switches.items() if found},
                         {"Brands.cpp": [".flee = !_turn;"]})
        # The numbers the posts are picked by are the march's.
        self.assertEqual(self._number("kFireswornTouchYd"), self._number("touchYd", header))
        self.assertEqual(self._number("kFireswornBurstYd"), 15)
        # Only a bot is sent.
        self.assertRegex(self.cpp, r"if \(MoltenCoreKit::IsBotPlayer\(goal\)\)\s*\{[^}]*_firesworn->post = Pick")

    def test_the_flame(self):
        entry = int(re.search(r"GO_RUNE_FLAME = (\d+);", self.logic).group(1))
        self.assertEqual(len(self.rev), 5)
        head, _, tail = self.rev[2].partition(" VALUES ")
        columns = re.findall(r"`(\w+)`", head.split("(", 1)[1])
        row = ast.literal_eval(tail.split(" ON DUPLICATE")[0])
        self.assertEqual(len(columns), len(row))
        values = dict(zip(columns, row))
        self.assertEqual((values["entry"], values["type"], values["displayId"], values["size"]),
                         (entry, 5, visuals.RAG_GODI_RUNE_FIRE, 0.6))
        self.assertEqual(self.rev[3], f"DELETE FROM `gameobject_template_addon` WHERE `entry` = {entry}")


if __name__ == "__main__":
    unittest.main()
