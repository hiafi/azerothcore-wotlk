"""
Uldaman build WP-D8: the Stone Keepers (4857 x4) and the trial controller (301250), source/npcs/uldaman/stone_keepers.py
against the C++ (modules/mod-dungeon-bosses src/Uldaman/StoneKeepersLogic.h, boss_stone_keepers_rework.cpp) and the
core SQL rev rev_stone_keepers_uldaman.sql (handoff s3.5 row D8, rules 2, 4, 9, 10, 16, 17, 25, 27, 33, 41; s7 #9 A,
#10 A, #17 A, #29 A; s3.6, s3.10).

Checks: the spells sit in D8's slice and the C++ names the same ids; the player hits ignore the caster's modifiers and
are never reflected or redirected; the bars cannot be kicked; nothing is dispellable; the sleepers' stone is a copy of
Stoned 10255 the stun-immune set lets through (mechanic 0) bound to the stock AuraScript; the shell, the cores and the
looks; the Keepers' binding and the two helpers; the rev's SmartAI drop, texts and the chest's gameobject rows. The
stone is the shared slice's 214721 (instance.py; F-2e moved it from 215031 so Archaedas wears the same copy).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_keepers.py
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
LOGIC = MDB / "StoneKeepersLogic.h"
SCRIPT = MDB / "boss_stone_keepers_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_stone_keepers_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "stone_keepers.py"


def _dt_constants() -> SimpleNamespace:
    """stone_keepers.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


sk = _dt_constants()

SLICE = range(215030, 215070)
# id: (the C++ name, the spell's name)
SPELLS = {
    215030: ("SPELL_TRIAL_CREDIT", "Trial of the Keepers"),
    215032: ("SPELL_TRAMPLE_BAR", "Trample"),
    215033: ("SPELL_TRAMPLE_HIT", "Trample"),
    215034: ("SPELL_TRAMPLE_LOOK", "Trample"),
    215035: ("SPELL_FAULT_LINE_BAR", "Fault Line"),
    215036: ("SPELL_FAULT_LINE_HIT", "Fault Line"),
    215037: ("SPELL_FAULT_LINE_LOOK", "Fault Line"),
    215038: ("SPELL_BOULDER_THROW", "Boulder"),
    215039: ("SPELL_BOULDER_SHARE", "Boulder"),
    215040: ("SPELL_GRANITE_SHELL", "Granite Shell"),
    215041: ("SPELL_SHELL_BURST", "Granite Shell"),
    215042: ("SPELL_CORE_BURST_HIT", "Core Burst"),
    215043: ("SPELL_CORE_BURST_LOOK", "Core Burst"),
    215044: ("SPELL_CORE_FLIGHT", "Inheritance"),
    215045: ("SPELL_INHERITED_CORE", "Inherited Core"),
    215046: ("SPELL_INHERITED_CORE_HEROIC", "Inherited Core"),
}
STONED_COPY = 214721                # UldamanRework.h SPELL_STONED_COPY (the shared slice, instance.py)
SCRIPT_HITS = (215039, 215041)
RESOLVE_COPIES = {215033: 8, 215036: 8, 215042: 4}     # id: school mask (Nature, Nature, Fire)
LOOKS = {215034: visuals.SK_TRAMPLE, 215037: visuals.SK_FAULT, 215038: visuals.SK_BOULDER,
         215043: visuals.SK_CORE_BURST, 215044: visuals.SK_CORE_FLIGHT}
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_SCHOOL_ABSORB, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 69, 79
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_REDIRECTION, NO_REFLECTION = 0x00000008, 0x00000080
NO_IMMUNITIES = 0x20000000
CHANGE_MAP = 0x00080000
TARGET_DEST_DEST = 87
KEEPER, CONTROLLER, PEDESTAL = 4857, 301250, 301251
KEEPER_GUIDS = (27554, 27555, 27794, 28368)
# V / s3.10: a 0.5 yd rock, a bladestorm whirl, a 1.1 yd crescent: never wired as the primary look.
WRONG_VISUALS = {1506, 11147}


class StoneKeepersTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = skeleton._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE or int(e["spell_id"]) == STONED_COPY}
        cls.stone = next((e for e in reg.spells if int(e["id"]) == STONED_COPY), None)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// A power's first cast")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells -------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d8_slice(self):
        self.assertEqual(sorted(self.spells), sorted(SPELLS))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsStoneKeepers{ 215030, 215069 }", self.header)
        self.assertIn("SPELL_KEEPERS_CREDIT = 215030", self.header)

    def test_the_cpp_names_the_same_ids_and_the_names_match(self):
        for spell_id, (name, label) in SPELLS.items():
            with self.subTest(spell=spell_id):
                self.assertRegex(self.logic, rf"\b{name}\s*=\s*{spell_id}\b")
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
                self.assertEqual(spell["school"], 8, "Nature: armor never halves a percent hit")
        for spell_id, school in RESOLVE_COPIES.items():
            with self.subTest(spell=spell_id):
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(self.spells[spell_id]["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertEqual(self.spells[spell_id]["school"], school)
        # the C++ deals them by percent of the owner's reference row (RefFlatOn: the tank row on the tank, rule 17)
        self.assertIn("DungeonKit::RefFlatOn(owner, target, pct)", self.script)
        self.assertEqual(self.script.count(".Damage(pct).TankDamage(pct)"), 3)
        for name in ("SPELL_TRAMPLE_HIT", "SPELL_FAULT_LINE_HIT", "SPELL_CORE_BURST_HIT"):
            self.assertIn(f".Spell({name})", self.script)
        for name in ("SPELL_BOULDER_SHARE", "SPELL_SHELL_BURST"):
            self.assertIn(f"Hit(me, p, {name},", self.script)

    def test_no_bar_can_be_kicked(self):
        # s7 #9 A: the Keepers have no kickable cast; their bars land.
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        for spell_id, cast_ms in ((215032, sk.TRAMPLE_CAST_MS), (215035, sk.FAULT_CAST_MS)):
            self.assertEqual(self.spells[spell_id]["cast_time_ms"], cast_ms, spell_id)
            self.assertEqual(int(self.spells[spell_id]["raw_overrides"]["PreventionType"]), 0, spell_id)
        self.assertEqual(self._tune("kTrampleCastMs"), str(sk.TRAMPLE_CAST_MS))
        self.assertEqual(self._tune("kFaultCastMs"), str(sk.FAULT_CAST_MS))
        self.assertNotIn("d.interrupts", self.script)

    def test_nothing_is_dispelled(self):
        # s7 #10 A, rule 27: Granite Shell is an absorb to break, Inherited Core cannot be purged.
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(spell.get("dispel", 0) or 0, 0)
        self.assertNotIn("d.dispels", self.script)
        self.assertNotIn("d.purges", self.script)

    def test_the_sleepers_stone(self):
        # RB-5: Stoned 10255's EffectMechanic is FREEZE (13), held by the stun-immune set 1972: the copy has none. It
        # is the shared slice's (F-2e), declared once in instance.py, the C++ name SPELL_DORMANT the header's copy.
        self.assertNotIn(215031, self.spells)
        self.assertIsNotNone(self.stone)
        stone = self.stone
        self.assertEqual(stone["name"], "Stoned")
        first, last = skeleton.SLICES["instance.py"]
        self.assertTrue(first <= STONED_COPY <= last)
        self.assertIn(f"SPELL_STONED_COPY = {STONED_COPY};", self.header)
        self.assertIn("SPELL_DORMANT = UldamanRework::SPELL_STONED_COPY;", self.logic)
        self.assertEqual(stone["effect1"]["type"], EFFECT_APPLY_AURA)
        self.assertEqual(stone["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(int(stone["effect1"].get("mechanic", 0) or 0), 0)
        self.assertEqual(stone.get("mechanic", 0) or 0, 0)
        self.assertTrue(stone["attributes"] & NO_IMMUNITIES)
        self.assertEqual(stone["duration_ms"], -1)
        self.assertEqual(stone["raw_overrides"]["SpellVisualID_1"], visuals.SK_DORMANT)
        self.assertEqual(stone["raw_overrides"]["AuraInterruptFlags"], CHANGE_MAP)
        # rule 41: the stock AuraScript (passive and immune to all) is bound to the copy, and 10255 is never cast
        self.assertIn((STONED_COPY, "spell_uldaman_stoned_aura"), self.scripts)
        self.assertIn("SPELL_STONED_STOCK = 10255", self.logic)
        self.assertNotRegex(self.script, r"CastSpell\([^;]*SPELL_STONED_STOCK")
        stock = (REPO_ROOT / "src" / "server" / "scripts" / "EasternKingdoms" / "Uldaman" / "instance_uldaman.cpp")
        self.assertIn("RegisterSpellScript(spell_uldaman_stoned_aura)", stock.read_text(encoding="utf-8"))
        self.assertIn("EFFECT_0, SPELL_AURA_DUMMY", stock.read_text(encoding="utf-8"))

    def test_the_shell_and_the_cores(self):
        shell = self.spells[215040]
        self.assertEqual(shell["effect1"]["apply_aura"], AURA_SCHOOL_ABSORB)
        self.assertEqual(int(shell["effect1"]["misc_value"]), 127)
        self.assertGreater(shell["duration_ms"], sk.SHELL_HOLD_MS)
        self.assertEqual(self._tune("kShellHoldMs"), str(sk.SHELL_HOLD_MS))
        self.assertEqual(shell["raw_overrides"]["SpellVisualID_1"], visuals.SK_SHELL)
        self.assertIn("NH<std::uint32_t> constexpr kGraniteShell{ 6000, 25000 };", self.header)
        self.assertIn("Health::kGraniteShell(_heroic)", self.script)
        normal, heroic = self.spells[215045], self.spells[215046]
        self.assertEqual(normal["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(heroic["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(heroic["effect1"]["base_points"]), sk.CORE_PCT_PER_STACK)
        self.assertEqual(self._tune("kCorePctPerStack"), f"{sk.CORE_PCT_PER_STACK}.f")
        for core in (normal, heroic):
            self.assertEqual(int(core["raw_overrides"]["CumulativeAura"]), sk.MAX_CORES)
            self.assertEqual(core["duration_ms"], -1)
            self.assertTrue(core["attributes"] & NO_IMMUNITIES)

    def test_the_looks(self):
        for spell_id, visual in LOOKS.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(self.spells[spell_id]["raw_overrides"]["SpellVisualID_1"], visual)
                self.assertNotIn(visual, WRONG_VISUALS)
        self.assertEqual(visuals.SK_BOULDER, 90809)
        self.assertEqual(visuals.SK_CORE_FLIGHT, 90811)
        for spell_id, speed, name in ((215038, sk.BOULDER_SPEED, "kBoulderMissileYdPerSec"),
                                      (215044, sk.CORE_SPEED, "kCoreMissileYdPerSec")):
            with self.subTest(spell=spell_id):
                self.assertEqual(self.spells[spell_id]["effect1"]["implicit_target_a"], TARGET_DEST_DEST)
                self.assertEqual(float(self.spells[spell_id]["raw_overrides"]["Speed"]), speed)
                self.assertEqual(self._tune(name), f"{speed:.0f}.f")

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_keepers_are_bound(self):
        row = self.edits[KEEPER]
        self.assertEqual(row["ScriptName"], "boss_stone_keeper_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(row["CreatureImmunitiesId"], skeleton.IMMUNITY_BOSS_STUN)
        self.assertEqual(int(row["flags_extra"]), skeleton.BOSS_FLAGS_EXTRA)
        self.assertNotIn("DamageModifier", row)
        self.assertNotIn("lootid", row, "s7 #29 A: the stones and trash rows stay on the bodies")
        self.assertEqual(float(row["HealthModifier"]), sk.HEALTH_MODIFIER)
        self.assertEqual(math.ceil(skeleton.BASE_HEALTH[(1, 40)] * float(row["HealthModifier"])), 30008)
        self.assertIn("kStoneKeeper{ 30008, 125000 }", self.header)
        self.assertIn("float constexpr kStoneKeeper = 19.69f;", self.header)
        # flipped with the binding (STAGE-F-1a m-4)
        self.assertIn("bool constexpr kBound = true;", self.script)
        for name in ("boss_stone_keeper_rework", "npc_uldaman_trial_controller", "npc_uldaman_keeper_pedestal"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({name}, UldamanRework::kInstanceScriptName)", self.script)

    def test_the_helpers(self):
        for entry, script in ((CONTROLLER, "npc_uldaman_trial_controller"),
                              (PEDESTAL, "npc_uldaman_keeper_pedestal")):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(int(row["unit_flags"]) & 0x02000002, 0x02000002, "not selectable, not attackable")
                self.assertEqual(int(row["minlevel"]), 40)
                self.assertEqual(int(row["maxlevel"]), 40)
                self.assertFalse(int(row.get("lootid", 0) or 0))
                self.assertFalse(int(row.get("difficulty_entry_1", 0) or 0), "a helper gets no heroic template")
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertIn("NPC_TRIAL_CONTROLLER        = 301250", self.header)
        self.assertIn(f"NPC_KEEPER_PEDESTAL         = {PEDESTAL},", self.header)  # INT moved it to the enum
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"creature": [CONTROLLER, PEDESTAL]}), [])

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        statements = skeleton._statements(SQL)
        guids = ", ".join(f"-{g}" for g in KEEPER_GUIDS)
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN ({guids})",
                      statements)
        smart = [s for s in statements if "smart_scripts" in s]
        self.assertEqual(len(smart), 1)
        # texts 0-5, boss emotes (rule 2), the targets as $n
        texts = re.findall(r"\(4857, (\d), 0, '((?:[^'\\]|\\.)*)', (\d+),", self.sql)
        self.assertEqual([int(t[0]) for t in texts], [0, 1, 2, 3, 4, 5])
        self.assertTrue(all(int(t[2]) == 41 for t in texts))
        self.assertIn("$n", texts[2][1])
        self.assertIn("$n", texts[3][1])
        for name, group in (("EMOTE_TRIAL_BEGINS", 0), ("EMOTE_CORE", 1), ("EMOTE_FAULT_LINE", 2),
                            ("EMOTE_BOULDER", 3), ("EMOTE_SHELL", 4), ("EMOTE_LAST_KEEPER", 5)):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")
        # the chest (s7 #29 A): CHEST, no key, its own loot id, both difficulties; no spawn (the instance places it)
        for entry in (301400, 301401):
            self.assertRegex(self.sql, rf"\({entry}, 3, {visuals.GODI_CHEST_ANCIENT}, 'Coffer of the Keepers', '', "
                                       rf"'', '', 1, 57, {entry}, 0, 1,")
            self.assertIn(f"({entry}, 0, 0, 0, 0, 0, 0, 0, 0)", self.sql)
        self.assertFalse([s for s in statements if "INSERT INTO `gameobject` " in s or "INSERT INTO `creature` " in s])

    def test_tags_in_the_block(self):
        tags = [int(v) for v in re.findall(r"TAG_\w+\s*=\s*(\d+),", self.logic)]
        self.assertEqual(len(tags), 8)
        self.assertTrue(all(100 <= t <= 109 for t in tags))


if __name__ == "__main__":
    unittest.main()
