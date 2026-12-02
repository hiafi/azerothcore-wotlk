"""
Uldaman build WP-D7, Grimlok: source/npcs/uldaman/grimlok.py (his columns, the four totems 301240-301243, the basilisk
301244, the Totem Field stalker 301245 and the spells 214990-215011), data/sql/updates/pending_db_world/
rev_grimlok_uldaman.sql (his SmartAI, the basilisk's spawn and his texts), and the C++ they must agree with
(modules/mod-dungeon-bosses src/Uldaman/GrimlokLogic.h and boss_grimlok_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table is diffed against MechanicDrill.h (WP-G2
row 8, LESSONS A.3 #4); without it, that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_grimlok.py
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
LOGIC = MDB / "GrimlokLogic.h"
SCRIPT = MDB / "boss_grimlok_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_grimlok_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "grimlok.py"


def _dt_constants() -> SimpleNamespace:
    """grimlok.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


gk = _dt_constants()

FIRST = 214990
SLICE = range(214990, 215030)
NAMES = ("SPELL_PLANT_STONESKIN", "SPELL_PLANT_WINDFURY", "SPELL_PLANT_HEALING", "SPELL_PLANT_MAGMA",
         "SPELL_FIELD_STONESKIN", "SPELL_FIELD_WINDFURY", "SPELL_FIELD_HEALING", "SPELL_HEALING_SPRING",
         "SPELL_MAGMA_TICK", "SPELL_JADE_SPINES", "SPELL_CHAIN_BOLT", "SPELL_CHAIN_BOLT_HIT", "SPELL_EARTHEN_SPIKES",
         "SPELL_EARTHEN_SPIKES_HIT", "SPELL_SPIKES_ERUPT", "SPELL_BLOODLUST", "SPELL_MAGMA_LOB",
         "SPELL_MAGMA_LANDING", "SPELL_ARC_HIT", "SPELL_ARC_LOOK", "SPELL_MAGMA_LOOK", "SPELL_MAGMA_LOOK_SMALL")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
SCHOOL_PHYSICAL, SCHOOL_FIRE, SCHOOL_NATURE = 1, 4, 8
HITS = {"SPELL_MAGMA_TICK": SCHOOL_FIRE, "SPELL_CHAIN_BOLT_HIT": SCHOOL_NATURE,
        "SPELL_EARTHEN_SPIKES_HIT": SCHOOL_NATURE, "SPELL_MAGMA_LANDING": SCHOOL_FIRE, "SPELL_ARC_HIT": SCHOOL_NATURE}
PHYSICAL_BARS = ("SPELL_PLANT_STONESKIN", "SPELL_PLANT_WINDFURY", "SPELL_PLANT_HEALING", "SPELL_PLANT_MAGMA",
                 "SPELL_EARTHEN_SPIKES")
EFFECT_SCHOOL_DAMAGE, EFFECT_APPLY_AURA, EFFECT_HEAL = 2, 6, 10
AURA_DUMMY, AURA_MOD_SCALE, AURA_DONE, AURA_TAKEN, AURA_MELEE_HASTE, AURA_HASTE_ALL = 4, 61, 79, 87, 138, 193
GRIMLOK, BASILISK, STOCK_BASILISK, LOOK = 4854, 301244, 4863, 301245
TOTEMS = {301240: ("Stoneskin Totem", visuals.GK_TOTEM_STONESKIN),
          301241: ("Windfury Totem", visuals.GK_TOTEM_WINDFURY),
          301242: ("Healing Spring Totem", visuals.GK_TOTEM_HEALING), 301243: ("Magma Totem", visuals.GK_TOTEM_MAGMA)}
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
NO_REFLECTION = 0x80
NO_REDIRECTION = 0x8
# V / s3.10 "never wired" (Crystal Spikes' empty 10658 among them).
WRONG_VISUALS = {5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944, 12851, 861, 9248, 10942, 1506, 11147}
# creature_classlevelstats basehp0 (test_uldaman_npcs.BASE_HEALTH): warrior 40
BASE_WARRIOR_40 = 1524


class GrimlokTest(unittest.TestCase):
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

    def _spell(self, name: str) -> dict:
        return self.spells[IDS[name]]

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d7_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsGrimlok{ 214990, 215029 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_every_hit_is_a_resolve_copy_of_its_school(self):
        for name, school in HITS.items():
            spell_id = IDS[name]
            with self.subTest(spell=name):
                spell = self.spells[spell_id]
                self.assertEqual(spell["school"], school)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
        # rule 17: every hit the script or the registry lands carries the tank row
        self.assertEqual(self.script.count("spec.tankPct = "), 1)       # the chain strikes
        self.assertEqual(self.script.count(".TankDamage("), 4)          # Magma, the arcs, the spikes, the landing
        # SP approval check: Weakened only on the spikes and the heroic Magma landing
        self.assertEqual(self.script.count(".Weakened()"), 2)
        self.assertNotIn("spec.weakened = true", self.script)

    def test_the_kicks_follow_the_ruling(self):
        # s7 #9 A: Chain Bolt is his only Nature cast and his only kickable one; the plant and the spikes are Physical
        # bars nobody can interrupt; no bar is hasted (DefenseType 0) against its registry warning.
        chain = self._spell("SPELL_CHAIN_BOLT")
        self.assertEqual(chain["school"], SCHOOL_NATURE)
        self.assertEqual(chain["cast_time_ms"], gk.CHAIN_CAST_MS)
        self.assertEqual(int(chain["raw_overrides"]["InterruptFlags"]), 15)
        self.assertEqual(int(chain["raw_overrides"]["PreventionType"]), 1)
        self.assertEqual(int(chain["raw_overrides"]["DefenseType"]), 0)
        for name in PHYSICAL_BARS:
            spell = self._spell(name)
            with self.subTest(bar=name):
                self.assertEqual(spell["school"], SCHOOL_PHYSICAL)
                self.assertEqual(int(spell["raw_overrides"]["InterruptFlags"]), 0)
                self.assertEqual(int(spell["raw_overrides"]["PreventionType"]), 0)
                self.assertEqual(int(spell["raw_overrides"]["DefenseType"]), 0)
        self.assertEqual(self._spell("SPELL_EARTHEN_SPIKES")["cast_time_ms"], gk.SPIKES_CAST_MS)
        for name in PHYSICAL_BARS[:4]:
            self.assertEqual(self._spell(name)["cast_time_ms"], gk.PLANT_CAST_MS)
        # the only cast bar of the Nature school is Chain Bolt
        nature_bars = [s for s, e in self.spells.items() if e["cast_time_ms"] > 0 and e["school"] == SCHOOL_NATURE]
        self.assertEqual(nature_bars, [IDS["SPELL_CHAIN_BOLT"]])
        self.assertIn("d.interrupts.emplace_back(0u, uint32(SPELL_CHAIN_BOLT)", self.script)
        self.assertEqual(self.script.count("d.interrupts."), 1)
        self.assertEqual(self._tune("kChainCastMs"), str(gk.CHAIN_CAST_MS))
        self.assertEqual(self._tune("kSpikesCastMs"), str(gk.SPIKES_CAST_MS))
        self.assertEqual(self._tune("kPlantCastMs"), str(gk.PLANT_CAST_MS))

    def test_bloodlust_is_the_purge_reward(self):
        spell = self._spell("SPELL_BLOODLUST")
        effect = spell["effect1"]
        self.assertEqual(spell["dispel"], 1)
        self.assertEqual(spell["duration_ms"], gk.BLOODLUST_MS)
        self.assertEqual(effect["apply_aura"], AURA_MELEE_HASTE)
        self.assertEqual(effect["base_points"], gk.BLOODLUST_HASTE_PCT)
        self.assertEqual(spell["raw_overrides"]["SpellVisualID_1"], visuals.GK_BLOODLUST)
        self.assertIn("d.purges.emplace_back(uint32(NPC_GRIMLOK), uint32(SPELL_BLOODLUST)", self.script)
        self.assertIn("d.purges.emplace_back(uint32(NPC_GRIMLOKS_BASILISK), uint32(SPELL_BLOODLUST)", self.script)
        self.assertNotIn("d.dispels.", self.script)     # SP: dispel list none
        self.assertEqual(self._tune("kBloodlustMs"), str(gk.BLOODLUST_MS))
        self.assertEqual(self._tune("kBloodlustHastePct"), f"{gk.BLOODLUST_HASTE_PCT}.f")

    def test_jade_spines_stack_and_cannot_be_purged(self):
        spell = self._spell("SPELL_JADE_SPINES")
        self.assertEqual(spell["dispel"], 0)
        self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_DONE)
        self.assertEqual(spell["effect1"]["base_points"], gk.SPINE_DAMAGE_PCT)
        self.assertEqual(spell["effect2"]["apply_aura"], AURA_MOD_SCALE)
        self.assertEqual(spell["effect2"]["base_points"], gk.SPINE_SCALE_PCT)
        self.assertEqual(spell["raw_overrides"]["CumulativeAura"], gk.SPINE_STACK_LIMIT)
        self.assertEqual(spell["raw_overrides"]["SpellVisualID_1"], visuals.GK_SPINES)
        self.assertEqual(self._tune("kSpineMax"), f"5,{gk.SPINE_STACK_LIMIT}")
        self.assertEqual(self._tune("kSpineDamagePct"), f"{gk.SPINE_DAMAGE_PCT}.f")
        self.assertEqual(self._tune("kSpineScalePct"), f"{gk.SPINE_SCALE_PCT}.f")

    def test_the_fields(self):
        stoneskin = self._spell("SPELL_FIELD_STONESKIN")
        self.assertEqual(stoneskin["effect1"]["apply_aura"], AURA_TAKEN)
        self.assertEqual(stoneskin["effect1"]["base_points"], gk.STONESKIN_TAKEN_PCT)
        self.assertEqual(stoneskin["effect1"]["misc_value"], 127)
        windfury = self._spell("SPELL_FIELD_WINDFURY")
        self.assertEqual(windfury["effect1"]["apply_aura"], AURA_HASTE_ALL)
        self.assertEqual(windfury["effect1"]["base_points"], gk.WINDFURY_HASTE_PCT)
        self.assertEqual(self._spell("SPELL_FIELD_HEALING")["effect1"]["apply_aura"], AURA_DUMMY)
        for name in ("SPELL_FIELD_STONESKIN", "SPELL_FIELD_WINDFURY", "SPELL_FIELD_HEALING"):
            spell = self._spell(name)
            with self.subTest(field=name):
                self.assertEqual(spell["duration_ms"], gk.FIELD_AURA_MS)
                self.assertEqual(spell["dispel"], 0)
        self.assertEqual(self._spell("SPELL_HEALING_SPRING")["effect1"]["type"], EFFECT_HEAL)
        self.assertEqual(self._tune("kFieldAuraMs"), str(gk.FIELD_AURA_MS))
        self.assertEqual(self._tune("kStoneskinTakenPct"), f"{gk.STONESKIN_TAKEN_PCT}.f")
        self.assertEqual(self._tune("kWindfuryHastePct"), f"{gk.WINDFURY_HASTE_PCT}.f")
        # SP Build spec percents
        self.assertEqual(self._tune("kMagmaPct"), "8.f,12.f")
        self.assertEqual(self._tune("kChainPct"), "15.f,25.f")
        self.assertEqual(self._tune("kSpikesPct"), "30.f,45.f")
        self.assertEqual(self._tune("kMagmaLandingPct"), "45.f")
        self.assertEqual(self._tune("kArcPct"), "15.f")
        self.assertEqual(self._tune("kHealingPctPerSec"), "1.f")
        # BM-U F41: the Windfury Stack is the ranged damage dealers and the healer
        self.assertIn("rangedHeal.roles = BossMechanics::Role::Healer | BossMechanics::Role::Ranged;", self.script)
        self.assertIn("tankOnly.roles = BossMechanics::Role::Tank;", self.script)

    def test_the_cpp_display_literals_are_the_visuals(self):
        """R-2-S2B n2 (rule 4, RB-16): the C++ copies of the field rings' displays and scales are _visuals.py's."""
        for name, want in (("kEarthDiscDisplay", visuals.GK_RING_STONESKIN),
                           ("kWaterDiscDisplay", visuals.GK_RING_HEALING)):
            found = re.search(rf"{name} = (\d+);", self.script)
            self.assertIsNotNone(found, name)
            self.assertEqual(int(found[1]), want, name)
        self.assertEqual(visuals.GK_RING_STONESKIN, visuals.DISPLAY_EARTH_DISC)
        self.assertEqual(visuals.GK_RING_HEALING, visuals.SHIPPED_WATER_DISC_DISPLAY)
        # the water disc's own scale (_visuals.py names it on the display's line)
        source = (TOOL_ROOT / "source" / "npcs" / "uldaman" / "_visuals.py").read_text(encoding="utf-8")
        shipped = re.search(r"^SHIPPED_WATER_DISC_DISPLAY = \d+ .*scale ([\d.]+)\)", source, re.M)
        self.assertIsNotNone(shipped)
        scale = re.search(r"kWaterDiscScale = ([\d.]+)f;", self.script)
        self.assertIsNotNone(scale)
        self.assertEqual(float(scale[1]), float(shipped[1]))
        # the earth disc: disc_scale(8) = 8 / 4.8
        self.assertEqual(self._tune("kFieldDiscScale"), "kFieldYd/4.8f")
        self.assertEqual(visuals.DISC_QUAD_RADIUS, 4.8)

    def test_the_review_fixes_hold(self):
        """R-2-S2B: the basilisk follows his victim (M2), heroic stands at most four totems (m1, ruling 26), the
        ranged alone kill a heroic Magma totem (m3), a bare target lifts nothing (m5), and the drag window after a
        plant (HANDOFF s10 decision 3 B: 2 s)."""
        self.assertIn("me->GetThreatMgr().FixateTarget(target);", self.script)
        self.assertEqual(self._tune("kHeroicTotemCap"), "4")
        self.assertIn("TotemsOverCap(_totems.size(), _heroic)", self.script)
        self.assertIn("d.targets.emplace_back(uint32(NPC_MAGMA_TOTEM), int8(1), BossMechanics::Who::Ranged);",
                      self.script)
        self.assertEqual(self._tune("kHumanCallTargetMs"), "3000")
        self.assertNotIn("if (p->GetTarget() == guid)\n                return true;", self.script)
        self.assertEqual(self._tune("kPlantDragMs"), "2000")
        self.assertIn("InDragWindow(_now, _plantEndedAt)", self.script)
        self.assertNotIn("ruling 36: no", self.logic)

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_SPIKES_ERUPT", visuals.GK_SPIKE_ERUPT), ("SPELL_CHAIN_BOLT", visuals.GK_CHAIN),
                             ("SPELL_MAGMA_LOB", visuals.GK_TOTEM_LANDING), ("SPELL_ARC_LOOK", visuals.GK_ARC),
                             ("SPELL_MAGMA_LOOK", visuals.GK_RING_MAGMA),
                             ("SPELL_MAGMA_LOOK_SMALL", visuals.GK_TOTEM_LANDING_RING),
                             ("SPELL_JADE_SPINES", visuals.GK_SPINES), ("SPELL_BLOODLUST", visuals.GK_BLOODLUST)):
            self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        self.assertEqual(self._spell("SPELL_MAGMA_LOB")["raw_overrides"]["Speed"], gk.LOB_MISSILE_SPEED)
        self.assertEqual(self._tune("kLobMissileSpeed"), f"{gk.LOB_MISSILE_SPEED:g}.f")
        # the field rings (rule 4: V's ids, one SetDisplayId call)
        self.assertEqual(visuals.GK_RING_STONESKIN, visuals.DISPLAY_EARTH_DISC)
        self.assertIn(f"uint32 constexpr kEarthDiscDisplay = {visuals.GK_RING_STONESKIN};", self.script)
        self.assertIn(f"uint32 constexpr kWaterDiscDisplay = {visuals.GK_RING_HEALING};", self.script)
        self.assertTrue(math.isclose(8.0 / 4.8, visuals.disc_scale(8.0)))
        self.assertIn("float constexpr kFieldDiscScale = kFieldYd / 4.8f;", self.logic)
        self.assertEqual(visuals.DISC_QUAD_RADIUS, 4.8)
        self.assertIn("look->SetDisplayId(kEarthDiscDisplay, Tune::kFieldDiscScale);", self.script)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_his_row(self):
        row = self.edits[GRIMLOK]
        self.assertEqual(row["ScriptName"], "boss_grimlok_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(float(row["HealthModifier"]), gk.HEALTH_MODIFIER)
        self.assertNotIn("DamageModifier", row)     # stock 2.4 on normal (s3.6)
        self.assertIn(f"float constexpr kGrimlok = {gk.HEALTH_MODIFIER}f;", self.header)
        self.assertIn("bool constexpr kBound = true;", self.script)
        for name in ("boss_grimlok_rework", "npc_uldaman_grimloks_basilisk", "npc_uldaman_grimlok_totem"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({name},", self.script)

    def test_the_totems(self):
        health = math.ceil(BASE_WARRIOR_40 * gk.TOTEM_HEALTH_MODIFIER)
        self.assertEqual(health, 2000)
        self.assertEqual(self._tune("kTotemHealthNormal"), str(health))
        for entry, (name, display) in TOTEMS.items():
            row = self.creatures[entry]
            with self.subTest(entry=entry):
                self.assertEqual(row["name"], name)
                self.assertEqual(row["ScriptName"], "npc_uldaman_grimlok_totem")
                self.assertEqual(int(row["faction"]), common.FACTION_TROGG)
                self.assertEqual(int(row["unit_flags"]), 0)         # attackable (SP Build spec)
                self.assertEqual(float(row["DamageModifier"]), 0.0)
                self.assertEqual(int(row["lootid"]), 0)
                self.assertEqual(int(row["difficulty_entry_1"]), common.heroic_entry(entry))
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)
                self.assertIn(display, visuals.MINTED_CREATURE_DISPLAYS)   # s7 #28 A: the hittable clones
                self.assertRegex(self.header, rf"NPC_\w+_TOTEM\s+= {entry},")

    def test_the_basilisk(self):
        row = self.creatures[BASILISK]
        self.assertEqual(row["ScriptName"], "npc_uldaman_grimloks_basilisk")
        self.assertEqual(row.get("AIName", ""), "")
        self.assertEqual(float(row["HealthModifier"]), gk.BASILISK_HEALTH_MODIFIER)
        self.assertIn(f"float constexpr kGrimloksBasilisk = {gk.BASILISK_HEALTH_MODIFIER}f;", self.header)
        self.assertEqual(float(row["DamageModifier"]), gk.BASILISK_DAMAGE_MODIFIER)
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"]), int(row["rank"]), int(row["unit_class"])),
                         (37, 37, 1, 1))
        self.assertEqual(int(row["CreatureImmunitiesId"]), common.IMMUNITY_BOSS_STUN)
        self.assertEqual(int(row["lootid"]), 0)     # s7 #29 A: his basilisk carries nothing
        self.assertEqual((int(row["mingold"]), int(row["maxgold"])), (0, 0))
        self.assertEqual(int(row["faction"]), common.FACTION_TROGG)
        self.assertEqual(int(row["difficulty_entry_1"]), common.heroic_entry(BASILISK))
        self.assertEqual(int(self.models[BASILISK]["CreatureDisplayID"]), gk.BASILISK_DISPLAY)
        self.assertIn(f"NPC_GRIMLOKS_BASILISK       = {BASILISK},", self.header)
        # rule 40: the trash basilisks' entry is never edited
        self.assertNotIn(STOCK_BASILISK, self.edits)
        self.assertNotIn(STOCK_BASILISK, self.creatures)
        self.assertIn("kBasiliskSpawnId = 27529;", self.logic)

    def test_the_look_stalker(self):
        helper = self.creatures[LOOK]
        self.assertEqual(helper.get("ScriptName", ""), "")
        self.assertEqual(int(helper["unit_flags"]), 0x2 | 0x02000000)    # never a target
        self.assertEqual(int(helper.get("difficulty_entry_1", 0)), 0)   # helpers: no heroic copy (H)
        self.assertEqual(int(self.models[LOOK]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertIn(f"NPC_TOTEM_FIELD_LOOK        = {LOOK},", self.header)  # INT moved it to the enum
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"creature": [LOOK, BASILISK, *TOTEMS]}), [])

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        statements = skeleton._statements(SQL)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 4854", statements)
        self.assertNotIn("4863", " ".join(s for s in statements if "smart_scripts" in s))
        self.assertIn("UPDATE `creature` SET `id` = 301244, `spawnMask` = 3 WHERE `guid` = 27529 AND `id` IN (4863, "
                      "301244)", statements)
        # lines 0 and 1 are stock and stay: only groups 2-9 are replaced
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 4854 AND `GroupID` BETWEEN 2 AND 9",
                      statements)
        rows = re.findall(r"\(4854, (\d), 0, '((?:[^']|'')*)', (\d+),", self.sql)
        kinds = {int(group): int(kind) for group, _text, kind in rows}
        texts = dict(re.findall(r"\b(SAY_\w+|EMOTE_\w+)\s*=\s*(\d+),", self.logic))
        self.assertEqual(set(kinds), {int(texts[n]) for n in texts} - {0, 1})
        for name, group in texts.items():
            if int(group) in (0, 1):
                continue
            with self.subTest(text=name):
                self.assertEqual(kinds[int(group)], 41 if name.startswith("EMOTE_") else 14)
        self.assertIn("$n", dict((int(g), t) for g, t, _k in rows)[8])

    # --- the drill (LESSONS A.3 #4) -----------------------------------------------------------------------------------

    def test_the_drill_tags_match_the_bm_drill(self):
        bm = os.environ.get("BM_SRC")
        drill = Path(bm) / "MechanicDrill.h" if bm else None
        if not drill or not drill.exists():
            self.skipTest("BM_SRC not set")
        text = drill.read_text(encoding="utf-8")
        table = re.findall(r"\{ (TAG_\w+), \"(kUlTag\w+)\" \}", self.logic)
        tags = dict(re.findall(r"\b(TAG_\w+)\s*=\s*(\d+),", self.logic))
        self.assertEqual(len(table), 10)
        for tag, name in table:
            with self.subTest(tag=tag):
                found = re.search(rf"constexpr std::uint32_t {name} = (\d+);", text)
                self.assertIsNotNone(found, name)
                self.assertEqual(int(found.group(1)), int(tags[tag]))


if __name__ == "__main__":
    unittest.main()
