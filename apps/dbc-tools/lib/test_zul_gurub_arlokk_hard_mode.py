"""
Zul'Gurub build WP-D5H, High Priestess Arlokk's hard mode (Bethekk): source/npcs/zul_gurub/arlokk_hard_mode.py (the
spells 215870-215882, the Shroud's helper 301452), data/sql/updates/pending_db_world/rev_arlokk_hard_mode_zul_gurub.sql
(her lines 14-17) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/ArlokkHardModeLogic.h and
arlokk_hard_mode.cpp), plus the looks against WP-V's _visuals.py.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_arlokk_hard_mode.py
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
from lib import test_zul_gurub_arlokk as d5  # noqa: E402
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "arlokk_hard_mode.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "ArlokkHardModeLogic.h"
SCRIPT = MDB / "arlokk_hard_mode.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_arlokk_hard_mode_zul_gurub.sql"

FIRST, COUNT = 215870, 13
SLICE = range(215870, 215900)
SHROUD = 301452
EFFECT_INSTAKILL, EFFECT_SCHOOL_DAMAGE, EFFECT_APPLY_AURA = 1, 2, 6
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_MOD_DAMAGE_PERCENT_DONE = 3, 4, 79
SCHOOL_PHYSICAL, SCHOOL_SHADOW = 1, 32
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
NO_IMMUNITIES, ALWAYS_HIT = 0x20000000, 0x00040000
RESOLVE, REFFLAT, REFFLAT_PERIODIC, LETHAL = ("spell_boss_mechanics_resolve", "spell_dungeon_refflat_damage",
                                              "spell_dungeon_refflat_periodic", "spell_dungeon_lethal_strike")


def _dt_constants() -> SimpleNamespace:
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


def _shown(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect["die_sides"])


class ArlokkHardModeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = d5._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(hm, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(hm, name), spell_id)
        self.assertIn("NPC_SHROUD = ZgArlokk::kHardModeCreatureFirst + 0,", self.logic)
        self.assertEqual(hm.NPC_SHROUD, SHROUD)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [SHROUD]}), [])

    # --- the creature -------------------------------------------------------------------------------------------------

    def test_the_shroud_helper_is_never_targeted(self):
        row = self.creatures[SHROUD]
        self.assertEqual(row["name"], "Shroud of Bethekk")
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)    # not selectable
        self.assertTrue(int(row["unit_flags"]) & 0x2)           # not attackable
        self.assertEqual(int(row["faction"]), 14)
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(self.models[SHROUD]["CreatureDisplayID"], visuals.DISPLAY_INVISIBLE_STALKER)

    def test_bethekk_is_her_own_body(self):
        # Ruling 104: the loa takes the body: the panther display at object scale 1.5 (x3 in all), no new creature.
        self.assertIn(f"kDisplayBethekk = {visuals.DISPLAY_BETHEKK};", self.logic)
        self.assertIn(f"kBethekkScale = {visuals.BETHEKK_OBJECT_SCALE}f;", self.logic)
        self.assertEqual(visuals.BETHEKK_OBJECT_SCALE * 2.0, visuals.BETHEKK_TOTAL_SCALE)
        self.assertIn("SetDisplayId(kDisplayBethekk, kBethekkScale)", self.script)
        self.assertIn("kHealthPerPlayer = 300000;", self.logic)
        self.assertIn("kBethekkHealthPerPlayer = 180000;", self.logic)
        self.assertIn("RegisterArlokkHardMode(", self.script)
        self.assertIn('char constexpr kKey[] = "arlokkhm";', self.logic)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        pct = {"SPELL_SHROUD_MARK_HIT": (hm.SHROUD_HUNDREDTHS, "kShroudPct"),
               "SPELL_PACK_DEATH": (hm.PACK_DEATH_HUNDREDTHS, "kPackDeathPct")}
        for name, (hundredths, tune) in pct.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertEqual(spell["school"], SCHOOL_SHADOW)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune), f"{hundredths // 100}.f")

    def test_the_shroud_zone_is_a_resolve_copy(self):
        hit = self._spell("SPELL_SHROUD_HIT")
        self.assertEqual(hit["school"], SCHOOL_SHADOW)
        self.assertIn((hit["id"], RESOLVE), self.scripts)
        self.assertIn(".Spell(SPELL_SHROUD_HIT)", self.script)
        self.assertIn(".Damage(Tune::kShroudPct)", self.script)
        self.assertEqual(self._tune("kShroudRadiusYd"), "10.f")
        self.assertEqual(self._tune("kShroudMs"), "20000")
        self.assertEqual(self._tune("kShroudEveryMs"), "15000")
        self.assertEqual(self._tune("kShroudWarnMs"), "2000")
        tell = self._spell("SPELL_SHROUD_TELL")
        self.assertEqual(tell["duration_ms"], hm.SHROUD_TELL_MS)
        self.assertEqual(int(self._tune("kShroudWarnMs")) + 500, hm.SHROUD_TELL_MS)
        self.assertEqual(tell["dispel"], 0)

    def test_the_feast_is_an_outright_kill(self):
        feast = self._spell("SPELL_FEAST")
        self.assertEqual(feast["effect1"]["type"], EFFECT_INSTAKILL)
        self.assertIn((feast["id"], LETHAL), self.scripts)
        self.assertTrue(int(feast["attributes"]) & NO_IMMUNITIES)
        self.assertTrue(feast["raw_overrides"]["AttributesEx3"] & ALWAYS_HIT)
        self.assertTrue(feast["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)

    def test_fed_stacks_to_its_cap(self):
        fed = self._spell("SPELL_FED")
        self.assertEqual(fed["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(fed["effect1"]), hm.FED_PCT)
        self.assertEqual(fed["effect1"]["misc_value"], 127)
        self.assertEqual(fed["duration_ms"], -1)
        self.assertEqual(fed["raw_overrides"]["CumulativeAura"], hm.FED_CAP)
        self.assertEqual(self._tune("kFedPct"), f"{hm.FED_PCT}.f")
        self.assertEqual(self._tune("kFedCap"), str(hm.FED_CAP))

    def test_rend_flesh(self):
        rend = self._spell("SPELL_REND")
        self.assertEqual(rend["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(_shown(rend["effect1"]), hm.REND_TICK_HUNDREDTHS)
        self.assertEqual(rend["effect1"]["amplitude"], hm.REND_TICK_MS)
        self.assertEqual(rend["duration_ms"], hm.REND_MS)
        self.assertEqual(rend["mechanic"], 15)
        self.assertEqual(rend["school"], SCHOOL_PHYSICAL)
        self.assertEqual(rend["raw_overrides"]["CumulativeAura"], hm.REND_CAP)
        self.assertIn((rend["id"], REFFLAT_PERIODIC), self.scripts)
        self.assertTrue(rend["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        self.assertEqual(self._tune("kRendTickPct"), f"{hm.REND_TICK_HUNDREDTHS // 100}.f")
        self.assertEqual(self._tune("kRendMs"), str(hm.REND_MS))
        self.assertEqual(self._tune("kRendCap"), str(hm.REND_CAP))
        self.assertIn("uint8(Tune::kRendSwapStacks)", self.script)
        self.assertEqual(self._tune("kRendSwapStacks"), "3")

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                self.assertEqual(spell["cast_time_ms"], 0)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_the_marks_last_a_pass(self):
        for name in ("SPELL_MARK_RED", "SPELL_MARK_BLUE", "SPELL_MARK_GREEN"):
            with self.subTest(mark=name):
                mark = self._spell(name)
                self.assertEqual(mark["duration_ms"], hm.MARK_MS)
                self.assertEqual(mark["dispel"], 0)
                self.assertEqual(mark["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(self._tune("kMarkAuraMs"), "kMarkPassMs+1000")
        self.assertEqual(int(self._tune("kMarkPassMs")) + 1000, hm.MARK_MS)

    def test_the_gaze_mirror(self):
        gaze = self._spell("SPELL_GAZE_MIRROR")
        self.assertEqual(gaze["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(gaze["raw_overrides"]["CumulativeAura"], hm.GAZE_MAX)
        self.assertEqual(self._tune("kGazeMax"), str(hm.GAZE_MAX))
        self.assertIn("meter.mirrorAura = SPELL_GAZE_MIRROR;", self.script)

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_BETHEKK_LOOK": visuals.SV_GHOST_AURA_RED, "SPELL_MARK_RED": visuals.AR_MARK_RED,
                 "SPELL_MARK_BLUE": visuals.AR_MARK_BLUE, "SPELL_MARK_GREEN": visuals.AR_MARK_GREEN,
                 "SPELL_FEAST": visuals.AR_REND, "SPELL_SHROUD_LOOK": visuals.AR_SHROUD,
                 "SPELL_REND": visuals.AR_REND}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)
        self.assertIn("Arlokk", visuals.OWNERS["SV_GHOST_AURA_RED"])
        self.assertIn("Arlokk", visuals.OWNERS["SV_CAT_MARK_RED"])

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        groups = {"TEXT_BETHEKK_RISES": (14, 14), "TEXT_GAZE_NARROWS": (15, 41), "TEXT_FEAST": (16, 41),
                  "TEXT_MARKS_PASS": (17, 41)}
        rows = re.findall(r"^\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+), 0, 100, 0, 0, 0, 0, (\d+),", self.sql, re.M)
        found = {int(group): (int(entry), int(kind), int(rng), line) for entry, group, line, kind, rng in rows}
        self.assertEqual(sorted(found), [14, 15, 16, 17])
        for name, (group, kind) in groups.items():
            with self.subTest(text=name):
                self.assertIn(f"ZgArlokk::kLastText + {group - 13}", self.logic)
                entry, row_kind, rng, _line = found[group]
                self.assertEqual((entry, row_kind, rng), (14515, kind, 3))
        self.assertEqual(found[14][3], "You have freed nothing. Bethekk hunts now, and Bethekk sees.")
        self.assertEqual(found[16][3], "Bethekk feasts on $n!")
        self.assertIn("`GroupID` BETWEEN 14 AND 17;", self.sql, "the rev deletes only its own groups")


if __name__ == "__main__":
    unittest.main()
