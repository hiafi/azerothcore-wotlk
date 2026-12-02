"""
Uldaman build WP-D6, Galgann Firehammer: source/npcs/uldaman/galgann_firehammer.py (his columns, the Blasting Charge
301235, the Lit Fuse 301236 and the spells 214950-214964), data/sql/updates/pending_db_world/
rev_galgann_firehammer_uldaman.sql (his SmartAI and texts), and the C++ they must agree with (modules/mod-dungeon-bosses
src/Uldaman/GalgannLogic.h and boss_galgann_firehammer_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table is diffed against MechanicDrill.h once
WP-G2 has written the drill's Galgann row (LESSONS A.3 #4); without it, or before that row exists, that test is
skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_galgann.py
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
LOGIC = MDB / "GalgannLogic.h"
SCRIPT = MDB / "boss_galgann_firehammer_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_galgann_firehammer_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "galgann_firehammer.py"


def _dt_constants() -> SimpleNamespace:
    """galgann_firehammer.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


gf = _dt_constants()

FIRST = 214950
SLICE = range(214950, 214990)
NAMES = ("SPELL_FUSE_EMBERS", "SPELL_FUSE_SNUFF", "SPELL_CAVE_IN_BLAST", "SPELL_CAVE_IN_SHAKE",
         "SPELL_BURNING_RUBBLE", "SPELL_RUBBLE_SLOW", "SPELL_BLAST_LOOK", "SPELL_FALL_LOOK", "SPELL_FALL_RING_LOOK",
         "SPELL_RUBBLE_LOOK", "SPELL_FIREBOMB_THROW", "SPELL_FIREBOMB_HIT", "SPELL_AMPLIFY_FLAMES",
         "SPELL_CHOKING_SMOKE", "SPELL_CHOKING_SMOKE_HIT")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
HITS = ("SPELL_FUSE_SNUFF", "SPELL_CAVE_IN_BLAST", "SPELL_CAVE_IN_SHAKE", "SPELL_BURNING_RUBBLE",
        "SPELL_FIREBOMB_HIT", "SPELL_CHOKING_SMOKE_HIT")
EFFECT_SCHOOL_DAMAGE, EFFECT_APPLY_AURA = 2, 6
AURA_DUMMY, AURA_MOD_DECREASE_SPEED, AURA_MOD_DAMAGE_PERCENT_TAKEN = 4, 33, 87
SCHOOL_FIRE = 4
GALGANN, BLASTING_CHARGE, LIT_FUSE = 7291, 301235, 301236
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
NO_REFLECTION = 0x80
NO_REDIRECTION = 0x8
# V / s3.10 "never wired": the WRONG looks (Shredder Sparks' blue orb 6944 among them).
WRONG_VISUALS = {5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944, 12851, 861, 9248, 10942, 1506, 11147}
# s7 #21 A
CHARGE_SPOTS = ((-14.2, 413.8), (-6.8, 401.2), (-2.2, 422.8), (18.2, 411.2))


class GalgannTest(unittest.TestCase):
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

    def test_the_spells_sit_in_the_d6_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsGalgann{ 214950, 214989 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_every_hit_is_a_fire_resolve_copy(self):
        # SP: every hit is Fire, so Amplify Flames (+50% Fire taken) raises each by half.
        for name in HITS:
            spell_id = IDS[name]
            with self.subTest(spell=name):
                spell = self.spells[spell_id]
                self.assertEqual(spell["school"], SCHOOL_FIRE)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
        # rule 17: every hit the script or the registry lands carries the tank row
        self.assertEqual(self.script.count("spec.tankPct = "), 3)    # the snuff, the shake, the smoke
        self.assertGreaterEqual(self.script.count(".TankDamage("), 4)   # cave-in (x2), rubble, firebombs
        # SP: Weakened only on the firebombs
        self.assertEqual(self.script.count(".Weakened()"), 1)
        self.assertNotIn("spec.weakened = true", self.script)

    def test_nothing_has_a_bar_or_a_kick(self):
        # The kick table: Galgann has no kickable cast; every cast of his is triggered (no bar to lock out).
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(spell["cast_time_ms"], 0)
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        self.assertNotIn("d.interrupts", self.script)
        for name in ("SPELL_AMPLIFY_FLAMES", "SPELL_FIREBOMB_THROW", "SPELL_FUSE_EMBERS", "SPELL_RUBBLE_LOOK",
                     "SPELL_BLAST_LOOK"):
            self.assertRegex(self.script, rf"CastSpell\([^;]*{name}, true\)", name)

    def test_amplify_flames_is_the_magic_dispel(self):
        spell = self.spells[IDS["SPELL_AMPLIFY_FLAMES"]]
        effect = spell["effect1"]
        self.assertEqual(spell["dispel"], 1)
        self.assertEqual(spell["duration_ms"], gf.AMPLIFY_MS)
        self.assertEqual(effect["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual((effect["base_points"], effect["die_sides"]), (gf.AMPLIFY_TAKEN_PCT, 0))
        self.assertEqual(effect["misc_value"], SCHOOL_FIRE)
        self.assertFalse(spell["attributes"] & NO_IMMUNITIES)      # a bubble may clear it like any Magic debuff
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_AMPLIFY_FLAMES)", self.script)
        self.assertEqual(self.script.count("d.dispels."), 1)
        # s7 #24 A: nobody carrying it may take a fuse (the touch and the bots' claim alike)
        self.assertIn("spec.who.auraSpell = SPELL_AMPLIFY_FLAMES;", self.script)
        self.assertIn("spec.who.maxStacks = 0;", self.script)

    def test_choking_smoke_stacks_and_cannot_be_dispelled(self):
        spell = self.spells[IDS["SPELL_CHOKING_SMOKE"]]
        self.assertEqual(spell["dispel"], 0)
        self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(spell["raw_overrides"]["CumulativeAura"], gf.SMOKE_STACK_LIMIT)
        self.assertEqual(self._tune("kSmokeStackLimit"), str(gf.SMOKE_STACK_LIMIT))

    def test_the_rubble_slows(self):
        spell = self.spells[IDS["SPELL_RUBBLE_SLOW"]]
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_DECREASE_SPEED)
        self.assertEqual(spell["effect1"]["base_points"] + spell["effect1"]["die_sides"], -gf.RUBBLE_SLOW_PCT)
        self.assertEqual(spell["duration_ms"], gf.RUBBLE_SLOW_MS)
        self.assertIn(".Rider(SPELL_RUBBLE_SLOW)", self.script)

    def test_the_header_numbers_are_the_dts(self):
        self.assertEqual(self._tune("kAmplifyMs"), str(gf.AMPLIFY_MS))
        self.assertEqual(self._tune("kAmplifyTakenPct"), f"{gf.AMPLIFY_TAKEN_PCT}.f")
        self.assertEqual(self._tune("kRubbleSlowMs"), str(gf.RUBBLE_SLOW_MS))
        self.assertEqual(self._tune("kRubbleSlowPct"), f"{gf.RUBBLE_SLOW_PCT}.f")
        self.assertEqual(self._tune("kBombMissileSpeed"), f"{gf.BOMB_MISSILE_SPEED:g}.f")
        self.assertEqual(self.spells[IDS["SPELL_FIREBOMB_THROW"]]["raw_overrides"]["Speed"], gf.BOMB_MISSILE_SPEED)
        # SP Build spec percents
        self.assertEqual(self._tune("kSnuffPct"), "15.f,25.f")
        self.assertEqual(self._tune("kBlastPct"), "50.f,75.f")
        self.assertEqual(self._tune("kShakePct"), "10.f,15.f")
        self.assertEqual(self._tune("kRubblePct"), "10.f,20.f")
        self.assertEqual(self._tune("kBombPct"), "30.f,45.f")
        self.assertEqual(self._tune("kSmokePctPerStack"), "1.f")
        self.assertEqual(self._tune("kFuseSpeed"), "3.f,4.f")

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_FUSE_EMBERS", visuals.GF_FUSE), ("SPELL_BLAST_LOOK", visuals.GF_BLAST),
                             ("SPELL_FALL_LOOK", visuals.GF_FALL), ("SPELL_FALL_RING_LOOK", visuals.GF_FALL_RING),
                             ("SPELL_RUBBLE_LOOK", visuals.GF_RUBBLE), ("SPELL_FIREBOMB_THROW", visuals.GF_BOMB),
                             ("SPELL_AMPLIFY_FLAMES", visuals.GF_AMPLIFY),
                             ("SPELL_CHOKING_SMOKE", visuals.GF_SMOKE)):
            self.assertEqual(self.spells[IDS[name]]["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        for name in ("SPELL_FUSE_EMBERS", "SPELL_RUBBLE_LOOK"):
            self.assertEqual(self.spells[IDS[name]]["duration_ms"], -1, name)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_his_row(self):
        row = self.edits[GALGANN]
        self.assertEqual(row["ScriptName"], "boss_galgann_firehammer_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(float(row["HealthModifier"]), gf.HEALTH_MODIFIER)
        self.assertNotIn("DamageModifier", row)     # GF0: the stock 2.4 on normal (s3.6)
        self.assertIn(f"float constexpr kGalgann = {gf.HEALTH_MODIFIER}f;", self.header)
        # bound and registered together (R-1-FW m-4)
        self.assertIn("bool constexpr kBound = true;", self.script)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_galgann_firehammer_rework,", self.script)

    def test_the_helpers(self):
        self.assertIn(f"NPC_BLASTING_CHARGE         = {BLASTING_CHARGE},", self.header)
        self.assertIn(f"NPC_FUSE_HEAD               = {LIT_FUSE},", self.header)
        for entry, name in ((BLASTING_CHARGE, "Blasting Charge"), (LIT_FUSE, "Lit Fuse")):
            helper = self.creatures[entry]
            with self.subTest(entry=entry):
                self.assertEqual(helper["name"], name)
                self.assertEqual(helper.get("ScriptName", ""), "")
                self.assertEqual(int(helper["unit_flags"]), 0x2 | 0x02000000)    # never a target (rule 34)
                self.assertEqual(int(helper["flags_extra"]), 0x40)
                self.assertEqual(int(helper.get("difficulty_entry_1", 0)), 0)   # helpers: no heroic copy (H)
        keg = self.models[BLASTING_CHARGE]
        self.assertEqual(int(keg["CreatureDisplayID"]), visuals.GF_KEG)
        self.assertEqual(int(keg["CreatureDisplayID"]), visuals.DISPLAY_KEG)
        low, high = visuals.KEG_SCALE_RANGE
        self.assertTrue(low <= float(keg["DisplayScale"]) <= high)
        self.assertEqual(int(self.models[LIT_FUSE]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)
        # the blown keg: the broken display at its scale, swapped in one call (rule 4)
        self.assertIn(f"uint32 constexpr kBrokenKegDisplay = {visuals.DISPLAY_KEG_BROKEN};", self.script)
        self.assertEqual(visuals.GF_KEG_BROKEN, visuals.DISPLAY_KEG_BROKEN)
        self.assertEqual(self._tune("kBrokenKegScale"), f"{visuals.KEG_BROKEN_SCALE}f")
        self.assertIn("keg->SetDisplayId(kBrokenKegDisplay, Tune::kBrokenKegScale);", self.script)
        # both minted displays are V's (lib/test_uldaman_vfx.py pins their rows and model info)
        self.assertIn(visuals.DISPLAY_KEG, visuals.MINTED_CREATURE_DISPLAYS)
        self.assertIn(visuals.DISPLAY_KEG_BROKEN, visuals.MINTED_CREATURE_DISPLAYS)

    def test_the_cpp_display_literals_are_the_visuals(self):
        """R-2-S2B n2 (rule 4, RB-16): the C++ copies of the broken keg's display and scale are _visuals.py's."""
        display = re.search(r"kBrokenKegDisplay = (\d+);", self.script)
        self.assertIsNotNone(display)
        self.assertEqual(int(display[1]), visuals.DISPLAY_KEG_BROKEN)
        self.assertEqual(visuals.GF_KEG_BROKEN, visuals.DISPLAY_KEG_BROKEN)
        self.assertEqual(float(self._tune("kBrokenKegScale").rstrip("f")), visuals.KEG_BROKEN_SCALE)

    def test_the_fuse_heads_need_two_stompers(self):
        """R-2-S2B M1 and m2: the heads start 3 yd out along their lines, one player snuffs one head per retake gap
        (the kit's retakeGap), and the tank and the healer claim a head last (the tank stays in the park)."""
        self.assertEqual(self._tune("kFuseStartYd"), "3.f")
        self.assertEqual(self._tune("kFuseRetakeMs"), "4000")
        self.assertIn("FuseStart(from,", self.script)
        self.assertIn("spec.retakeGap = Ms(Tune::kFuseRetakeMs);", self.script)
        self.assertIn("order.roleLast = BossMechanics::Role::Tank | BossMechanics::Role::Healer;", self.script)
        self.assertNotIn("Position const start = me->GetPosition();", self.script)

    def test_the_charge_spots_are_the_ruling(self):
        spots = re.findall(r"\{ (-?\d+\.\d)f, (-?\d+\.\d)f \},", self.logic[self.logic.index("kChargeSpots"):])[:4]
        self.assertEqual(tuple((float(x), float(y)) for x, y in spots), CHARGE_SPOTS)
        self.assertIn("kCaveMiddle{ 1.2f, 411.2f }", self.logic)

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev_drops_his_smartai_and_adds_the_texts(self):
        statements = skeleton._statements(SQL)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 7291", statements)
        # line 0 is stock and stays: only groups 1-5 are replaced
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 7291 AND `GroupID` BETWEEN 1 AND 5",
                      statements)
        rows = re.findall(r"\(7291, (\d), 0, '((?:[^']|'')*)', (\d+),", self.sql)
        kinds = {int(group): int(kind) for group, _text, kind in rows}
        texts = dict(re.findall(r"\b(SAY_\w+|EMOTE_\w+)\s*=\s*(\d+),", self.logic))
        self.assertEqual(set(kinds), {int(texts[n]) for n in texts} - {0})
        for name, group in texts.items():
            if int(group) == 0:
                continue
            with self.subTest(text=name):
                self.assertEqual(kinds[int(group)], 41 if name.startswith("EMOTE_") else 14)
        self.assertNotIn("TextRange`, `comment`) VALUES\n(7291, 0", self.sql)

    # --- the drill (LESSONS A.3 #4) -----------------------------------------------------------------------------------

    def test_the_drill_tags_match_the_bm_drill(self):
        bm = os.environ.get("BM_SRC")
        drill = Path(bm) / "MechanicDrill.h" if bm else None
        if not drill or not drill.exists():
            self.skipTest("BM_SRC not set")
        text = drill.read_text(encoding="utf-8")
        table = re.findall(r"\{ (TAG_\w+), \"(kUlTag\w+)\" \}", self.logic)
        tags = dict(re.findall(r"\b(TAG_\w+)\s*=\s*(\d+),", self.logic))
        if not any(re.search(rf"constexpr std::uint32_t {name} = ", text) for _tag, name in table):
            self.skipTest("WP-G2 has not written the drill's Galgann row yet")
        for tag, name in table:
            with self.subTest(tag=tag):
                found = re.search(rf"constexpr std::uint32_t {name} = (\d+);", text)
                self.assertIsNotNone(found, name)
                self.assertEqual(int(found.group(1)), int(tags[tag]))


if __name__ == "__main__":
    unittest.main()
