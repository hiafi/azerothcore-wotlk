"""
Molten Core build D4, Garr: source/npcs/molten_core/garr.py and
data/sql/updates/pending_db_world/rev_garr_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/GarrLogic.h and boss_garr_rework.cpp). The slices, the script names and the
skeleton's rev are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_garr.py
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

FILE = npcs.PACKAGE / "garr.py"
LOGIC = npcs.MODULE_DIR / "GarrLogic.h"
CPP = npcs.MODULE_DIR / "boss_garr_rework.cpp"
BRANDS_DT = npcs.PACKAGE / "brands.py"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_garr_molten_core.sql"
IMMUNITY_SQL = REPO_ROOT / "data" / "sql" / "base" / "db_world" / "creature_immunities.sql"

GARR, FIRESWORN = 12057, 12099
GARR_SPAWN = 56609
SPELLS = range(225160, 225172)
IMMUNITIES = -311                   # his stock row: every hold, a banish too, and no school
AURA_DUMMY, AURA_SLOW, AURA_SCALE, AURA_MECHANIC, AURA_TAKEN, AURA_HASTE = 4, 33, 61, 77, 87, 138
MECHANIC_ROOT, MECHANIC_SNARE, MECHANIC_STUN, MECHANIC_FREEZE, MECHANIC_BANISH = 7, 11, 12, 13, 18
AURA_IS_DEBUFF = 0x04000000
FIRE, ARCANE = 1 << 2, 1 << 6
MAGIC = 1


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


class GarrDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = npcs.load_package()
        cls.common = npcs.load_common()
        cls.spells = {int(e["id"]): e for e in reg.spells if 225160 <= int(e["id"]) <= 225239}
        cls.scripts = {int(e["spell_id"]): e["ScriptName"] for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.minted = [int(r["entry"]) for r in reg.creature_templates if 302285 <= int(r["entry"]) <= 302294]
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.cpp = CPP.read_text(encoding="utf-8")
        cls.rev = npcs.statements(SQL)

    def _number(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _effect(self, spell_id: int, index: int = 1) -> tuple[int, int, int]:
        effect = self.spells[spell_id][f"effect{index}"]
        return int(effect["apply_aura"]), _amount(effect), int(effect.get("misc_value") or 0)

    def _visual(self, spell_id: int) -> int:
        return int(self.spells[spell_id]["raw_overrides"].get("SpellVisualID_1") or 0)

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D4:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(2251\d\d),", self.logic)}
        self.assertEqual(sorted(ids.values()), list(SPELLS))
        self.assertEqual(sorted(self.spells), list(SPELLS))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                self.assertRegex(self.cpp, rf"\b{name}\b")
        self.assertEqual(self.minted, [])

    def test_the_bindings(self):
        self.assertEqual(self.edits[GARR]["ScriptName"], "boss_garr_rework")
        self.assertEqual(self.edits[FIRESWORN]["ScriptName"], dt.SCRIPT_FIRESWORN)
        for entry in (GARR, FIRESWORN):
            self.assertEqual(self.edits[entry]["AIName"], "")
        self.assertIn(f'kFireswornScript[] = "{dt.SCRIPT_FIRESWORN}"', self.logic)
        self.assertIn(f"RegisterDungeonReworkCreatureAI({dt.SCRIPT_FIRESWORN},", self.cpp)
        # The eight together swing as hard as he does (DamageModifier 18).
        self.assertEqual(float(self.edits[FIRESWORN]["DamageModifier"]) * 8, 18.0)

    def test_nothing_slows_the_walk(self):
        """His tank walks him: no snare, root, stun or freeze may hold him, and a Fire raid may hurt him."""
        rows = {int(m[0]): (int(m[1]), int(m[2])) for m in re.findall(
            r"\((-?\d+),(\d+),\d+,(\d+),", IMMUNITY_SQL.read_text(encoding="utf-8"))}
        school, mechanics = rows[IMMUNITIES]
        for mechanic in (MECHANIC_ROOT, MECHANIC_SNARE, MECHANIC_STUN, MECHANIC_FREEZE):
            with self.subTest(mechanic=mechanic):
                self.assertTrue(mechanics >> mechanic & 1)
        self.assertEqual(school, 0)
        self.assertNotIn("CreatureImmunitiesId", self.edits[GARR])
        # The march is slowed by nobody either.
        self.assertIn("spec.chase.honorSlows = false;", self.cpp)

    def test_the_hits_are_resolve_copies(self):
        hits = {dt.SPELL_ERUPTION_HIT: FIRE, dt.SPELL_MASSIVE_HIT: FIRE, dt.SPELL_PULSE_HIT: ARCANE}
        self.assertEqual(self.scripts, {spell: RESOLVE_SCRIPT for spell in hits})
        for spell_id, school in hits.items():
            self.assertEqual(int(self.spells[spell_id]["school"]), school)

    def test_the_states(self):
        self.assertEqual(self._effect(dt.SPELL_CRACKED), (AURA_TAKEN, self._number("kCrackedTakenPct"), 127))
        self.assertEqual(int(self.spells[dt.SPELL_CRACKED]["duration_ms"]), self._number("kCrackedMs"))
        self.assertEqual(self._effect(dt.SPELL_CRACKED_HEROIC),
                         (AURA_TAKEN, self._number("kCrackedHeroicTakenPct"), 127))
        self.assertEqual(self._effect(dt.SPELL_FRENZY)[:2], (AURA_HASTE, self._number("kFrenzyHastePct")))
        self.assertEqual(self._effect(dt.SPELL_FRENZY, 2)[:2], (AURA_SCALE, dt.FRENZY_SCALE_PCT))
        self.assertEqual(self._effect(dt.SPELL_CALLED)[:2], (AURA_SCALE, dt.SWELL_PCT))
        self.assertEqual(self._effect(dt.SPELL_CALLED, 2), (AURA_MECHANIC, 0, MECHANIC_BANISH))
        self.assertEqual(self._effect(dt.SPELL_QUICKENING)[0], AURA_DUMMY)
        for spell_id, stacks in ((dt.SPELL_FRENZY, "kFrenzyMax"), (dt.SPELL_CRACKED_HEROIC, "kCrackedCeiling")):
            self.assertEqual(self.spells[spell_id]["raw_overrides"]["CumulativeAura"], self._number(stacks))
        for spell_id in (dt.SPELL_FRENZY, dt.SPELL_CRACKED_HEROIC, dt.SPELL_CALLED, dt.SPELL_QUICKENING):
            self.assertEqual(int(self.spells[spell_id]["duration_ms"]), -1)

    def test_the_shackles(self):
        for spell_id in (dt.SPELL_SHACKLES, dt.SPELL_SHACKLES_URGENT):
            with self.subTest(spell=spell_id):
                row = self.spells[spell_id]
                self.assertEqual(self._effect(spell_id)[:2], (AURA_SLOW, -self._number("kShacklesSlowPct")))
                self.assertEqual(int(row["duration_ms"]), self._number("kShacklesMs"))
                self.assertEqual((int(row["dispel"]), int(row["mechanic"])), (MAGIC, MECHANIC_SNARE))
                self.assertTrue(int(row["attributes"]) & AURA_IS_DEBUFF)

    def test_nothing_else_can_be_dispelled(self):
        for spell_id, row in self.spells.items():
            if spell_id not in (dt.SPELL_SHACKLES, dt.SPELL_SHACKLES_URGENT):
                with self.subTest(spell=spell_id):
                    self.assertFalse(int(row.get("dispel") or 0))

    def test_the_kite_has_one_floor(self):
        """R-1-3 M-1: two areas are a union, and a second Within replaces the first."""
        walk = re.search(r"void Walk\(.*?\n        }", self.cpp, re.S).group(0)
        self.assertEqual(re.findall(r"\.Within\((.*?\))\)", walk), ["KiteBounds()"])
        bounds = re.search(r"SpotBounds KiteBounds\(.*?\n        }", self.cpp, re.S).group(0)
        self.assertIn("KiteFloor(_room, pack)", bounds)
        self.assertNotIn(".Circle(", bounds)

    def test_the_dead_are_raised_and_late_ones_join(self):
        """R-1-3 M-2, m-1: a corpse may be gone, and a forced spawn may appear only after the next pull."""
        for hook in ("OnReset", "UpdateIdle", "OnPull"):
            body = re.search(rf"void {hook}\(.*?\n        }}", self.cpp, re.S).group(0)
            self.assertIn("RaiseSworn();", body, hook)
        self.assertIn("Join(me->GetVictim())", re.search(r"void OnBeat\(.*?\n        }", self.cpp, re.S).group(0))
        self.assertIn("RaiseSpawns(me->GetMap(), kFireswornSpawns", self.cpp)

    def test_inspire_is_the_brands(self):
        self.assertEqual(self._number("kInspiredPct"), _constants(BRANDS_DT).INSPIRE_DAMAGE_PCT)

    def test_the_looks(self):
        self.assertEqual({s: self._visual(s) for s in SPELLS}, {
            dt.SPELL_CALLED: visuals.GAR_SV_SWELL, dt.SPELL_QUICKENING: visuals.GAR_SV_QUICKENING,
            dt.SPELL_FRENZY: visuals.GAR_SV_FRENZY, dt.SPELL_CRACKED: visuals.GAR_SV_CRACKED,
            dt.SPELL_CRACKED_HEROIC: visuals.GAR_SV_CRACKED_H, dt.SPELL_SHACKLES: visuals.GAR_SV_SHACKLE,
            dt.SPELL_SHACKLES_URGENT: visuals.GAR_SV_SHACKLE, dt.SPELL_ERUPTION_HIT: 0,
            dt.SPELL_ERUPTION_LOOK: visuals.GAR_SV_ERUPT, dt.SPELL_MASSIVE_HIT: 0, dt.SPELL_PULSE_HIT: 0,
            dt.SPELL_PULSE_LOOK: visuals.GAR_SV_ANTIMAGIC_PULSE,
        })

    def test_the_rev(self):
        c = self.common
        emotes = {n: int(v) for n, v in re.findall(r"\b(EMOTE_[A-Z]+)\s*=\s*(\d+),", self.logic)}
        self.assertEqual(emotes["EMOTE_CALL"], 0)       # the stock row, which the rev leaves alone
        lines = [c.boss_emote(emotes["EMOTE_REFORGE"], "%s begins to forge his Firesworn anew!"),
                 c.boss_emote(emotes["EMOTE_SEALED"], "%s begins to close his cracks!")]
        rendered = [" ".join(s.split()) for s in
                    c.creature_text_sql(GARR, lines, "Molten Core D4: Garr").split(";\n") if s]
        self.assertEqual(self.rev, [
            *rendered,
            f"UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = {FIRESWORN}",
            "UPDATE `creature` SET `position_x` = 701, `position_y` = -497.7, `position_z` = -214.3 "
            f"WHERE `guid` = 16399 AND `id` = {FIRESWORN}",
            "DELETE FROM `linked_respawn` WHERE `guid` IN (16399, 56619) AND `linkType` = 0",
            "INSERT INTO `linked_respawn` (`guid`, `linkedGuid`, `linkType`) VALUES "
            f"(16399, {GARR_SPAWN}, 0), (56619, {GARR_SPAWN}, 0)",
        ])

    def test_the_parks_are_for_tanks(self):
        # Without the role every other bot sees the circle as ground to leave; who parks never asks it.
        parks = re.findall(r"\.Park\([^;]*;", self.cpp)
        self.assertTrue(parks)
        for park in parks:
            self.assertIn(".Eligible(tanks)", park)

    def test_the_header_lists_the_eight_spawns(self):
        found = re.search(r"kFireswornSpawns\{ \{([\d,\s]+)\} \}", self.logic)
        self.assertEqual(sorted(int(n) for n in found[1].split(",")),
                         [16399, 56610, 56616, 56619, 56620, 56622, 56626, 56628])


if __name__ == "__main__":
    unittest.main()
