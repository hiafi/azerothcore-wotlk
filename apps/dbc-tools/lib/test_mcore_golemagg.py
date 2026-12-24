"""
Molten Core build D8, Golemagg: source/npcs/molten_core/golemagg.py and
data/sql/updates/pending_db_world/rev_golemagg_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/GolemaggLogic.h and boss_golemagg_rework.cpp). The slices, the script names
and the skeleton's rev are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_golemagg.py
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

FILE = npcs.PACKAGE / "golemagg.py"
LOGIC = npcs.MODULE_DIR / "GolemaggLogic.h"
CPP = npcs.MODULE_DIR / "boss_golemagg_rework.cpp"
BRANDS_DT = npcs.PACKAGE / "brands.py"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_golemagg_molten_core.sql"

GOLEMAGG, CORE_RAGER = 11988, 11672
SPELLS = range(225480, 225491)
AURA_DUMMY, AURA_TAKEN = 4, 87
FIRE, PHYSICAL = 1 << 2, 1 << 0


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


class GolemaggDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = npcs.load_package()
        cls.common = npcs.load_common()
        cls.spells = {int(e["id"]): e for e in reg.spells if 225480 <= int(e["id"]) <= 225559}
        cls.scripts = {int(e["spell_id"]): e["ScriptName"] for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.minted = [int(r["entry"]) for r in reg.creature_templates if 302335 <= int(r["entry"]) <= 302339]
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.cpp = CPP.read_text(encoding="utf-8")
        cls.rev = npcs.statements(SQL)

    def _number(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _visual(self, spell_id: int) -> int:
        return int(self.spells[spell_id]["raw_overrides"].get("SpellVisualID_1") or 0)

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D8:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(2254\d\d),", self.logic)}
        self.assertEqual(sorted(ids.values()), list(SPELLS))
        self.assertEqual(sorted(self.spells), list(SPELLS))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                self.assertIn(name, self.cpp)
        self.assertEqual(self.minted, [])

    def test_the_bindings(self):
        self.assertEqual(self.edits[GOLEMAGG]["ScriptName"], "boss_golemagg_rework")
        self.assertEqual(self.edits[CORE_RAGER]["ScriptName"], dt.SCRIPT_RAGER)
        for entry in (GOLEMAGG, CORE_RAGER):
            self.assertEqual(self.edits[entry]["AIName"], "")
        self.assertIn(f'kRagerScript[] = "{dt.SCRIPT_RAGER}"', self.logic)
        self.assertIn(f"RegisterDungeonReworkCreatureAI({dt.SCRIPT_RAGER},", self.cpp)

    def test_the_hits_are_resolve_copies(self):
        hits = {dt.SPELL_SPLASH_HIT: FIRE, dt.SPELL_QUAKE_HIT: PHYSICAL, dt.SPELL_CHAIN_HIT: FIRE}
        self.assertEqual(self.scripts, {spell: RESOLVE_SCRIPT for spell in hits})
        for spell_id, school in hits.items():
            self.assertEqual(int(self.spells[spell_id]["school"]), school)

    def test_the_states(self):
        for spell_id, amount in ((dt.SPELL_CRUSTED, self._number("kCrustedTakenPct")),
                                 (dt.SPELL_OVERHEATED, self._number("kHeatTakenPct"))):
            with self.subTest(spell=spell_id):
                effect = self.spells[spell_id]["effect1"]
                self.assertEqual((effect["apply_aura"], _amount(effect), effect["misc_value"]),
                                 (AURA_TAKEN, amount, 127))
                self.assertEqual(int(self.spells[spell_id]["duration_ms"]), -1)
        self.assertEqual((dt.CRUSTED_TAKEN_PCT, dt.HEAT_TAKEN_PCT), (-50, 20))
        self.assertEqual(self.spells[dt.SPELL_OVERHEATED]["raw_overrides"]["CumulativeAura"],
                         self._number("kHeatCeiling"))
        self.assertEqual(self.spells[dt.SPELL_MOLTEN]["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(int(self.spells[dt.SPELL_SIC_MARK]["duration_ms"]), self._number("kSicMs"))

    def test_nothing_can_be_dispelled(self):
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertFalse(int(row.get("dispel") or 0))

    def test_inspire_is_the_brands(self):
        self.assertEqual(self._number("kInspiredPct"), _constants(BRANDS_DT).INSPIRE_DAMAGE_PCT)

    def test_the_looks(self):
        self.assertEqual({s: self._visual(s) for s in SPELLS}, {
            dt.SPELL_MOLTEN: visuals.GOL_SV_MOLTEN, dt.SPELL_CRUSTED: visuals.GOL_SV_CRUSTED,
            dt.SPELL_OVERHEATED: visuals.GOL_SV_OVERHEATED, dt.SPELL_SPLASH_HIT: visuals.GOL_SV_SPLASH,
            dt.SPELL_QUAKE_HIT: 0, dt.SPELL_QUAKE_LOOK: visuals.GOL_SV_EARTHQUAKE_SHAKE, dt.SPELL_CHAIN_HIT: 0,
            dt.SPELL_REFUSE_LOOK: visuals.GOL_SV_REFUSE_DOG, dt.SPELL_WOUND_LOOK: visuals.GOL_SV_REFUSE_WOUND,
            dt.SPELL_CRACK_LOOK: visuals.GOL_SV_CRUST_BREAK, dt.SPELL_SIC_MARK: visuals.GOL_SV_SIC,
        })

    def test_the_chains_warn_and_show_while_slack(self):
        self.assertEqual(self._number("kChainWarnMs"), 2000)
        self.assertIn("chain.line.SetLit(me, taut, Ms(Tune::kChainWarnMs));", self.cpp)
        self.assertIn("spec.cold = true;", self.cpp)
        self.assertIn("chain.look.Show(me, dog, me, false);", self.cpp)
        self.assertIn("chain.look.Burn(me, chain.line.Lit() || chain.line.Warning());", self.cpp)
        # Two end paths: a dog that is gone, and the end of the fight.
        self.assertEqual(self.cpp.count("chain.look.Drop(me);"), 2)

    def test_the_parks_are_for_tanks(self):
        # Without the role every other bot sees the circle as ground to leave; who parks never asks it.
        parks = re.findall(r"\.Park\([^;]*;", self.cpp)
        self.assertTrue(parks)
        for park in parks:
            self.assertIn(".Eligible(tanks)", park)

    def test_the_rev(self):
        c = self.common
        emotes = {n: int(v) for n, v in re.findall(r"\b(EMOTE_[A-Z]+)\s*=\s*(\d+),", self.logic)}
        lines = [c.boss_emote(emotes["EMOTE_CRUSTED"], "%s begins to harden into slag!"),
                 c.boss_emote(emotes["EMOTE_MOLTEN"], "%s begins to burn white-hot!"),
                 c.boss_emote(emotes["EMOTE_CRACK"], "%s begins to crack open!"),
                 c.boss_emote(emotes["EMOTE_SIC"], "%s begins to sic a Core Rager on $n!"),
                 c.boss_emote(emotes["EMOTE_OVERHEATED"], "%s begins to glow hotter than before!")]
        rendered = [" ".join(s.split()) for s in
                    c.creature_text_sql(GOLEMAGG, lines, "Golemagg - raid emote").split(";\n") if s]
        self.assertEqual(self.rev, [
            *rendered,
            f"UPDATE `creature_template_addon` SET `auras` = '20556' WHERE `entry` = {GOLEMAGG}",
            f"UPDATE `creature_template_addon` SET `auras` = '20553' WHERE `entry` = {CORE_RAGER}",
        ])


if __name__ == "__main__":
    unittest.main()
