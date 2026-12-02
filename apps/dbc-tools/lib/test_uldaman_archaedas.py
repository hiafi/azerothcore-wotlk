"""
Uldaman build WP-D9: Archaedas (2748) and his walkers, source/npcs/uldaman/archaedas.py against the C++
(modules/mod-dungeon-bosses src/Uldaman/ArchaedasLogic.h, boss_archaedas_rework.cpp, UldamanRework.h) and the core SQL
rev rev_archaedas_uldaman.sql (handoff s3.5 row D9, rules 2, 4, 9, 10, 16, 21, 27, 33, 41, 42; s7 #9 A, #10 A, #18 A,
#22 A; s3.10).

Checks: the spells sit in D9's slice and the C++ names the same ids and names; the player hits ignore the caster's
modifiers and are never reflected or redirected; the Tremor bar cannot be kicked; Hardening is the one Magic dispel, its
petrify cannot be dispelled; the looks are V's picks and never a WRONG one; the bindings (2748 and the four earthen
entries, the lane stalker) and the C++ registers exactly those names; the rev drops the five SmartAI sets, moves the two
outside Warders to the header's door-gap posts and writes texts 4, 5, 6 and 11 (0-3 stock).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_archaedas.py
"""

from __future__ import annotations

import ast
import math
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
LOGIC = MDB / "ArchaedasLogic.h"
SCRIPT = MDB / "boss_archaedas_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_archaedas_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "archaedas.py"


def _dt_constants() -> SimpleNamespace:
    """archaedas.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


ar = _dt_constants()

SLICE = range(215070, 215120)
# id: (the C++ name, the spell's name)
SPELLS = {
    215070: ("SPELL_WAKE_BEAM", "Wake the Hall"),
    215071: ("SPELL_MARCHER_HIT", "Marching Earthen"),
    215072: ("SPELL_SHATTERPOINT_HIT", "Shatterpoint"),
    215073: ("SPELL_SHATTERPOINT_LOOK", "Shatterpoint"),
    215074: ("SPELL_WHIRL_LOOK", "Whirlwind"),
    215075: ("SPELL_WHIRL_HIT", "Whirlwind"),
    215076: ("SPELL_WARDER_HIT", "Trample"),
    215077: ("SPELL_CRACK_HIT", "Cracked Floor"),
    215078: ("SPELL_CRACK_LOOK", "Cracked Floor"),
    215079: ("SPELL_TREMOR_BAR", "Tremor"),
    215080: ("SPELL_TREMOR_HIT", "Tremor"),
    215081: ("SPELL_HARDENING", "Hardening"),
    215082: ("SPELL_HARDENED", "Hardened"),
    215083: ("SPELL_HARDENED_HIT", "Hardened"),
}
SCRIPT_HITS = (215083,)
RESOLVE_COPIES = {215071: 1, 215072: 8, 215075: 1, 215076: 1, 215077: 8, 215080: 8}     # id: school mask
EFFECT_SCHOOL_DAMAGE, EFFECT_APPLY_AURA = 2, 6
AURA_DUMMY, AURA_MOD_STUN, AURA_MOD_DECREASE_SPEED = 4, 12, 33
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_REDIRECTION, NO_REFLECTION = 0x00000008, 0x00000080
NON_ATTACKABLE, NOT_SELECTABLE = 0x2, 0x02000000
ARCHAEDAS, LANE_STALKER = 2748, 301255
WALKERS = (7309, 7077, 7076, 10120)
# s3.10: Ground Fissure (draws nothing on a unit), Crystal Gaze (a stun pose): never wired.
WRONG_VISUALS = {13341, 861}


class ArchaedasTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = skeleton._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// Marchers per wake and the health")]
        cls.statements = [" ".join(s.split()) for s in re.sub(r"^--.*$", "", cls.sql, flags=re.M).split(";")
                          if s.strip()]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d9_slice(self):
        self.assertEqual(sorted(self.spells), sorted(SPELLS))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsArchaedas{ 215070, 215119 }", self.header)

    def test_the_cpp_names_the_same_ids_and_the_names_match(self):
        for spell_id, (name, label) in SPELLS.items():
            with self.subTest(spell=spell_id):
                self.assertRegex(self.logic, rf"\b{name}\s*=\s*{spell_id},")
                self.assertEqual(self.spells[spell_id]["name"], label)

    def test_player_hits_ignore_modifiers_and_are_never_reflected(self):
        for spell_id in SCRIPT_HITS:
            with self.subTest(spell=spell_id):
                spell = self.spells[spell_id]
                raw = spell["raw_overrides"]
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(int(spell["effect1"].get("die_sides", 0) or 0), 0)
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REDIRECTION and raw["AttributesEx"] & NO_REFLECTION)
        for spell_id, school in RESOLVE_COPIES.items():
            with self.subTest(spell=spell_id):
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(self.spells[spell_id]["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertEqual(self.spells[spell_id]["school"], school)
        # the C++ deals the script hit by percent of his reference row (RefFlatOn: the tank row on the tank) and every
        # registry hit reaches the tank too (rule 17)
        self.assertIn("RefFlatOn(p, Tune::kHardenedPct(heroic))", self.script)
        self.assertEqual(self.script.count(".Damage("), self.script.count(".TankDamage("))

    def test_no_bar_can_be_kicked(self):
        # s7 #9 A: Archaedas has no kickable cast.
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        self.assertEqual(self.spells[215079]["cast_time_ms"], ar.TREMOR_CAST_MS)
        self.assertEqual(int(self.spells[215079]["raw_overrides"]["PreventionType"]), 0)
        self.assertNotIn("d.interrupts", self.script)

    def test_dispels(self):
        # s7 #10 A, rule 27: Hardening is the Magic dispel expected; nothing else of his can be dispelled.
        self.assertEqual(self.spells[215081]["dispel"], 1)
        self.assertIn("d.dispels.emplace_back(SPELL_HARDENING, Tune::kHardeningDispelPriority)", self.script)
        for spell_id, spell in self.spells.items():
            if spell_id != 215081:
                with self.subTest(spell=spell_id):
                    self.assertEqual(spell["dispel"], 0)
        hardening = self.spells[215081]
        self.assertEqual(hardening["effect1"]["apply_aura"], AURA_MOD_DECREASE_SPEED)
        self.assertEqual(int(hardening["effect1"]["base_points"]) + int(hardening["effect1"]["die_sides"]),
                         -ar.HARDENING_SLOW_PCT)
        self.assertEqual(hardening["raw_overrides"]["CumulativeAura"], ar.HARDENING_MAX_STACKS)
        self.assertGreater(hardening["duration_ms"], ar.HARDENING_MS)
        # R-2-S3 M-2: the script keeps the aura on past its 10 s petrify (the slack), and the aura's own backstop is
        # longer still, so the carrier's update never expires it before the boss checks it
        self.assertGreater(hardening["duration_ms"], ar.HARDENING_MS + ar.HARDENING_AURA_SLACK_MS)
        self.assertEqual(self.script.count("aura->SetDuration(HardeningAuraLeftMs("), 2)
        self.assertNotRegex(self.script, r"SetDuration\(int32\(Tune::kHardeningMs")
        hardened = self.spells[215082]
        self.assertEqual(hardened["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(hardened["duration_ms"], ar.HARDENED_MS)
        self.assertEqual(self.spells[215070]["duration_ms"], ar.LANE_WARN_MS)
        self.assertEqual(self.spells[215078]["duration_ms"], ar.CRACK_MS)

    def test_the_header_numbers_are_the_dts(self):
        self.assertEqual(self._tune("kLaneWarnMs"), str(ar.LANE_WARN_MS))
        self.assertEqual(self._tune("kTremorCastMs"), str(ar.TREMOR_CAST_MS))
        self.assertEqual(self._tune("kCrackMs"), str(ar.CRACK_MS))
        self.assertEqual(self._tune("kHardeningMs"), str(ar.HARDENING_MS))
        self.assertEqual(self._tune("kHardeningMaxStacks"), str(ar.HARDENING_MAX_STACKS))
        self.assertEqual(self._tune("kHardeningSlowPctPerStack"), str(ar.HARDENING_SLOW_PCT))
        self.assertEqual(self._tune("kHardenedMs"), str(ar.HARDENED_MS))
        self.assertEqual(self._tune("kHardeningAuraSlackMs"), str(ar.HARDENING_AURA_SLACK_MS))
        self.assertIn(f"float constexpr kArchaedas = {ar.HEALTH_MODIFIER}f;", self.header)
        # the engine's rounding (CreatureData.h GenerateHealth: ceil of base x float(mod)) is the header's normal health
        normal = int(re.search(r"NH<std::uint32_t> constexpr kArchaedas\{ (\d+), (\d+) \};", self.header).group(1))
        self.assertEqual(math.ceil(skeleton.BASE_HEALTH[(1, 40)] * ar.HEALTH_MODIFIER), normal)

    def test_the_looks_are_the_approved_picks(self):
        for spell_id, visual in ((215070, visuals.AR_WAKE_BEAM), (215073, visuals.AR_SHATTER),
                                 (215074, visuals.AR_WHIRL), (215078, visuals.AR_CRACK_DUST),
                                 (215079, visuals.AR_TREMOR), (215081, visuals.AR_HARDEN_SLOW),
                                 (215082, visuals.AR_HARDEN_STONE)):
            self.assertEqual(self.spells[spell_id]["raw_overrides"]["SpellVisualID_1"], visual, spell_id)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_creatures(self):
        boss = self.edits[ARCHAEDAS]
        self.assertEqual(boss["ScriptName"], "boss_archaedas_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(boss["CreatureImmunitiesId"], skeleton.IMMUNITY_BOSS_STUN)
        self.assertEqual(int(boss["flags_extra"]), skeleton.BOSS_FLAGS_EXTRA)
        self.assertNotIn("DamageModifier", boss, "s3.6: the stock tank hits until T")
        for entry in WALKERS:
            with self.subTest(entry=entry):
                row = self.edits[entry]
                self.assertEqual(row["ScriptName"], "npc_uldaman_earthen_walker")
                self.assertEqual(row["AIName"], "")
                self.assertEqual(int(row["unit_flags"]), NON_ATTACKABLE | NOT_SELECTABLE)
        stalker = self.creatures[LANE_STALKER]
        self.assertEqual(stalker["ScriptName"], "npc_uldaman_lane_stalker")
        self.assertEqual(stalker["unit_flags"], NON_ATTACKABLE | NOT_SELECTABLE)
        self.assertEqual(self.models[LANE_STALKER]["CreatureDisplayID"], visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertIn("NPC_LANE_STALKER            = 301255", self.header)
        # the C++ registers exactly these names, switched on (R-1-FW m-4: registered == bound)
        self.assertIn("bool constexpr kBound = true;", self.script)
        for name in ("boss_archaedas_rework", "npc_uldaman_earthen_walker", "npc_uldaman_lane_stalker"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({name},", self.script)
        # rule 32: the walkers are keyed by entry, never the gear's look-alike 301200
        self.assertNotIn("NPC_WAKING_EARTHEN_GEAR", self.script)

    def test_his_stone_is_the_shared_copy(self):
        # R-2-S3: stock 10255's FREEZE mechanic is in his stun-immune set 1972 (AddAura refused it): he wears the
        # shared slice's copy 214721 (declared once, in instance.py, bound to the stock AuraScript); the walkers 10255.
        self.assertIn("SPELL_STONED_COPY = 214721;", self.header)
        self.assertIn("SPELL_BOSS_STONED = UldamanRework::SPELL_STONED_COPY;", self.logic)
        self.assertEqual(self.edits[ARCHAEDAS]["CreatureImmunitiesId"], skeleton.IMMUNITY_BOSS_STUN)
        for call in ("Stone(me, SPELL_BOSS_STONED)", "me->HasAura(SPELL_BOSS_STONED)",
                     "me->RemoveAurasDueToSpell(SPELL_BOSS_STONED)"):
            self.assertIn(call, self.script)
        self.assertNotRegex(self.script, r"Stone\(me\)")
        self.assertNotRegex(self.script, r"me->(?:HasAura|RemoveAurasDueToSpell|AddAura)\(SPELL_STONED\)")
        reg = skeleton._load()
        stone = next(e for e in reg.spells if int(e["id"]) == 214721)
        self.assertEqual(stone.get("mechanic", 0) or 0, 0)
        self.assertEqual(int(stone["effect1"].get("mechanic", 0) or 0), 0)
        self.assertIn((214721, "spell_uldaman_stoned_aura"),
                      {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names})

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev_drops_the_stock_smartai(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN (2748, 7076, 7077, "
                      "7309, 10120)", self.statements)
        self.assertEqual(len([s for s in self.statements if "smart_scripts" in s]), 1)
        self.assertFalse([s for s in self.statements if s.startswith("INSERT INTO `creature`")])

    def test_the_warder_posts_are_the_headers(self):
        posts = re.findall(r"\{ (-?\d+\.\d+)f, (-?\d+\.\d+)f, (-?\d+\.\d+)f, 0\.f \}",
                           self.header[self.header.index("kWarderPosts"):])[:4]
        self.assertEqual(len(posts), 4)
        moved = re.findall(r"UPDATE `creature` SET `position_x` = (-?\d+\.?\d*), `position_y` = (-?\d+\.?\d*), "
                           r"`position_z` = (-?\d+\.?\d*), `orientation` = (-?\d+\.?\d*) WHERE `guid` = (\d+) AND "
                           r"`id` = 10120", " ".join(self.statements))
        self.assertEqual({int(m[4]) for m in moved}, {33504, 33535})
        by_guid = {int(m[4]): (float(m[0]), float(m[1]), float(m[3])) for m in moved}
        self.assertEqual(by_guid[33504][:2], (float(posts[3][0]), float(posts[3][1])))
        self.assertEqual(by_guid[33535][:2], (float(posts[2][0]), float(posts[2][1])))
        # each faces him (his spawn)
        spawn = re.search(r"kArchaedasSpawn\{ (-?\d+\.\d+)f, (-?\d+\.\d+)f", self.header)
        cx, cy = float(spawn.group(1)), float(spawn.group(2))
        for x, y, o in by_guid.values():
            facing = math.atan2(cy - y, cx - x) % (2 * math.pi)
            self.assertAlmostEqual(facing, o, delta=0.01)

    def test_the_texts(self):
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 2748 AND `GroupID` IN (4, 5, 6, 11);", self.sql)
        rows = re.findall(r"\(2748, (\d+), 0, '((?:[^'\\]|\\.)*)', (\d+),", self.sql)
        self.assertEqual([int(g) for g, _, _ in rows], [4, 5, 6, 11])
        types = {int(g): int(t) for g, _, t in rows}
        self.assertEqual({g for g, t in types.items() if t == 41}, {4, 5})       # boss emotes (rule 2)
        self.assertEqual({g for g, t in types.items() if t == 14}, {6, 11})      # yells
        for name, group in (("EMOTE_WAKE", 4), ("EMOTE_TREMOR", 5), ("YELL_HARD_MODE", 6), ("YELL_DEATH", 11)):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")
        # the stock lines and the hard mode's are never written here
        for group in (0, 1, 2, 3, 7, 8, 9, 10):
            self.assertNotRegex(self.sql, rf"\(2748, {group}, ")


if __name__ == "__main__":
    unittest.main()
