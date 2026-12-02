"""
Uldaman build WP-D4, the Obsidian Sentinel: source/npcs/uldaman/obsidian_sentinel.py (his columns, the Obsidian Shard
7209's edit, the Reforging Shard 301225, the Obsidian Scar 301226 and the spells 214870-214894),
data/sql/updates/pending_db_world/rev_obsidian_sentinel_uldaman.sql (his dropped SmartAI and his texts), and the C++
they must agree with (modules/mod-dungeon-bosses src/Uldaman/ObsidianSentinelLogic.h and
boss_obsidian_sentinel_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src and WP-G2's Sentinel block in MechanicDrill.h, the Logic header's drill tag
table is diffed against it (LESSONS A.3 #4); otherwise that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_sentinel.py
"""

from __future__ import annotations

import ast
import math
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
from source.npcs.uldaman import _common as common  # noqa: E402
from source.npcs.uldaman import _visuals as visuals  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman"
LOGIC = MDB / "ObsidianSentinelLogic.h"
SCRIPT = MDB / "boss_obsidian_sentinel_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_obsidian_sentinel_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "obsidian_sentinel.py"


def _dt_constants() -> SimpleNamespace:
    """obsidian_sentinel.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


os_ = _dt_constants()

FIRST = 214870
SLICE = range(214870, 214910)
NAMES = ("SPELL_DIRECTIVE_DESTRUCTION", "SPELL_DIRECTIVE_PRESERVATION", "SPELL_DIRECTIVE_EXCAVATION",
         "SPELL_OBSIDIAN_SLAM", "SPELL_OBSIDIAN_SLAM_FAST", "SPELL_SLAM_HIT", "SPELL_SLAM_SHOCKWAVE_LOOK",
         "SPELL_RUBBLE_HIT", "SPELL_PIT_HIT", "SPELL_TRENCH_HIT", "SPELL_RUBBLE_LOOK", "SPELL_PIT_LOOK",
         "SPELL_SPLINTER", "SPELL_SPLINTER_THROW", "SPELL_SPLINTER_HIT", "SPELL_BURROW_LOOK", "SPELL_SPLINTERED",
         "SPELL_REFORGE", "SPELL_REFORGE_HEAL", "SPELL_GLASS_LANCE", "SPELL_LANCE_HIT", "SPELL_LANCE_BEAM",
         "SPELL_RECONSTITUTE", "SPELL_RECONSTITUTE_HEAL", "SPELL_MIRROR_HIT")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
SCHOOL_PHYSICAL, SCHOOL_NATURE, SCHOOL_ARCANE = 1, 8, 64
HITS = {IDS["SPELL_SLAM_HIT"]: SCHOOL_NATURE, IDS["SPELL_RUBBLE_HIT"]: SCHOOL_NATURE,
        IDS["SPELL_PIT_HIT"]: SCHOOL_NATURE, IDS["SPELL_TRENCH_HIT"]: SCHOOL_NATURE,
        IDS["SPELL_SPLINTER_HIT"]: SCHOOL_NATURE, IDS["SPELL_LANCE_HIT"]: SCHOOL_ARCANE,
        IDS["SPELL_MIRROR_HIT"]: SCHOOL_ARCANE}
BARS = {IDS["SPELL_OBSIDIAN_SLAM"]: os_.SLAM_CAST_MS, IDS["SPELL_OBSIDIAN_SLAM_FAST"]: os_.SLAM_FAST_CAST_MS,
        IDS["SPELL_SPLINTER"]: os_.SPLINTER_CAST_MS, IDS["SPELL_GLASS_LANCE"]: os_.LANCE_CAST_MS}
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_HEAL = 2, 3, 6, 10
AURA_DUMMY, AURA_MOD_SCALE, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 61, 79
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
IS_CHANNELED = 0x4
DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
# V / s3.10 "never wired".
WRONG_VISUALS = {5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944, 12851, 861, 9248, 10942, 1506, 11147}
BASE_WARRIOR_40 = 1524


class SentinelTest(unittest.TestCase):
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
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// Rule 44")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d4_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsSentinel{ 214870, 214909 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_the_hits_are_resolve_copies_of_their_school(self):
        for spell_id, school in HITS.items():
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                self.assertEqual(spell["school"], school)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        # rule 17: every registry hit carries the tank row
        self.assertEqual(self.script.count(".Damage(pct)"), self.script.count(".TankDamage(pct)"))
        self.assertGreaterEqual(self.script.count(".TankDamage(pct)"), 10)

    def test_only_reconstitute_and_reforge_can_be_kicked(self):
        # s7 #9 A: Reconstitute is his Arcane kick; the three bars are Physical and nobody interrupts them; the
        # Reforging Shard's channel is its own kick (ChannelInterruptFlags, the sneed.py recipe).
        reconstitute = IDS["SPELL_RECONSTITUTE"]
        reforge = IDS["SPELL_REFORGE"]
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            with self.subTest(spell=spell_id):
                if spell_id == reconstitute:
                    self.assertEqual((raw["InterruptFlags"], raw["PreventionType"]), (15, 1))
                    self.assertEqual(spell["school"], SCHOOL_ARCANE)
                    self.assertEqual(spell["cast_time_ms"], os_.RECONSTITUTE_CAST_MS)
                elif spell_id == reforge:
                    self.assertEqual((raw["ChannelInterruptFlags"], raw["PreventionType"]), (0x08, 1))
                    self.assertEqual(int(raw["InterruptFlags"]), 0)
                    self.assertEqual(spell["school"], SCHOOL_NATURE)
                    self.assertEqual(spell["duration_ms"], os_.REFORGE_MS)
                    self.assertTrue(raw["AttributesEx"] & IS_CHANNELED)
                else:
                    self.assertEqual(int(raw.get("InterruptFlags", 0)), 0)
                    self.assertEqual(int(raw.get("ChannelInterruptFlags", 0)), 0)
                    # nothing else of his casts as Arcane (the lockout locks only Reconstitute)
                    if spell["cast_time_ms"]:
                        self.assertNotEqual(spell["school"], SCHOOL_ARCANE)
        for spell_id, cast_ms in BARS.items():
            bar = self.spells[spell_id]
            with self.subTest(bar=spell_id):
                self.assertEqual(bar["school"], SCHOOL_PHYSICAL)
                self.assertEqual(bar["cast_time_ms"], cast_ms)
                self.assertEqual(int(bar["raw_overrides"]["PreventionType"]), 0)
                self.assertTrue(bar["raw_overrides"]["AttributesEx2"] & DO_NOT_RESET_COMBAT_TIMERS)
        self.assertIn("me->CastSpell(me, spell, false)", self.script)
        self.assertIn("me->CastSpell(sentinel, SPELL_REFORGE, false)", self.script)
        self.assertIn("d.interrupts.emplace_back(0u, uint32(SPELL_RECONSTITUTE)", self.script)
        self.assertIn("d.interrupts.emplace_back(0u, uint32(SPELL_REFORGE)", self.script)
        self.assertEqual(self.script.count("d.interrupts."), 2)

    def test_splintered_and_the_glows(self):
        spell = self.spells[IDS["SPELL_SPLINTERED"]]
        self.assertEqual(spell["dispel"], 0)
        self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(spell["raw_overrides"]["CumulativeAura"], os_.SPLINTERED_STACKS)
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(spell["effect1"]["base_points"], os_.SPLINTERED_DAMAGE_PCT)
        self.assertEqual(spell["effect2"]["apply_aura"], AURA_MOD_SCALE)
        self.assertEqual(spell["effect2"]["base_points"], os_.SPLINTERED_SCALE_PCT)
        self.assertIn(f"kSplinteredMaxStacks = {os_.SPLINTERED_STACKS};", self.logic)
        self.assertIn(f"kSplinteredDamagePctPerStack = {-os_.SPLINTERED_DAMAGE_PCT}.f;", self.logic)
        self.assertIn(f"kSplinteredScalePctPerStack = {-os_.SPLINTERED_SCALE_PCT}.f;", self.logic)
        # rule 8: his own glows are DUMMY auras (nothing his stun immunity refuses)
        for name in ("SPELL_DIRECTIVE_DESTRUCTION", "SPELL_DIRECTIVE_PRESERVATION", "SPELL_DIRECTIVE_EXCAVATION"):
            glow = self.spells[IDS[name]]
            with self.subTest(glow=name):
                self.assertEqual(glow["effect1"]["apply_aura"], AURA_DUMMY)
                self.assertEqual(glow["duration_ms"], -1)
                self.assertEqual(glow["dispel"], 0)

    def test_the_heals_are_the_scripts(self):
        for name in ("SPELL_REFORGE_HEAL", "SPELL_RECONSTITUTE_HEAL"):
            heal = self.spells[IDS[name]]
            with self.subTest(heal=name):
                self.assertEqual(heal["effect1"]["type"], EFFECT_HEAL)
                self.assertTrue(heal["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        self.assertIn("args.AddSpellBP0(int32(heal));", self.script)
        self.assertIn("me->HealBySpell(heal);", self.script)

    def test_the_header_numbers_are_the_dts(self):
        self.assertEqual(self._tune("kSlamCastMs"), f"{os_.SLAM_CAST_MS},{os_.SLAM_FAST_CAST_MS}")
        self.assertEqual(self._tune("kSplinterCastMs"), str(os_.SPLINTER_CAST_MS))
        self.assertEqual(self._tune("kLanceCastMs"), str(os_.LANCE_CAST_MS))
        self.assertEqual(self._tune("kReconstituteCastMs"), str(os_.RECONSTITUTE_CAST_MS))
        self.assertEqual(self._tune("kReforgeMs"), str(os_.REFORGE_MS))
        self.assertEqual(self._tune("kLanceBeamMs"), str(os_.LANCE_BEAM_MS))
        self.assertEqual(self._tune("kSlamPct"), "40.f,60.f")
        self.assertEqual(self._tune("kSlamDigPct"), "30.f,45.f")
        self.assertEqual(self._tune("kSplinterOutPct"), "40.f,55.f")
        self.assertEqual(self._tune("kSplinterDigPct"), "30.f,45.f")
        self.assertEqual(self._tune("kLanceOutPct"), "40.f,60.f")
        self.assertEqual(self._tune("kLanceDigPct"), "30.f,45.f")
        self.assertEqual(self._tune("kMarkPctPerSec"), "5.f,8.f")
        self.assertEqual(self._tune("kReforgePctPerSec"), "1.f,1.5f")
        self.assertEqual(self._tune("kReconstitutePct"), "8.f,12.f")
        self.assertEqual(self._tune("kDirectiveMs"), "25000,20000")

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_DIRECTIVE_DESTRUCTION", visuals.OS_GLOW_RED),
                             ("SPELL_DIRECTIVE_PRESERVATION", visuals.OS_GLOW_BLUE),
                             ("SPELL_DIRECTIVE_EXCAVATION", visuals.OS_GLOW_AMBER),
                             ("SPELL_OBSIDIAN_SLAM", visuals.OS_SLAM),
                             ("SPELL_OBSIDIAN_SLAM_FAST", visuals.OS_SLAM),
                             ("SPELL_SLAM_SHOCKWAVE_LOOK", visuals.OS_DONUT),
                             ("SPELL_RUBBLE_LOOK", visuals.OS_RUBBLE),
                             ("SPELL_PIT_LOOK", visuals.OS_PIT),
                             ("SPELL_SPLINTER_THROW", visuals.OS_THROW),
                             ("SPELL_BURROW_LOOK", visuals.OS_BURROW),
                             ("SPELL_REFORGE", visuals.OS_REFORGE),
                             ("SPELL_LANCE_BEAM", visuals.OS_LANCE),
                             ("SPELL_RECONSTITUTE_HEAL", visuals.OS_RECONSTITUTE)):
            self.assertEqual(self.spells[IDS[name]]["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        self.assertTrue(self.spells[IDS["SPELL_LANCE_BEAM"]]["raw_overrides"]["AttributesEx"] & IS_CHANNELED)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_his_row(self):
        row = self.edits[os_.SENTINEL]
        self.assertEqual(row["ScriptName"], "boss_obsidian_sentinel_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(float(row["HealthModifier"]), os_.HEALTH_MODIFIER)
        self.assertEqual(row["CreatureImmunitiesId"], common.IMMUNITY_BOSS_STUN)
        self.assertEqual(int(row["flags_extra"]), common.BOSS_FLAGS_EXTRA)
        self.assertNotIn("DamageModifier", row)     # the stock 2.4 (s3.6)
        self.assertIn(f"float constexpr kObsidianSentinel = {os_.HEALTH_MODIFIER:.2f}f;", self.header)
        found = re.findall(r"NH<std::uint32_t> constexpr kObsidianSentinel\{ (\d+), (\d+) \};", self.header)
        self.assertEqual(math.ceil(BASE_WARRIOR_40 * float(row["HealthModifier"])), int(found[0][0]))
        # kBound flipped with this binding (F-1a m-4)
        self.assertIn("bool constexpr kBound = true;", self.script)

    def test_the_shards(self):
        shard = self.edits[os_.OBSIDIAN_SHARD]
        self.assertEqual(shard["ScriptName"], "npc_uldaman_obsidian_shard")
        self.assertEqual((shard["minlevel"], shard["maxlevel"]), (40, 40))
        self.assertEqual(math.ceil(BASE_WARRIOR_40 * float(shard["HealthModifier"])), 4000)
        self.assertNotIn("CreatureImmunitiesId", shard)     # the stock shard keeps its own
        reforging = self.creatures[os_.REFORGING_SHARD]
        self.assertEqual(reforging["name"], "Reforging Shard")
        self.assertEqual(reforging["ScriptName"], "npc_uldaman_reforging_shard")
        self.assertEqual(int(reforging["faction"]), common.FACTION_SHADOWFORGE)
        self.assertEqual(int(reforging["type"]), common.TYPE_MECHANICAL)
        self.assertEqual(int(reforging["unit_flags"]), 0)      # attackable
        self.assertEqual(math.ceil(BASE_WARRIOR_40 * float(reforging["HealthModifier"])), 2500)
        self.assertEqual(int(self.models[os_.REFORGING_SHARD]["CreatureDisplayID"]), visuals.DISPLAY_SHARD)
        mark = self.creatures[os_.SENTINEL_MARK]
        self.assertEqual(mark.get("ScriptName", ""), "")
        self.assertEqual(int(mark["unit_flags"]), 0x2 | 0x02000000)
        self.assertEqual(int(self.models[os_.SENTINEL_MARK]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertIn(f"NPC_REFORGING_SHARD         = {os_.REFORGING_SHARD},", self.header)
        self.assertIn(f"NPC_SENTINEL_MARK           = {os_.SENTINEL_MARK},", self.header)  # INT moved it to the enum
        res = id_blocks.RESERVATIONS["uldaman"]["creature"]
        self.assertTrue(res["start"] <= os_.SENTINEL_MARK <= res["end"])
        # the script sets the same health on both difficulties (heroic's from the header)
        self.assertIn("Health::kObsidianShard(_heroic) : Health::kReforgingShard(_heroic)", self.script)

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7023;", self.sql)
        rows = re.findall(r"\(7023, (\d), 0, '((?:[^']|'')*)', (\d+),", self.sql)
        self.assertEqual([int(g) for g, _t, _ty in rows], list(range(7)))
        yells = {0, 6}
        for group, _text, kind in rows:
            self.assertEqual(int(kind), 14 if int(group) in yells else 41, group)
        self.assertEqual(rows[0][1], "Intruders detected. Stonevault protocols engaged.")
        self.assertEqual(rows[1][1], "%s''s core burns |cFFFF2020red|r. Directive: Destruction.")
        self.assertEqual(rows[6][1], "Protocols... incomplete...")
        for name, group in (("SAY_AGGRO", 0), ("EMOTE_DESTRUCTION", 1), ("EMOTE_PRESERVATION", 2),
                            ("EMOTE_EXCAVATION", 3), ("EMOTE_REFORGING_SHARD", 4), ("EMOTE_RECONSTITUTE", 5),
                            ("SAY_DEATH", 6)):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},", name)
        self.assertNotIn("INSERT INTO `creature` ", self.sql)

    # --- the drill ----------------------------------------------------------------------------------------------------

    def test_the_drill_tags_match_bm(self):
        bm_src = os.environ.get("BM_SRC")
        drill = Path(bm_src) / "MechanicDrill.h" if bm_src else None
        if not drill or not drill.is_file():
            self.skipTest("BM_SRC is not set to mod-boss-mechanics' src")
        bm = dict((name, int(value)) for name, value in re.findall(
            r"constexpr std::uint32_t (kUlTag\w+) = (\d+);", drill.read_text(encoding="utf-8")))
        table = re.findall(r"\{ (TAG_\w+), \"(kUlTag\w+)\" \}", self.logic)
        self.assertEqual(len(table), 8)
        if not any(name in bm for _tag, name in table) and not any(60 <= v <= 69 for v in bm.values()):
            self.skipTest("WP-G2's Sentinel block (tags 60-69) is not in MechanicDrill.h yet")
        for tag_name, drill_name in table:
            value = int(re.search(rf"\b{tag_name}\s*=\s*(\d+),", self.logic).group(1))
            self.assertEqual(bm.get(drill_name), value, drill_name)


if __name__ == "__main__":
    unittest.main()
