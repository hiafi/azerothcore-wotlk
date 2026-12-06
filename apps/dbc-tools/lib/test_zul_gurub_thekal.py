"""
Zul'Gurub build WP-D4, High Priest Thekal: source/npcs/zul_gurub/thekal.py (the spells 215700-215739, the creatures
301435-301439, the zealots' columns) and the D4 rev (the texts) against the C++ they must agree with
(modules/mod-dungeon-bosses src/ZulGurub/ThekalLogic.h and boss_thekal_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_thekal.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_zul_gurub_kit as kit  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "ThekalLogic.h"
SCRIPT = MDB / "boss_thekal_rework.cpp"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "zul_gurub" / "thekal.py"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_1796342918839805060.sql"

SLICE = range(215700, 215770)
D4_SPELLS = range(215700, 215740)
CREATURES = range(301435, 301440)
ZEALOTS = {11347: "npc_zealot_lorkhan_rework", 11348: "npc_zealot_zath_rework"}
SPIRITS = (301435, 301436, 301437)
HELPERS = (301438, 301439)

EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL, EFFECT_APPLY_AURA, EFFECT_KNOCK_BACK = 2, 10, 6, 98
AURA_PERIODIC_DAMAGE, AURA_SCHOOL_ABSORB = 3, 69
IGNORE_CASTER_MODIFIERS = 0x20000000
REFFLAT = "spell_dungeon_refflat_damage"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"
RESOLVE = "spell_boss_mechanics_resolve"
CU_IGNORE_ARMOR = 0x00008000
PHYSICAL_PERCENTS = (215705, 215707, 215716, 215726, 215727, 215730, 215732, 215733, 215735)


def _header_enum(prefix: str) -> dict[str, int]:
    return {name: int(value) for name, value in
            re.findall(rf"\b({prefix}\w+)\s*=\s*(\d+),", LOGIC.read_text(encoding="utf-8"))}


def _dt_constants() -> dict[str, object]:
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return values


class ThekalDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = kit._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.scripts = {(int(r["spell_id"]), r["ScriptName"]) for r in cls.reg.spell_script_names}
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.templates = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.dt = _dt_constants()
        cls.header_spells = _header_enum("SPELL_")
        cls.header_npcs = _header_enum("NPC_")
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spell_ids_agree_with_the_header(self):
        d4 = {k: v for k, v in self.header_spells.items() if v in D4_SPELLS}
        self.assertEqual(len(d4), len(D4_SPELLS), "every id 215700-215739 named once in ThekalLogic.h")
        for name, value in d4.items():
            with self.subTest(name=name):
                self.assertEqual(self.dt.get(name), value, "thekal.py names the same id")
                self.assertIn(value, self.spells, "declared")

    def test_nothing_outside_the_slice(self):
        for spell_id in self.spells:
            if spell_id in SLICE:
                self.assertIn(spell_id, D4_SPELLS, "215740-215769 stay spare")

    def test_percent_spells_are_bound(self):
        refflat = [215712, 215713, 215714, 215716, 215726, 215732]
        for spell_id in refflat:
            with self.subTest(spell=spell_id):
                row = self.spells[spell_id]
                self.assertIn((spell_id, REFFLAT), self.scripts)
                self.assertEqual(int(row["effect1"]["type"]), EFFECT_SCHOOL_DAMAGE)
                self.assertTrue(int(row["raw_overrides"]["AttributesEx3"]) & IGNORE_CASTER_MODIFIERS)
        for spell_id in (215707, 215733):
            with self.subTest(spell=spell_id):
                row = self.spells[spell_id]
                self.assertIn((spell_id, REFFLAT_PERIODIC), self.scripts)
                self.assertEqual(int(row["effect1"]["apply_aura"]), AURA_PERIODIC_DAMAGE)
                self.assertEqual(int(row["raw_overrides"]["CumulativeAura"]), 99)
        for spell_id in (215705, 215720, 215727, 215730, 215735):
            with self.subTest(spell=spell_id):
                self.assertIn((spell_id, RESOLVE), self.scripts)

    def test_physical_percents_ignore_armor(self):
        # R-PRI-B M1: the percent is exact on cloth and plate (D5-D7's SPELL_ATTR0_CU_IGNORE_ARMOR convention).
        custom = {int(r["spell_id"]): int(r["attributes"]) for r in self.reg.custom_attrs}
        for spell_id in PHYSICAL_PERCENTS:
            with self.subTest(spell=spell_id):
                self.assertTrue(custom.get(spell_id, 0) & CU_IGNORE_ARMOR)

    def test_numbers(self):
        # The Roar: 15% normal, 20% heroic (EffectMiscValueB).
        roar = self.spells[215732]
        self.assertEqual(int(roar["effect1"]["base_points"]) + 1, 1500)
        self.assertEqual(int(roar["raw_overrides"]["EffectMiscValueB_1"]), 2000)
        # Smite 25%, a 2 s cast, interruptible; Great Heal 4 s, interruptible; the Prayer 8 s, interruptible.
        self.assertEqual(int(self.spells[215713]["effect1"]["base_points"]) + 1, 2500)
        for spell_id, cast in ((215713, 2000), (215715, 4000), (215708, 8000)):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["cast_time_ms"]), cast)
                self.assertEqual(int(self.spells[spell_id]["raw_overrides"]["InterruptFlags"]), 15)
        # The must-land bars.
        for spell_id in (215722, 215729):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["raw_overrides"]["InterruptFlags"]), 0)
        # The shields absorb every school; the heals and shields take the script's amount.
        for spell_id in (215710, 215711):
            self.assertEqual(int(self.spells[spell_id]["effect1"]["apply_aura"]), AURA_SCHOOL_ABSORB)
            self.assertEqual(int(self.spells[spell_id]["effect1"]["misc_value"]), 127)
        for spell_id in (215709, 215715):
            self.assertEqual(int(self.spells[spell_id]["effect1"]["type"]), EFFECT_HEAL)
        # The 20 yd knockback: speedZ 7, speedXY 27.5.
        kb = self.spells[215731]["effect1"]
        self.assertEqual(int(kb["type"]), EFFECT_KNOCK_BACK)
        self.assertEqual(int(kb["base_points"]) + 1, 70)
        self.assertEqual(int(kb["misc_value"]), 275)
        # The Blessing is Magic (a purge takes the haste), 8 s.
        self.assertEqual(int(self.spells[215702]["dispel"]), 1)
        self.assertEqual(int(self.spells[215702]["duration_ms"]), 8000)
        # Silence is Magic, 6 s (the dispel list); Gouge and Blind 2 s (ruling 15).
        self.assertEqual(int(self.spells[215717]["dispel"]), 1)
        for spell_id in (215718, 215719, 215728):
            self.assertEqual(int(self.spells[spell_id]["duration_ms"]), 2000)

    def test_the_header_numbers_match(self):
        logic = LOGIC.read_text(encoding="utf-8")
        for name, py in (("kSmitePct", "SMITE_HUNDREDTHS"), ("kPouncePct", "POUNCE_HUNDREDTHS"),
                         ("kRoarPct", "ROAR_HUNDREDTHS"), ("kRoarPctHeroic", "ROAR_HEROIC_HUNDREDTHS"),
                         ("kDischargePct", "DISCHARGE_HUNDREDTHS"), ("kCleaveTankPct", "CLEAVE_TANK_HUNDREDTHS"),
                         ("kRendPct", "REND_HUNDREDTHS")):
            with self.subTest(name=name):
                found = re.findall(rf"float constexpr {name} = ([\d.]+)f;", logic)
                self.assertEqual(len(found), 1)
                self.assertEqual(round(float(found[0]) * 100), self.dt[py])
        for name, py in (("kBlessingMs", "BLESSING_MS"), ("kPrayerCastMs", "PRAYER_CAST_MS"),
                         ("kPunchCastMs", "PUNCH_CAST_MS"), ("kShadowstrikeWarnMs", "SHADOWSTRIKE_CAST_MS")):
            with self.subTest(name=name):
                found = re.findall(rf"std::uint32_t constexpr {name} = (\d+);", logic)
                self.assertEqual(len(found), 1)
                self.assertEqual(int(found[0]), self.dt[py])

    def test_creatures(self):
        for name, entry in self.header_npcs.items():
            if entry in CREATURES:
                with self.subTest(name=name):
                    self.assertIn(entry, self.templates)
        registered = set(re.findall(r"RegisterDungeonReworkCreatureAI\((\w+),", self.cpp))
        for entry in SPIRITS:
            self.assertEqual(self.templates[entry]["ScriptName"], "npc_thekal_spirit_rework")
        for entry in HELPERS:
            self.assertEqual(self.templates[entry]["ScriptName"], "npc_thekal_helper_rework")
        for name in ("boss_thekal_rework", "npc_thekal_spirit_rework", "npc_thekal_helper_rework",
                     *ZEALOTS.values()):
            self.assertIn(name, registered)

    def test_zealots(self):
        for entry, script in ZEALOTS.items():
            with self.subTest(entry=entry):
                row = self.edits[entry]
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertEqual(int(row["rank"]), 3)
                self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (63, 63))
                self.assertEqual(int(row["CreatureImmunitiesId"]), -225, "stun and silence open")
                self.assertNotIn("HealthModifier", row, "the raid frame sets health")
                self.assertNotIn("flags_extra", row)

    def test_texts(self):
        text = SQL.read_text(encoding="utf-8")
        rows = re.findall(r"^\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+), 0, 100, 0, 0, 0, 0, (\d+), ", text, re.M)
        groups = {(int(c), int(g)): (t, int(ty), int(rng)) for c, g, t, ty, rng in rows}
        header = LOGIC.read_text(encoding="utf-8")

        def group(name: str) -> int:
            found = re.findall(rf"\b{name}\s*=\s*(\d+),", header)
            self.assertEqual(len(found), 1, name)
            return int(found[0])

        for name in ("SAY_PULL", "EMOTE_THEKAL_RISES", "EMOTE_THEKAL_BLESSED", "EMOTE_ROAR",
                     "EMOTE_LOST_TO_THE_TIGER"):
            self.assertIn((14509, group(name)), groups, name)
        for entry in ZEALOTS:
            for name in ("EMOTE_ZEALOT_RISES", "EMOTE_ZEALOT_BLESSED"):
                self.assertIn((entry, group(name)), groups, name)
        for entry in SPIRITS:
            self.assertIn((entry, group("EMOTE_SPIRIT_RISES")), groups)
        for key, (_, kind, rng) in groups.items():
            with self.subTest(key=key):
                self.assertIn(kind, (14, 41))
                self.assertEqual(rng, 3, "Df-27: the whole map")
        # Stock groups untouched (rule 35).
        self.assertNotIn((14509, 0), groups)
        self.assertNotIn((14509, 2), groups)
        self.assertNotIn((11347, 0), groups)


if __name__ == "__main__":
    unittest.main()
