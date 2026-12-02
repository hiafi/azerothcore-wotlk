"""
Uldaman build WP-D5, the Ancient Stone Keeper: source/npcs/uldaman/ancient_stone_keeper.py (his columns, the Sand
Storm 7226's flags, the Wind Stalker 301230 and the spells 214910-214921), data/sql/updates/pending_db_world/
rev_ancient_stone_keeper_uldaman.sql (his SmartAI, the storm's stock aura and his texts), and the C++ they must agree
with (modules/mod-dungeon-bosses src/Uldaman/AncientStoneKeeperLogic.h and boss_ancient_stone_keeper_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table is diffed against MechanicDrill.h (WP-G2
row 6, LESSONS A.3 #4); without it that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_keeper.py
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
from lib import test_uldaman_npcs as skeleton  # noqa: E402
from source.npcs.uldaman import _visuals as visuals  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman"
LOGIC = MDB / "AncientStoneKeeperLogic.h"
SCRIPT = MDB / "boss_ancient_stone_keeper_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_ancient_stone_keeper_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "ancient_stone_keeper.py"


def _dt_constants() -> SimpleNamespace:
    """ancient_stone_keeper.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


ak = _dt_constants()

FIRST = 214910
SLICE = range(214910, 214950)
NAMES = ("SPELL_DUST_GALE_CAST", "SPELL_DUST_GALE", "SPELL_WALL_OF_SAND", "SPELL_GALE_SWEEP_LOOK",
         "SPELL_SAND_STORM_LOOK", "SPELL_SAND_STORM", "SPELL_HARSH_WINDS", "SPELL_SCOURING_SANDS_CAST",
         "SPELL_SCOURING_SANDS", "SPELL_SCOURING_SANDS_LOOK", "SPELL_DUST_DEVIL", "SPELL_DUST_DEVIL_TICK")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
HITS = ("SPELL_DUST_GALE", "SPELL_SAND_STORM", "SPELL_SCOURING_SANDS", "SPELL_DUST_DEVIL_TICK")
BARS = {"SPELL_DUST_GALE_CAST": "GALE_CAST_MS", "SPELL_SCOURING_SANDS_CAST": "SANDS_CAST_MS"}
EFFECT_SCHOOL_DAMAGE, EFFECT_APPLY_AURA = 2, 6
AURA_DUMMY, AURA_MOD_SILENCE, AURA_MOD_DECREASE_SPEED = 4, 27, 33
SCHOOL_NATURE = 8
KEEPER, SAND_STORM, WIND_STALKER = 7206, 7226, 301230
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
NO_REFLECTION = 0x80
NO_REDIRECTION = 0x8
HELD_FLAGS = 0x2 | 0x02000000
# V / s3.10 "never wired": the WRONG looks (Gale 56861's blue water wave 9248 among them).
WRONG_VISUALS = {5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944, 12851, 861, 9248, 10942, 1506, 11147}
# NAVMESH 5 / s7 #23 A
SOURCES = ((-35.2, 221.8), (-64.0, 241.8), (-83.2, 221.8), (-64.0, 204.2))
PILLARS = ((-49.2, 210.0), (-49.2, 231.2), (-66.8, 210.0), (-66.8, 231.3), (-81.0, 210.0), (-81.0, 231.2))
# AncientStoneKeeperLogic.h: Side in bearing order, SP's text order, VeerText
SIDE_NAMES = ("north", "west", "south", "east")
SP_ORDER = ("north", "south", "east", "west")


class StoneKeeperTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = skeleton._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// Rule 11")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d5_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsStoneKeeper{ 214910, 214949 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_every_hit_is_a_nature_resolve_copy(self):
        for name in HITS:
            spell_id = IDS[name]
            with self.subTest(spell=name):
                spell = self.spells[spell_id]
                self.assertEqual(spell["school"], SCHOOL_NATURE)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
        # rule 17: every hit the registry lands carries the tank row
        self.assertEqual(self.script.count("spec.tankPct = "), 2)       # the sands' target, the devil's tick
        self.assertGreaterEqual(self.script.count(".TankDamage("), 3)   # the gale, the storms, the sands' cone
        # SP: no Weakened anywhere (the gale and the sands: the hit; the storms: lingering; the devil: a DoT)
        self.assertNotIn(".Weakened()", self.script)
        self.assertNotIn("spec.weakened = true", self.script)
        self.assertEqual(self.script.count("spec.weakened = false"), 2)

    def test_the_bars_cannot_be_kicked(self):
        # The kick table: no kickable cast; the two bars carry InterruptFlags 0 and nothing else has a cast time.
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                bar = next((n for n in BARS if IDS[n] == spell_id), None)
                want = getattr(ak, BARS[bar]) if bar else 0
                self.assertEqual(spell["cast_time_ms"], want)
        self.assertEqual(self._tune("kGaleCastMs"), str(ak.GALE_CAST_MS))
        self.assertEqual(self._tune("kSandsCastMs"), str(ak.SANDS_CAST_MS))
        self.assertNotIn("d.interrupts", self.script)
        for name in ("SPELL_DUST_DEVIL", "SPELL_WALL_OF_SAND", "SPELL_SAND_STORM_LOOK", "SPELL_SCOURING_SANDS_LOOK",
                     "SPELL_GALE_SWEEP_LOOK"):
            self.assertRegex(self.script, rf"CastSpell\([^;]*{name}, true\)", name)
        for name in ("SPELL_DUST_GALE_CAST", "SPELL_SCOURING_SANDS_CAST"):
            self.assertRegex(self.script, rf"CastSpell\([^;]*{name}, false\)", name)

    def test_a_refused_bar_is_retried(self):
        # Rule 15 (R-2-S2A n1): a refused gale or sands bar lands nothing and tries again in 1 s.
        self.assertEqual(self._tune("kRetryMs"), "1000")
        self.assertIn("_galeAt = _now + Tune::kRetryMs;", self.script)
        self.assertIn("_sandsAt = _now + Tune::kRetryMs;", self.script)
        self.assertIn("Mechanic::Cancel(me, ref.Handle());", self.script)     # the refused sands' cone
        self.assertNotIn("land anyway", self.script)

    def test_dust_devil_is_the_magic_dispel(self):
        spell = self.spells[IDS["SPELL_DUST_DEVIL"]]
        self.assertEqual(spell["dispel"], 1)
        self.assertEqual(spell["duration_ms"], ak.DEVIL_MS)
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertFalse(spell["attributes"] & NO_IMMUNITIES)      # a bubble may clear it like any Magic debuff
        self.assertEqual(self._tune("kDevilMs"), str(ak.DEVIL_MS))
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_DUST_DEVIL)", self.script)
        self.assertEqual(self.script.count("d.dispels."), 1)

    def test_harsh_winds_slows_and_silences(self):
        spell = self.spells[IDS["SPELL_HARSH_WINDS"]]
        slow, silence = spell["effect1"], spell["effect2"]
        self.assertEqual(slow["apply_aura"], AURA_MOD_DECREASE_SPEED)
        self.assertEqual(slow["base_points"] + slow["die_sides"], -ak.HARSH_WINDS_SLOW_PCT)
        self.assertEqual(silence["apply_aura"], AURA_MOD_SILENCE)
        self.assertEqual(spell["duration_ms"], ak.HARSH_WINDS_MS)
        self.assertEqual(spell["dispel"], 0)                        # the kick and dispel table: not dispellable
        self.assertEqual(self._tune("kHarshWindsMs"), str(ak.HARSH_WINDS_MS))
        self.assertEqual(self._tune("kHarshWindsSlowPct"), f"{ak.HARSH_WINDS_SLOW_PCT}.f")
        self.assertIn(".Rider(SPELL_HARSH_WINDS)", self.script)

    def test_the_header_numbers_are_the_specs(self):
        self.assertEqual(self._tune("kGalePct"), "60.f,90.f")
        self.assertEqual(self._tune("kGaleEveryMs"), "30000,25000")
        self.assertEqual(self._tune("kGaleFirstMs"), "20000")
        self.assertEqual(self._tune("kVeerGapMs"), "3000")
        self.assertEqual(self._tune("kStormPct"), "3.f,5.f")
        self.assertEqual(self._tune("kStormCount"), "1,2")
        self.assertEqual(self._tune("kStormLifeMs"), "30000")
        self.assertEqual(self._tune("kStormYd"), "5.f")
        self.assertEqual(self._tune("kSandsPct"), "40.f,60.f")
        self.assertEqual(self._tune("kSandsTankPct"), "20.f")
        self.assertEqual(self._tune("kDevilPct"), "3.f,5.f")
        self.assertEqual(self._tune("kDevilCount"), "1,2")
        self.assertEqual(self._tune("kDriftSpeed"), "2.f")

    def test_the_hall_is_the_ruling(self):
        sources = re.findall(r"\{ (-?\d+\.\d)f, (\d+\.\d)f \},",
                             self.logic[self.logic.index("kGaleSources"):self.logic.index("kGaleSourceZ")])
        self.assertEqual(tuple((float(x), float(y)) for x, y in sources), SOURCES)
        pillars = re.findall(r"\{ (-?\d+\.\d)f, (\d+\.\d)f \}",
                             self.logic[self.logic.index("kPillars{"):self.logic.index("kPillarHalfYd")])
        self.assertEqual(tuple((float(x), float(y)) for x, y in pillars), PILLARS)
        self.assertIn("kPillarHalfYd = 1.9f", self.logic)       # 3.8 yd solid
        self.assertIn("kHallMiddle{ -61.0f, 221.0f }", self.logic)
        # every Hide: the six pillars as blockers, InTurn and WatchZones (BM-U)
        self.assertIn("for (Vec2 const& pillar : kPillars)", self.script)
        self.assertIn(".WatchZones()", self.script)
        self.assertIn("ref.InTurn()", self.script)

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_WALL_OF_SAND", visuals.AK_WALL), ("SPELL_GALE_SWEEP_LOOK", visuals.AK_SWEEP_END),
                             ("SPELL_SAND_STORM_LOOK", visuals.AK_STORM),
                             ("SPELL_SCOURING_SANDS_LOOK", visuals.AK_SANDS),
                             ("SPELL_DUST_DEVIL", visuals.AK_DEVIL)):
            self.assertEqual(self.spells[IDS[name]]["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        for name in ("SPELL_WALL_OF_SAND", "SPELL_SAND_STORM_LOOK"):
            self.assertEqual(self.spells[IDS[name]]["duration_ms"], -1, name)
        # the storm's disc: V's minted sand disc at disc_scale(5), set in one call (rule 4)
        self.assertEqual(visuals.AK_STORM_DISC, visuals.DISPLAY_SAND_DISC)
        self.assertEqual(self._tune("kStormDiscDisplay"), str(visuals.AK_STORM_DISC))
        self.assertNotIn(str(visuals.DISPLAY_SAND_DISC), self.script)     # one C++ copy, in the Logic header (n2)
        self.assertIn(visuals.DISPLAY_SAND_DISC, visuals.MINTED_CREATURE_DISPLAYS)
        self.assertEqual(self._tune("kStormDiscScale"), f"{round(visuals.disc_scale(5.0), 2)}f")
        self.assertIn("disc->SetDisplayId(Tune::kStormDiscDisplay, Tune::kStormDiscScale);", self.script)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_his_row(self):
        row = self.edits[KEEPER]
        self.assertEqual(row["ScriptName"], "boss_ancient_stone_keeper_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(float(row["HealthModifier"]), ak.HEALTH_MODIFIER)
        self.assertNotIn("DamageModifier", row)     # AK0: the stock 2.4 on normal (s3.6)
        self.assertIn(f"float constexpr kAncientStoneKeeper = {ak.HEALTH_MODIFIER:.2f}f;", self.header)
        # bound and registered together (R-1-FW m-4)
        self.assertIn("bool constexpr kBound = true;", self.script)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_ancient_stone_keeper_rework,", self.script)

    def test_the_storm_is_not_a_target(self):
        edit = self.edits[SAND_STORM]
        self.assertEqual(set(edit["_update_columns"]), {"unit_flags"})
        self.assertEqual(int(edit["unit_flags"]), HELD_FLAGS)
        self.assertNotIn(SAND_STORM, self.creatures)    # only the column, never the stock row
        self.assertIn("UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE", self.script)
        self.assertIn("storm->RemoveAurasDueToSpell(kStockStormAura);", self.script)
        self.assertIn("kStockStormAura = 10092;", self.logic)

    def test_the_wind_stalker(self):
        self.assertIn(f"NPC_WIND_STALKER            = {WIND_STALKER},", self.header)
        self.assertIn(f"NPC_SAND_STORM              = {SAND_STORM},", self.header)
        helper = self.creatures[WIND_STALKER]
        self.assertEqual(helper["name"], "Wind Stalker")
        self.assertEqual(helper.get("ScriptName", ""), "")
        self.assertEqual(int(helper["unit_flags"]), HELD_FLAGS)     # never a target (rule 34)
        self.assertEqual(int(helper["flags_extra"]), 0x40)
        self.assertEqual(int(helper.get("difficulty_entry_1", 0)), 0)   # helpers: no heroic copy (H)
        self.assertEqual(int(self.models[WIND_STALKER]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        statements = skeleton._statements(SQL)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7206", statements)
        self.assertIn("UPDATE `creature_template_addon` SET `auras` = NULL WHERE `entry` = 7226 AND `auras` = '10092'",
                      statements)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 7206 AND `GroupID` BETWEEN 0 AND 13",
                      statements)
        rows = re.findall(r"\(7206, (\d+), 0, '((?:[^']|'')*)', (\d+),", self.sql)
        kinds = {int(group): int(kind) for group, _text, kind in rows}
        texts = {int(group): text for group, text, _kind in rows}
        self.assertEqual(sorted(kinds), list(range(14)))
        for group, kind in kinds.items():
            with self.subTest(group=group):
                self.assertEqual(kind, 14 if group in (0, 13) else 41)
        # lines 1-4: SP's order; lines 5-12: VeerText (each side in SP's order, its +90 veer then its -90 veer)
        for i, side in enumerate(SP_ORDER):
            self.assertIn(f"from the {side}!", texts[1 + i])
            b = SIDE_NAMES.index(side)
            for j, step in enumerate((1, 3)):
                second = SIDE_NAMES[(b + step) % 4]
                self.assertIn(f"from the {side}, then the {second}!", texts[5 + 2 * i + j])

    # --- the drill (LESSONS A.3 #4) -----------------------------------------------------------------------------------

    def test_the_drill_tags_match_the_bm_drill(self):
        bm = os.environ.get("BM_SRC")
        drill = Path(bm) / "MechanicDrill.h" if bm else None
        if not drill or not drill.exists():
            self.skipTest("BM_SRC not set")
        text = drill.read_text(encoding="utf-8")
        table = re.findall(r"\{ (TAG_\w+), \"(kUlTag\w+)\" \}", self.logic)
        tags = dict(re.findall(r"\b(TAG_\w+)\s*=\s*(\d+),", self.logic))
        self.assertEqual(len(table), 4)
        for tag, name in table:
            with self.subTest(tag=tag):
                found = re.search(rf"constexpr std::uint32_t {name} = (\d+);", text)
                self.assertIsNotNone(found, name)
                self.assertEqual(int(found.group(1)), int(tags[tag]))


if __name__ == "__main__":
    unittest.main()
