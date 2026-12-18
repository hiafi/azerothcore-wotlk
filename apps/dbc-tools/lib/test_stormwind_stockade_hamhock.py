"""
Stormwind Stockade build WP-D5, Hamhock: source/npcs/stormwind_stockade/hamhock.py (his binding, the Dead Inmate prop
301525 and the spells 216810-216827), data/sql/updates/pending_db_world/rev_hamhock_stormwind_stockade.sql (his texts
and the guard's band 40-49 on 301520), and the C++ they must agree with (modules/mod-dungeon-bosses src/Stockade/
HamhockLogic.h, HostageTrickToss.cpp and boss_hamhock_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table is diffed against MechanicDrill.h;
without it that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_hamhock.py
"""

from __future__ import annotations

import ast
import os
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import test_stormwind_stockade_npcs as skeleton  # noqa: E402
from source.npcs.stormwind_stockade import _visuals as visuals  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
LOGIC = MDB / "HamhockLogic.h"
SCRIPT = MDB / "boss_hamhock_rework.cpp"
TOSS = MDB / "HostageTrickToss.cpp"
HEADER = MDB / "StockadeRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_hamhock_stormwind_stockade.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade" / "hamhock.py"


def _dt_constants() -> SimpleNamespace:
    """hamhock.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


hh = _dt_constants()

FIRST = 216810
SLICE = range(216810, 216870)
NAMES = ("SPELL_TOSS_SCOOP", "SPELL_TOSS_CATCH_HIT", "SPELL_TOSS_DROP_HIT", "SPELL_TOSS_CATCH_LOOK",
         "SPELL_STONE_SLAM_LOOK", "SPELL_TOSS_BLOOD_LOOK", "SPELL_WINDED", "SPELL_BODY_HIT",
         "SPELL_BLOOD_ON_THE_STONE", "SPELL_CHAIN_LIGHTNING", "SPELL_CHAIN_TARGET_HIT", "SPELL_CHAIN_JUMP_HIT",
         "SPELL_CHAIN_JUMP_LOOK", "SPELL_STATIC", "SPELL_CRUSH_BAR", "SPELL_CRUSH_HIT", "SPELL_BLOODLUST",
         "SPELL_CHARGE_LOOK")
(SCOOP, CATCH_HIT, DROP_HIT, CATCH_LOOK, SLAM_LOOK, BLOOD_LOOK, WINDED, BODY_HIT, BLOOD_STONE, CHAIN,
 CHAIN_TARGET_HIT, CHAIN_JUMP_HIT, CHAIN_JUMP_LOOK, STATIC, CRUSH_BAR, CRUSH_HIT, BLOODLUST, CHARGE_LOOK) = range(
    FIRST, FIRST + len(NAMES))
PHYSICAL_HITS = (CATCH_HIT, DROP_HIT, BODY_HIT, CRUSH_HIT)
NATURE_HITS = (CHAIN_TARGET_HIT, CHAIN_JUMP_HIT)
BARS = {SCOOP: hh.SCOOP_MS, CRUSH_BAR: hh.CRUSH_CAST_MS, CHAIN: hh.CHAIN_CAST_MS}
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_MOD_MELEE_HASTE = 138
SCHOOL_PHYSICAL, SCHOOL_NATURE = 1, 8
DISPEL_MAGIC = 1
HAMHOCK, DEAD_INMATE, CAPTURED_GUARD = 1717, 301525, 301520
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
WRONG_VISUALS = {1506}      # V / s3.10: the Boulder's 0.5 yd rock


class HamhockTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = skeleton._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = [e for e in reg.creature_template_models if int(e["CreatureID"]) == DEAD_INMATE]
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.toss = TOSS.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// Beats (RB-17")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d5_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsHamhock{ 216810, 216869 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_the_hits_are_resolve_copies(self):
        for spell_id in PHYSICAL_HITS + NATURE_HITS:
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                self.assertEqual(spell["school"], SCHOOL_NATURE if spell_id in NATURE_HITS else SCHOOL_PHYSICAL)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        # the C++ hands each to the registry with the tank row (rule 17)
        for name in ("SPELL_CHAIN_TARGET_HIT", "SPELL_CHAIN_JUMP_HIT", "SPELL_CRUSH_HIT", "SPELL_BODY_HIT"):
            self.assertIn(name, self.script)
        for name in ("SPELL_TOSS_CATCH_HIT", "SPELL_TOSS_DROP_HIT"):
            self.assertIn(name, self.toss)
        self.assertEqual(self.script.count(".Damage(pct).TankDamage(pct)"), 2)
        self.assertIn("spec.tankPct = spec.pct;", self.script)
        self.assertEqual(self.toss.count("hit.tankPct = "), 2)

    def test_nothing_of_his_can_be_kicked(self):
        # The kick table: no kickable cast; the bars and the lightning carry InterruptFlags 0.
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        for spell_id, cast_ms in BARS.items():
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                self.assertEqual(spell["cast_time_ms"], cast_ms)
                self.assertGreaterEqual(cast_ms, 1500)
                self.assertEqual(int(spell["raw_overrides"]["PreventionType"]), 0)
        self.assertEqual(self.spells[CHAIN]["school"], SCHOOL_NATURE)
        self.assertEqual(self.spells[SCOOP]["school"], SCHOOL_PHYSICAL)
        self.assertEqual(self.spells[CRUSH_BAR]["school"], SCHOOL_PHYSICAL)
        self.assertNotIn("d.interrupts", self.script)

    def test_fight_auras_cannot_be_dispelled_but_bloodlust_can(self):
        for spell_id in (WINDED, STATIC, BLOOD_STONE):
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                self.assertEqual(spell["dispel"], 0)
                self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(self.spells[STATIC]["raw_overrides"]["CumulativeAura"], hh.STACK_LIMIT)
        self.assertEqual(self.spells[WINDED]["duration_ms"], hh.WINDED_MS)
        lust = self.spells[BLOODLUST]
        self.assertEqual(lust["dispel"], DISPEL_MAGIC)
        self.assertEqual(lust["duration_ms"], hh.LUST_MS)
        self.assertEqual(lust["effect1"]["apply_aura"], AURA_MOD_MELEE_HASTE)
        self.assertEqual(lust["effect1"]["base_points"] + lust["effect1"]["die_sides"], hh.LUST_HASTE_PCT)
        self.assertIn("d.purges.emplace_back(0u, uint32(SPELL_BLOODLUST)", self.script)
        stone = self.spells[BLOOD_STONE]
        self.assertEqual(stone["effect1"]["apply_aura"], AURA_MOD_MELEE_HASTE)
        self.assertEqual(stone["effect1"]["base_points"] + stone["effect1"]["die_sides"], hh.BLOOD_STONE_PCT)
        self.assertEqual(stone["raw_overrides"]["CumulativeAura"], hh.BLOOD_STONE_CAP)

    def test_the_numbers_match_the_header(self):
        self.assertEqual(self._tune("kScoopMs"), str(hh.SCOOP_MS))
        self.assertEqual(self._tune("kChainCastMs"), str(hh.CHAIN_CAST_MS))
        self.assertEqual(self._tune("kCrushCastMs"), str(hh.CRUSH_CAST_MS))
        self.assertEqual(self._tune("kWindedMs"), str(hh.WINDED_MS))
        self.assertEqual(self._tune("kLustMs"), str(hh.LUST_MS))
        self.assertEqual(self._tune("kLustHastePct"), str(hh.LUST_HASTE_PCT))
        self.assertEqual(self._tune("kBloodStonePctPerStack"), str(hh.BLOOD_STONE_PCT))
        self.assertEqual(self._tune("kBloodStoneCap"), str(hh.BLOOD_STONE_CAP))
        self.assertEqual(self._tune("kAuraStackLimit"), str(hh.STACK_LIMIT))
        # s7 #19 A: 1.2 yd per Static stack, landings 8 to 18, the fallback 6.
        self.assertEqual(self._tune("kStaticPerStackYd"), "1.2f")
        self.assertEqual(self._tune("kLandMinYd"), "8.f")
        self.assertEqual(self._tune("kLandMaxYd"), "18.f")
        self.assertEqual(self._tune("kLandFallbackMinYd"), "6.f")

    def test_the_looks(self):
        for spell_id, spell in self.spells.items():
            visual = int(spell["raw_overrides"].get("SpellVisualID_1", 0))
            with self.subTest(spell=spell_id):
                self.assertNotIn(visual, WRONG_VISUALS)
        expected = {CATCH_LOOK: visuals.HH_LAND_SOFT, SLAM_LOOK: visuals.HH_LAND_HARD,
                    BLOOD_LOOK: visuals.HH_LAND_HARD_BLOOD, WINDED: visuals.HH_WINDED,
                    BLOOD_STONE: visuals.HH_BLOOD_STONE, CHAIN: visuals.HH_LIGHTNING,
                    CHAIN_JUMP_LOOK: visuals.HH_LIGHTNING, STATIC: visuals.HH_STATIC, CRUSH_BAR: visuals.HH_CRUSH,
                    BLOODLUST: visuals.HH_BLOODLUST, CHARGE_LOOK: visuals.HH_CHARGE}
        for spell_id, visual in expected.items():
            self.assertEqual(int(self.spells[spell_id]["raw_overrides"]["SpellVisualID_1"]), visual, spell_id)
        self.assertIn("Color::Yellow", self.toss)
        self.assertIn("Color::Red", self.script)
        self.assertNotIn("Color::Black", self.script + self.toss)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_binding_and_the_prop(self):
        self.assertEqual(self.edits[HAMHOCK]["ScriptName"], "boss_hamhock_rework")
        prop = self.creatures[DEAD_INMATE]
        self.assertEqual(prop["name"], "Dead Inmate")
        self.assertTrue(int(prop["unit_flags"]) & 0x02000000)   # not selectable
        self.assertTrue(int(prop["unit_flags"]) & 0x2)          # not attackable
        self.assertEqual(int(prop["lootid"]), 0)
        self.assertEqual(sorted(int(m["CreatureDisplayID"]) for m in self.models), sorted(visuals.DISPLAY_INMATES[:4]))
        self.assertRegex(self.header, r"NPC_DEAD_INMATE\s*=\s*301525")

    # --- the texts ----------------------------------------------------------------------------------------------------

    def test_the_texts(self):
        groups = {int(g) for g in re.findall(r"\(1717, (\d+), 0, ", self.sql)}
        self.assertEqual(groups, {1, 2, 3, 4, 5})
        self.assertIn("`CreatureID` = 1717 AND `GroupID` BETWEEN 1 AND 5", self.sql)   # the stock group 0 stays
        for group, kind in ((1, 41), (2, 41), (3, 41), (4, 14), (5, 14)):
            self.assertRegex(self.sql, rf"\(1717, {group}, 0, '[^']*(?:''[^']*)*', {kind}, ")
        # The guard's band on the shared entry (the orchestrator's ruling: Hamhock 40-49).
        self.assertIn("`CreatureID` = 301520 AND `GroupID` BETWEEN 40 AND 49", self.sql)
        guard = {int(g) for g in re.findall(r"\(301520, (\d+), 0, ", self.sql)}
        self.assertTrue(guard and all(40 <= g <= 49 for g in guard))
        for name, group in (("SAY_GUARD_IN_AIR", 40), ("SAY_GUARD_CAUGHT", 41)):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},")
            self.assertIn(group, guard)
        for name, group in (("EMOTE_TOSS", 1), ("EMOTE_CHAIN", 2), ("EMOTE_BLOODLUST", 3), ("SAY_SPLAT", 4),
                            ("SAY_THROW_ALL", 5), ("SAY_CRUSH", 0)):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},")

    # --- the C++ rules ------------------------------------------------------------------------------------------------

    def test_the_spread_deals_nothing_and_reads_static(self):
        # ORCH-NOTES F-1 [BM-S -> D5]: the Spread is registered with no damage; the bolt jumps through SpreadReaches.
        start = self.script.index("void RegisterSpread")
        block = self.script[start:self.script.index("}", self.script.index("_spread = ref.Handle();", start))]
        self.assertNotIn(".Damage(", block)
        self.assertIn("RadiusPerStack(SPELL_STATIC, Tune::kStaticPerStackYd, Tune::kStaticMaxYd)", block)
        self.assertIn("Mechanic::SpreadReaches(me, _spread, a, b)", self.script)

    def test_no_kill_or_loot_bit_in_justdied(self):
        start = self.script.index("void JustDied")
        body = self.script[start:self.script.index("// HH3: the bar finished", start)]
        self.assertNotIn("SetHardModeLoot", body)
        self.assertIn("StockadeRework::NoAssist(me);", self.script)
        self.assertIn("SetFullHealth", self.script)     # rule 47

    @unittest.skipUnless(os.environ.get("BM_SRC"), "set BM_SRC to mod-boss-mechanics' src to diff the drill tags")
    def test_the_drill_tags_match_mechanic_drill(self):
        drill = (Path(os.environ["BM_SRC"]) / "MechanicDrill.h").read_text(encoding="utf-8")
        pairs = re.findall(r"\{ (TAG_\w+), \"(\w+)\" \}", self.logic)
        self.assertEqual(len(pairs), 4)
        for tag, name in pairs:
            value = re.search(rf"\b{tag}\s*=\s*(\d+),", self.logic).group(1)
            self.assertRegex(drill, rf"\b{name} = {value};", name)


if __name__ == "__main__":
    unittest.main()
