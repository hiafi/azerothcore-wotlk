"""
Uldaman build WP-D1, Revelosh: source/npcs/uldaman/revelosh.py (his columns, the Grounded Shaft 301210, the Wild Spark
301211 and the spells 214740-214765), data/sql/updates/pending_db_world/rev_revelosh_uldaman.sql (his texts and held
stave), and the C++ they must agree with (modules/mod-dungeon-bosses src/Uldaman/ReveloshLogic.h and
boss_revelosh_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table is diffed against MechanicDrill.h
(LESSONS A.3 #4); without it that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_revelosh.py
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
LOGIC = MDB / "ReveloshLogic.h"
SCRIPT = MDB / "boss_revelosh_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_revelosh_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "revelosh.py"


def _dt_constants() -> SimpleNamespace:
    """revelosh.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


rv = _dt_constants()

FIRST = 214740
SLICE = range(214740, 214780)
NAMES = ("SPELL_WILD_BOLT_ARCANE", "SPELL_WILD_BOLT_FIRE", "SPELL_WILD_BOLT_FROST", "SPELL_WILD_BOLT_NATURE",
         "SPELL_WILD_SURGE", "SPELL_ARC_LATTICE_HIT", "SPELL_ARC_LATTICE_BEAM", "SPELL_RUNE_FLOOR_HIT",
         "SPELL_RUNE_FLOOR_LOOK", "SPELL_RECOIL_HIT", "SPELL_SHAFT_GLOW_BLUE", "SPELL_SHAFT_GLOW_GOLD",
         "SPELL_SHAFT_GLOW_RED", "SPELL_COMMAND_THE_SHAFT", "SPELL_BACKFIRE", "SPELL_BACKLASH_LOOK",
         "SPELL_OVERCHARGED", "SPELL_OVERCHARGED_PULSE", "SPELL_SHAFT_STUN", "SPELL_EMPTY_HANDED",
         "SPELL_SHAFT_ARC_HIT", "SPELL_SHAFT_ARC_LOOK", "SPELL_STATIC", "SPELL_SPARK_TOUCH_BLUE",
         "SPELL_SPARK_TOUCH_GOLD", "SPELL_SPARK_TOUCH_RED")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
BOLTS = {IDS["SPELL_WILD_BOLT_ARCANE"]: 64, IDS["SPELL_WILD_BOLT_FIRE"]: 4, IDS["SPELL_WILD_BOLT_FROST"]: 16,
         IDS["SPELL_WILD_BOLT_NATURE"]: 8}
HITS = {IDS["SPELL_ARC_LATTICE_HIT"]: 8, IDS["SPELL_RUNE_FLOOR_HIT"]: 64, IDS["SPELL_RECOIL_HIT"]: 4,
        IDS["SPELL_OVERCHARGED_PULSE"]: 64, IDS["SPELL_SHAFT_ARC_HIT"]: 8, IDS["SPELL_SPARK_TOUCH_BLUE"]: 8,
        IDS["SPELL_SPARK_TOUCH_GOLD"]: 64, IDS["SPELL_SPARK_TOUCH_RED"]: 4}
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_MOD_DAMAGE_PERCENT_TAKEN = 4, 87
SCHOOL_PHYSICAL, SCHOOL_SHADOW = 1, 32
REVELOSH, GROUNDED_SHAFT, WILD_SPARK = 6910, 301210, 301211
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
NO_REFLECTION = 0x80
IS_CHANNELED = 0x4
# V / s3.10 "never wired": the spec's Rune of Death, Overload and the other WRONG looks.
WRONG_VISUALS = {5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944, 12851, 861, 9248, 10942, 1506, 11147}


class ReveloshTest(unittest.TestCase):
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
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d1_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsRevelosh{ 214740, 214779 }", self.header)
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
        # rule 17: every hit the script or the registry lands carries the tank row
        self.assertEqual(self.script.count("spec.tankPct = "), 3)   # arcs, the pulse, the Shaft
        self.assertGreaterEqual(self.script.count(".TankDamage("), 3)

    def test_the_bolts(self):
        for spell_id, school in BOLTS.items():
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                raw = spell["raw_overrides"]
                self.assertEqual(spell["school"], school)
                self.assertEqual(spell["cast_time_ms"], rv.BOLT_CAST_MS)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(int(raw["InterruptFlags"]), 0)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION)
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        # the header's bolt table names the same schools (SpellSchoolMask) in the same order
        masks = re.search(r"kBoltSchoolMasks\{ \{ ([^}]+) \} \}", self.logic).group(1)
        self.assertEqual([int(m, 16) for m in masks.split(", ")], list(BOLTS.values()))
        self.assertIn("args.AddSpellBP0(int32(amount));", self.script)
        self.assertIn("me->GetSpellHistory()->IsSchoolLocked(SpellSchoolMask(mask))", self.script)

    def test_only_the_command_can_be_kicked(self):
        # s7 #9 A: Command the Shaft is the Shadow kick; the surge is a Physical bar nobody interrupts; nothing else of
        # his is Shadow.
        command = IDS["SPELL_COMMAND_THE_SHAFT"]
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            with self.subTest(spell=spell_id):
                if spell_id == command:
                    self.assertEqual((raw["InterruptFlags"], raw["PreventionType"]), (15, 1))
                    self.assertEqual(spell["school"], SCHOOL_SHADOW)
                    self.assertEqual(spell["cast_time_ms"], rv.COMMAND_CAST_MS)
                else:
                    self.assertEqual(int(raw.get("InterruptFlags", 0)), 0)
                    if spell["cast_time_ms"]:
                        self.assertNotEqual(spell["school"], SCHOOL_SHADOW)
        surge = self.spells[IDS["SPELL_WILD_SURGE"]]
        self.assertEqual(surge["school"], SCHOOL_PHYSICAL)
        self.assertEqual(surge["cast_time_ms"], rv.SURGE_CAST_MS)
        self.assertEqual(int(surge["raw_overrides"]["PreventionType"]), 0)
        self.assertIn("me->CastSpell(me, SPELL_WILD_SURGE, false)", self.script)
        self.assertIn("me->CastSpell(me, SPELL_COMMAND_THE_SHAFT, false)", self.script)
        self.assertIn("d.interrupts.emplace_back(0u, uint32(SPELL_COMMAND_THE_SHAFT)", self.script)
        self.assertEqual(self.script.count("d.interrupts."), 1)

    def test_his_own_auras_are_dummy_or_damage_taken(self):
        # rule 8: nothing his stun immunity would refuse; the stun and the frog are the script's.
        for name, taken in (("SPELL_BACKFIRE", rv.BACKFIRE_TAKEN_PCT),
                            ("SPELL_EMPTY_HANDED", rv.EMPTY_HANDED_TAKEN_PCT), ("SPELL_OVERCHARGED", 0),
                            ("SPELL_SHAFT_STUN", 0)):
            spell = self.spells[IDS[name]]
            with self.subTest(spell=name):
                self.assertEqual(spell["dispel"], 0)
                self.assertEqual(spell["effect1"]["type"], EFFECT_APPLY_AURA)
                if taken:
                    self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN)
                else:
                    self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(self.spells[IDS["SPELL_BACKFIRE"]]["duration_ms"], rv.BACKFIRE_MS)
        self.assertEqual(self.spells[IDS["SPELL_SHAFT_STUN"]]["duration_ms"], rv.STUN_MS)
        self.assertIn("me->SetControlled(true, UNIT_STATE_STUNNED);", self.script)
        self.assertIn("me->SetDisplayId(kFrogDisplay, Tune::kFrogDisplayScale);", self.script)
        self.assertIn(f"uint32 constexpr kFrogDisplay = {rv.FROG_DISPLAY};", self.script)
        self.assertEqual(rv.FROG_DISPLAY, visuals.DISPLAY_FROG_4)

    def test_static_stacks_and_cannot_be_dispelled(self):
        spell = self.spells[IDS["SPELL_STATIC"]]
        self.assertEqual(spell["dispel"], 0)
        self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(spell["raw_overrides"]["CumulativeAura"], rv.STACK_LIMIT)
        self.assertEqual(spell["duration_ms"], rv.STATIC_MS)
        self.assertEqual(self._tune("kStaticStackLimit"), str(rv.STACK_LIMIT))
        self.assertIn("fewest.auraSpell = SPELL_STATIC;", self.script)

    def test_the_header_numbers_are_the_dts(self):
        self.assertEqual(self._tune("kBoltCastMs"), str(rv.BOLT_CAST_MS))
        self.assertEqual(self._tune("kSurgeCastMs"), str(rv.SURGE_CAST_MS))
        self.assertEqual(self._tune("kCommandCastMs"), str(rv.COMMAND_CAST_MS))
        self.assertEqual(self._tune("kBackfireMs"), str(rv.BACKFIRE_MS))
        self.assertEqual(self._tune("kStunMs"), str(rv.STUN_MS))
        self.assertEqual(self._tune("kRuneLookMs"), str(rv.RUNE_LOOK_MS))
        self.assertEqual(self._tune("kBackfireDamageTakenPct"), f"{rv.BACKFIRE_TAKEN_PCT}.f")
        self.assertEqual(self._tune("kBluePct"), "25.f,40.f")
        self.assertEqual(self._tune("kGoldPct"), "40.f,45.f")
        self.assertEqual(self._tune("kRedPct"), "40.f,70.f")
        self.assertEqual(self._tune("kShaftArcPct"), "10.f,15.f")
        self.assertEqual(self._tune("kSparkPct"), "35.f")
        self.assertEqual(self._tune("kOverchargedPulsePct"), "25.f")

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_WILD_BOLT_ARCANE", visuals.RV_BOLT_ARCANE),
                             ("SPELL_WILD_BOLT_FIRE", visuals.RV_BOLT_FIRE),
                             ("SPELL_WILD_BOLT_FROST", visuals.RV_BOLT_FROST),
                             ("SPELL_WILD_BOLT_NATURE", visuals.RV_BOLT_NATURE),
                             ("SPELL_ARC_LATTICE_HIT", visuals.RV_ARC_BLUE),
                             ("SPELL_ARC_LATTICE_BEAM", visuals.RV_ARC_CHAIN),
                             ("SPELL_RUNE_FLOOR_LOOK", visuals.RV_RUNE_GOLD),
                             ("SPELL_RECOIL_HIT", visuals.RV_RECOIL),
                             ("SPELL_SHAFT_GLOW_BLUE", visuals.RV_SHAFT_GLOW_BLUE),
                             ("SPELL_SHAFT_GLOW_GOLD", visuals.RV_SHAFT_GLOW_GOLD),
                             ("SPELL_SHAFT_GLOW_RED", visuals.RV_SHAFT_GLOW_RED),
                             ("SPELL_BACKFIRE", visuals.RV_BACKFIRE),
                             ("SPELL_BACKLASH_LOOK", visuals.RV_BACKLASH),
                             ("SPELL_SHAFT_STUN", visuals.RV_STUN),
                             ("SPELL_SHAFT_ARC_LOOK", visuals.RV_SHAFT_ARC)):
            self.assertEqual(self.spells[IDS[name]]["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        for name in ("SPELL_ARC_LATTICE_BEAM", "SPELL_SHAFT_ARC_LOOK"):
            self.assertTrue(self.spells[IDS[name]]["raw_overrides"]["AttributesEx"] & IS_CHANNELED, name)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_his_row_and_the_helpers(self):
        row = self.edits[REVELOSH]
        self.assertEqual(row["ScriptName"], "boss_revelosh_rework")
        self.assertEqual(float(row["HealthModifier"]), rv.HEALTH_MODIFIER)
        self.assertNotIn("DamageModifier", row)     # the stock 2.4 (s3.6)
        self.assertIn(f"float constexpr kRevelosh = {rv.HEALTH_MODIFIER}f;", self.header)
        for entry, name in ((GROUNDED_SHAFT, "Grounded Shaft"), (WILD_SPARK, "Wild Spark")):
            helper = self.creatures[entry]
            with self.subTest(entry=entry):
                self.assertEqual(helper["name"], name)
                self.assertEqual(helper.get("ScriptName", ""), "")
                self.assertEqual(int(helper["unit_flags"]), 0x2 | 0x02000000)
                self.assertEqual(int(helper["flags_extra"]), 0x40)
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertIn(f"NPC_GROUNDED_SHAFT          = {GROUNDED_SHAFT},", self.header)
        self.assertIn(f"NPC_WILD_SPARK              = {WILD_SPARK},", self.header)

    # --- the texts and the stave --------------------------------------------------------------------------------------

    def test_the_texts(self):
        rows = re.findall(r"\(6910, (\d), 0, '((?:[^']|'')*)', (\d+),", self.sql)
        self.assertEqual([int(g) for g, _t, _ty in rows], list(range(10)))
        yells = {0, 5, 7, 9}
        for group, _text, kind in rows:
            self.assertEqual(int(kind), 14 if int(group) in yells else 41, group)
        self.assertEqual(rows[1][1], "The Shaft of Tsol flares |cFF3FA9F5blue|r!")
        self.assertEqual(rows[9][1], "Stick... was... Revelosh''s...")
        for name, group in (("SAY_AGGRO", 0), ("EMOTE_SURGE_BLUE", 1), ("EMOTE_SURGE_GOLD", 2), ("EMOTE_SURGE_RED", 3),
                            ("EMOTE_COMMAND", 4), ("SAY_BACKFIRE", 5), ("EMOTE_OVERCHARGED", 6), ("SAY_SHAFT", 7),
                            ("EMOTE_SHAFT", 8), ("SAY_DEATH", 9)):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},", name)

    def test_the_held_stave(self):
        self.assertIn(f"(6910, 1, {visuals.RV_HELD_ITEM}, 0, 0, 0);", self.sql)
        self.assertIn("UPDATE `creature` SET `equipment_id` = 1 WHERE `guid` = 27532 AND `id` = 6910;", self.sql)

    # --- the drill ----------------------------------------------------------------------------------------------------

    def test_the_drill_tags_match_bm(self):
        bm_src = os.environ.get("BM_SRC")
        drill = Path(bm_src) / "MechanicDrill.h" if bm_src else None
        if not drill or not drill.is_file():
            self.skipTest("BM_SRC is not set to mod-boss-mechanics' src")
        bm = dict((name, int(value)) for name, value in re.findall(
            r"constexpr std::uint32_t (kUlTag\w+) = (\d+);", drill.read_text(encoding="utf-8")))
        table = re.findall(r"\{ (TAG_\w+), \"(kUlTag\w+)\" \}", self.logic)
        self.assertEqual(len(table), 6)
        for tag_name, drill_name in table:
            value = int(re.search(rf"\b{tag_name}\s*=\s*(\d+),", self.logic).group(1))
            self.assertEqual(bm.get(drill_name), value, drill_name)


if __name__ == "__main__":
    unittest.main()
