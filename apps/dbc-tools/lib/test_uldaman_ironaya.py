"""
Uldaman build WP-D3: Ironaya (7228) and the Makers' Lights, source/npcs/uldaman/ironaya.py against the C++
(modules/mod-dungeon-bosses src/Uldaman/IronayaLogic.h, MakersLightsLogic.h, boss_ironaya_rework.cpp, MakersLights.cpp)
and the core SQL rev rev_ironaya_uldaman.sql (handoff s3.5 row D3, rules 2, 4, 10, 16, 27, 33, 43, 45; s7 #9 A, #10 A,
#27 A; s3.10).

Checks: the spells sit in D3's slice and the C++ names the same ids; the player hits ignore the caster's modifiers and
are never reflected or redirected; the bars cannot be kicked; the Brand is the one Magic dispel, the rest cannot be
dispelled; the Infusions are the auras the registry reads (DUMMY, NO_IMMUNITIES, cannot be canceled); the looks are V's
picks and never a WRONG one; the Conduit and the rune stalker rows; the texts 1-7 (group 0 stock).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_ironaya.py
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
LOGIC = MDB / "IronayaLogic.h"
LIGHTS_LOGIC = MDB / "MakersLightsLogic.h"
SCRIPT = MDB / "boss_ironaya_rework.cpp"
LIGHTS = MDB / "MakersLights.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_ironaya_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "ironaya.py"


def _dt_constants() -> SimpleNamespace:
    """ironaya.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


ir = _dt_constants()

SLICE = range(214820, 214870)
# id: (the C++ name, the header that names it, the spell's name)
SPELLS = {
    214820: ("SPELL_INFUSION_HOLY", "lights", "Infusion of the Makers"),
    214821: ("SPELL_INFUSION_ARCANE", "lights", "Infusion of the Makers"),
    214822: ("SPELL_HAMMER_BAR", "ironaya", "Hammer of the Makers"),
    214823: ("SPELL_JUDGMENT", "ironaya", "Judgment"),
    214824: ("SPELL_JUDGMENT_BEAM", "ironaya", "Judgment"),
    214825: ("SPELL_SHIELD", "ironaya", "Shield of the Makers"),
    214826: ("SPELL_SANCTIFIED", "ironaya", "Sanctified"),
    214827: ("SPELL_JUDGED", "ironaya", "Judged"),
    214828: ("SPELL_JUDGMENT_HIT", "ironaya", "Judgment"),
    214829: ("SPELL_STONE_PULSE", "ironaya", "Judgment"),
    214830: ("SPELL_HAMMER_SHARE_HOLY", "lights", "Hammer of the Makers"),
    214831: ("SPELL_HAMMER_SHARE_ARCANE", "lights", "Hammer of the Makers"),
    214832: ("SPELL_HAMMER_OTHER_HOLY", "lights", "Hammer of the Makers"),
    214833: ("SPELL_HAMMER_OTHER_ARCANE", "lights", "Hammer of the Makers"),
    214834: ("SPELL_HAMMER_FALL_LOOK", "lights", "Hammer of the Makers"),
    214835: ("SPELL_HAMMER_BURST_LOOK", "lights", "Hammer of the Makers"),
    214836: ("SPELL_WRATH_OF_THE_MAKERS", "ironaya", "Wrath of the Makers"),
    214837: ("SPELL_EXPOSED", "ironaya", "Exposed"),
    214838: ("SPELL_MAKERS_BRAND", "ironaya", "Makers' Brand"),
    214839: ("SPELL_MAKERS_BRAND_TICK", "ironaya", "Makers' Brand"),
    214840: ("SPELL_WRATH_OF_LIGHT", "ironaya", "Wrath of Light"),
    214841: ("SPELL_WRATH_OF_LIGHT_HIT", "ironaya", "Wrath of Light"),
    214842: ("SPELL_ARCING_SMASH_HEROIC", "ironaya", "Arcing Smash"),
    214843: ("SPELL_CONDUIT_RISE", "ironaya", "Keeper's Conduit"),
}
SCRIPT_HITS = (214828, 214829, 214830, 214831, 214836, 214839, 214841)
RESOLVE_COPIES = (214832, 214833)
NOT_DISPELLABLE = (214820, 214821, 214825, 214826, 214827, 214837)
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_MOD_STUN, AURA_SCHOOL_ABSORB, AURA_MOD_DAMAGE_PERCENT_TAKEN = 4, 12, 69, 87
SCHOOL_HOLY, SCHOOL_ARCANE = 2, 64
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_REDIRECTION, NO_REFLECTION = 0x00000008, 0x00000080
NO_IMMUNITIES = 0x20000000
NO_AURA_CANCEL = 0x80000000
AURA_IS_DEBUFF = 0x04000000
CHANGE_MAP = 0x00080000
IRONAYA, CONDUIT, RUNE_STALKER = 7228, 301220, 301221
# V / s3.10: Consecration, Rune of Power, Shield of Runes, Hammer of Righteousness: never wired.
WRONG_VISUALS = {5600, 13069, 13128, 10942}


class IronayaTest(unittest.TestCase):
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
        cls.lights_logic = LIGHTS_LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.lights = LIGHTS.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// RB-17: the next due time")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d3_slice(self):
        self.assertEqual(sorted(self.spells), sorted(SPELLS))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsIronaya{ 214820, 214869 }", self.header)

    def test_the_cpp_names_the_same_ids_and_the_names_match(self):
        for spell_id, (name, where, label) in SPELLS.items():
            with self.subTest(spell=spell_id):
                text = self.lights_logic if where == "lights" else self.logic
                self.assertRegex(text, rf"\b{name}\s*=\s*{spell_id}\b")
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
                self.assertIn(spell["school"], (SCHOOL_HOLY, SCHOOL_ARCANE))
        for spell_id in RESOLVE_COPIES:
            with self.subTest(spell=spell_id):
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(self.spells[spell_id]["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        self.assertEqual(self.spells[214830]["school"], SCHOOL_HOLY)
        self.assertEqual(self.spells[214831]["school"], SCHOOL_ARCANE)
        self.assertEqual(self.spells[214832]["school"], SCHOOL_HOLY)
        self.assertEqual(self.spells[214833]["school"], SCHOOL_ARCANE)
        # the heroic Arcing Smash: the script's base point too, and no caster modifiers (rule 2)
        smash = self.spells[214842]
        self.assertEqual(smash["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertTrue(smash["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        # the C++ deals them by percent of the owner's reference row (RefFlatOn: the tank row on the tank)
        self.assertIn("DungeonKit::RefFlatOn(owner, target, pct)", self.script)
        self.assertIn("DungeonKit::RefFlatOn(_owner, p, outcome.pctEach)", self.lights)
        self.assertIn(".Damage(_spec.otherColorPct).TankDamage(_spec.otherColorPct)", self.lights)

    def test_no_bar_can_be_kicked(self):
        # s7 #9 A: Ironaya has no kickable cast; her bars and channel land.
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        for spell_id, cast_ms in ((214822, ir.HAMMER_CAST_MS), (214840, ir.WRATH_CAST_MS)):
            self.assertEqual(self.spells[spell_id]["cast_time_ms"], cast_ms, spell_id)
            self.assertEqual(int(self.spells[spell_id]["raw_overrides"]["PreventionType"]), 0, spell_id)
        self.assertEqual(self.spells[214823]["duration_ms"], ir.JUDGMENT_CHANNEL_MS)
        self.assertEqual(int(self.spells[214823]["raw_overrides"]["ChannelInterruptFlags"]), 0)
        self.assertNotIn("d.interrupts", self.script)

    def test_dispels_and_immunities(self):
        # s7 #10 A, rule 27: the Brand is the Magic dispel expected; the rest cannot be dispelled.
        self.assertEqual(self.spells[214838]["dispel"], 1)
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_MAKERS_BRAND), 2)", self.script)
        for spell_id in NOT_DISPELLABLE:
            with self.subTest(spell=spell_id):
                self.assertEqual(self.spells[spell_id]["dispel"], 0)
        for spell_id in (214820, 214821):
            spell = self.spells[spell_id]
            with self.subTest(spell=spell_id):
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
                self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
                self.assertTrue(spell["attributes"] & NO_AURA_CANCEL)
                self.assertFalse(spell["attributes"] & AURA_IS_DEBUFF)
                self.assertEqual(spell["raw_overrides"]["AuraInterruptFlags"], CHANGE_MAP)
                self.assertEqual(spell["duration_ms"], ir.INFUSION_MS)
        self.assertIn(f"kInfusionAuraMs = {ir.INFUSION_MS};", self.lights_logic)
        self.assertEqual(self.spells[214825]["effect1"]["apply_aura"], AURA_SCHOOL_ABSORB)
        self.assertEqual(self.spells[214827]["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(self.spells[214827]["duration_ms"], ir.STONE_MS)
        exposed = self.spells[214837]
        self.assertEqual(exposed["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(exposed["effect1"]["base_points"]), ir.EXPOSED_TAKEN_PCT)
        self.assertEqual(exposed["duration_ms"], ir.EXPOSED_MS)
        self.assertEqual(self.spells[214838]["duration_ms"], ir.BRAND_MS)

    def test_the_header_numbers_are_the_dts(self):
        self.assertEqual(self._tune("kHammerCastMs"), str(ir.HAMMER_CAST_MS))
        self.assertEqual(self._tune("kJudgmentChannelMs"), str(ir.JUDGMENT_CHANNEL_MS))
        self.assertEqual(self._tune("kStoneMs"), str(ir.STONE_MS))
        self.assertEqual(self._tune("kExposedMs"), str(ir.EXPOSED_MS))
        self.assertEqual(self._tune("kExposedTakenPct"), f"{ir.EXPOSED_TAKEN_PCT}.f")
        self.assertEqual(self._tune("kBrandMs"), str(ir.BRAND_MS))
        self.assertEqual(self._tune("kWrathCastMs"), str(ir.WRATH_CAST_MS))
        self.assertEqual(self._tune("kConduitScale"), f"{ir.CONDUIT_SCALE}f")
        self.assertIn("float constexpr kIronaya = 56.55f;", self.header)
        self.assertEqual(ir.HEALTH_MODIFIER, 56.55)
        self.assertIn(f"kKeepersConduit = {ir.CONDUIT_HEALTH};", self.header)

    def test_the_looks_are_the_approved_picks(self):
        for spell_id, visual in ((214820, visuals.IR_RING_HOLY), (214821, visuals.IR_RING_ARCANE),
                                 (214824, visuals.IR_CHANNEL_CHAIN), (214825, visuals.IR_SHIELD),
                                 (214827, visuals.IR_STONE), (214834, visuals.IR_HAMMER),
                                 (214835, visuals.IR_HAMMER_BURST), (214838, visuals.IR_BRAND_BURST),
                                 (214841, visuals.IR_WRATH), (214843, visuals.IR_CONDUIT_RISE_PILLAR)):
            self.assertEqual(self.spells[spell_id]["raw_overrides"]["SpellVisualID_1"], visual, spell_id)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        # the discs and the Conduit's display (MakersLightsLogic.h / IronayaLogic.h) are V's constants
        self.assertIn(f"DISPLAY_HOLY_DISC = {visuals.IR_DISC_HOLY};", self.lights_logic)
        self.assertIn(f"DISPLAY_ARCANE_DISC = {visuals.IR_DISC_ARCANE};", self.lights_logic)
        self.assertIn(f"DISPLAY_CONDUIT = {visuals.IR_CONDUIT};", self.logic)
        self.assertIn("kDiscYdPerScale = 4.8f;", self.lights_logic)
        # s7 #27 A: the C++ marker switch mirrors V's HOLY_MARKER_COLOR
        switch = re.search(r"kHolyMarker = Marker::(\w+);", self.lights_logic).group(1)
        self.assertEqual(switch.lower(), visuals.HOLY_MARKER_COLOR)

    def test_the_creatures(self):
        self.assertEqual(self.edits[IRONAYA]["ScriptName"], "boss_ironaya_rework")
        conduit = self.creatures[CONDUIT]
        self.assertEqual(conduit["ScriptName"], "npc_uldaman_keepers_conduit")
        self.assertEqual((conduit["minlevel"], conduit["maxlevel"]), (60, 60))
        self.assertEqual(conduit["faction"], 14)
        self.assertEqual(conduit["unit_flags"], 0)
        self.assertEqual(conduit["lootid"], 0)
        # the engine's rounding (CreatureData.h GenerateHealth: ceil of base x float(mod))
        self.assertEqual(math.ceil(ir.BASE_HEALTH_WARRIOR_60 * float(conduit["HealthModifier"])), ir.CONDUIT_HEALTH)
        self.assertEqual(self.models[CONDUIT]["CreatureDisplayID"], visuals.IR_CONDUIT)
        stalker = self.creatures[RUNE_STALKER]
        self.assertEqual(stalker["unit_flags"], 0x2 | 0x02000000)
        self.assertEqual(self.models[RUNE_STALKER]["CreatureDisplayID"], visuals.DISPLAY_INVISIBLE_STALKER)
        # both are registered (the Conduit's AI) or script-free (the stalker), and the header names the entries
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_uldaman_keepers_conduit", self.script)
        self.assertIn("NPC_KEEPERS_CONDUIT         = 301220", self.header)
        self.assertIn("NPC_RUNE_STALKER            = 301221", self.header)
        # rule 45: no target entry names the Conduit (the skull must outrank nothing); a conditional ignore does
        self.assertNotIn("d.targets", self.script)
        self.assertIn("IgnoreEntry(NPC_KEEPERS_CONDUIT", self.script)

    def test_the_texts(self):
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 7228 AND `GroupID` BETWEEN 1 AND 7;", self.sql)
        rows = re.findall(r"\(7228, (\d), 0, '((?:[^'\\]|\\.)*)', (\d+),", self.sql)
        self.assertEqual([int(g) for g, _, _ in rows], [1, 2, 3, 4, 5, 6, 7])
        types = {int(g): int(t) for g, _, t in rows}
        self.assertEqual({g for g, t in types.items() if t == 41}, {1, 2, 4, 5})     # boss emotes (rule 2)
        self.assertEqual({g for g, t in types.items() if t == 14}, {3, 6, 7})        # yells
        texts = {int(g): s for g, s, _ in rows}
        self.assertIn("|cFFFFD100Holy|r", texts[1])
        self.assertIn("|cFFB060FFArcane|r", texts[2])
        for name, group in (("EMOTE_HAMMER_HOLY", 1), ("EMOTE_HAMMER_ARCANE", 2), ("YELL_JUDGMENT", 3),
                            ("EMOTE_RESHUFFLE", 4), ("EMOTE_CONDUIT", 5), ("YELL_CONDUIT_KILLED", 6),
                            ("YELL_DEATH", 7)):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")
        self.assertNotIn("GroupID` = 0", self.sql)


if __name__ == "__main__":
    unittest.main()
