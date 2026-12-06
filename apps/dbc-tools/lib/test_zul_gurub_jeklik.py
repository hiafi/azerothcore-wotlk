"""
Zul'Gurub build WP-D1, High Priestess Jeklik: source/npcs/zul_gurub/jeklik.py (her binding, the kit creatures
301400-301403 and the spells 215400-215425), the D1 rev (her texts, the flyers' movement rows) and the C++ they must
agree with (modules/mod-dungeon-bosses src/ZulGurub/JeklikLogic.h and boss_jeklik_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_jeklik.py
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
from lib.dsl import registry  # noqa: E402
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "jeklik.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "JeklikLogic.h"
SCRIPT = MDB / "boss_jeklik_rework.cpp"
PENDING_SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"

FIRST, COUNT = 215400, 26
SLICE = range(215400, 215470)
CREATURES = range(301400, 301404)
JEKLIK = 14517
EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL, EFFECT_APPLY_AURA = 2, 10, 6
AURA_PERIODIC_DAMAGE, AURA_MOD_FEAR, AURA_MOD_STUN, AURA_MOD_ROOT, AURA_MOD_SILENCE = 3, 7, 12, 26, 27
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_HEALING_PCT = 79, 118
SCHOOL_PHYSICAL, SCHOOL_HOLY, SCHOOL_FIRE, SCHOOL_NATURE, SCHOOL_SHADOW = 1, 2, 4, 8, 32
IGNORE_CASTER_MODIFIERS, NO_IMMUNITIES, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x20000000, 0x80, 0x8
IS_CHANNELED = 0x4
RESOLVE = "spell_boss_mechanics_resolve"
PERCENT_HIT, PERCENT_HEAL, PERIODIC = "spell_zg_jeklik_percent_hit", "spell_zg_jeklik_percent_heal", \
    "spell_zg_jeklik_periodic"
RESOLVES = {"SPELL_DIVE_HIT": SCHOOL_PHYSICAL, "SPELL_BOMB_IMPACT": SCHOOL_FIRE, "SPELL_FIRE_BURN": SCHOOL_FIRE,
            "SPELL_WAKE_BURN": SCHOOL_FIRE}
PERCENT_HITS = {"SPELL_SHRIEK_HIT": SCHOOL_NATURE, "SPELL_SONIC_BOOM": SCHOOL_NATURE,
                "SPELL_BLOOD_LEECH": SCHOOL_SHADOW, "SPELL_BAT_BURN": SCHOOL_FIRE}
HEALS = ("SPELL_BLOOD_FEAST", "SPELL_GREAT_HEAL")
TICKS = ("SPELL_SHADOW_WORD_PAIN", "SPELL_MIND_FLAY", "SPELL_SNATCH_HOLD")
# The stock looks VR marks WRONG for Liquid Fire (s3.10): Blaze's SV 0 and the patch object's display.
WRONG_VISUALS = {0}


def _dt_constants() -> SimpleNamespace:
    """jeklik.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


jk = _dt_constants()


def _load():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
        shapeshift_index={}, existing_creature_rows=t._AnyRows(),
        creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=t.spell_tables.dsl_live_data(
            {}, t.spell_tables.load_live_item_template_rows,
            lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
            lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
            lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
        ),
    )


def _d1_rev() -> str:
    for path in sorted(PENDING_SQL.glob("rev_*.sql")):
        text = path.read_text(encoding="utf-8")
        if text.startswith("-- Zul'Gurub build WP-D1:"):
            return text
    raise AssertionError("no D1 rev in data/sql/updates/pending_db_world")


class JeklikTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in CREATURES}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = _d1_rev()
        cls.ids = {name: int(v) for name, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+),", cls.logic)}
        cls.npcs = {name: int(v) for name, v in re.findall(r"\b(NPC_[A-Z_]+)\s*=\s*(\d+),", cls.logic)}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(jk, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "").rstrip("f")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            self.assertEqual(getattr(jk, name), spell_id, name)
        self.assertEqual(len(self.npcs), 4)
        for name, entry in self.npcs.items():
            self.assertEqual(getattr(jk, name), entry, name)
        self.assertEqual(sorted(self.creatures), list(CREATURES))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": list(self.creatures)}), [])

    def test_her_binding_stays_s0s(self):
        row = self.edits[JEKLIK]
        self.assertEqual(row["ScriptName"], "boss_jeklik_rework")
        self.assertEqual(row["AIName"], "")
        self.assertNotIn("flags_extra", row)
        self.assertNotIn("HealthModifier", row)
        self.assertIn("RegisterDungeonReworkCreatureAI(boss_jeklik_rework,", self.script)

    def test_the_kit_creatures(self):
        self.assertEqual(self.creatures[jk.NPC_JEKLIK_RIDER]["ScriptName"], "npc_zg_jeklik_rider")
        self.assertEqual(self.creatures[jk.NPC_JEKLIK_BAT]["ScriptName"], "npc_zg_jeklik_bat")
        for script in ("npc_zg_jeklik_rider", "npc_zg_jeklik_bat"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.script)
        # Riders, the shade and the fire stalkers are never targets (not attackable, not selectable).
        for entry in (jk.NPC_JEKLIK_RIDER, jk.NPC_HIREEK_SHADE, jk.NPC_LIQUID_FIRE):
            with self.subTest(entry=entry):
                self.assertEqual(int(self.creatures[entry]["unit_flags"]) & 0x02000002, 0x02000002)
        # The bat fights for her (her faction, a beast) and drops nothing.
        bat = self.creatures[jk.NPC_JEKLIK_BAT]
        self.assertEqual(int(bat["faction"]), 28)
        self.assertEqual(int(bat["unit_flags"]) & 0x2, 0)
        self.assertEqual(int(bat["lootid"]), 0)
        # Looks: the V ids (_visuals.py) and the C++ constants.
        self.assertEqual(self.models[jk.NPC_JEKLIK_RIDER]["CreatureDisplayID"], visuals.DISPLAY_BAT_RIDER)
        self.assertEqual(self.models[jk.NPC_JEKLIK_BAT]["CreatureDisplayID"], visuals.DISPLAY_BAT)
        self.assertEqual(self.models[jk.NPC_HIREEK_SHADE]["CreatureDisplayID"], visuals.DISPLAY_HIREEK_SHADE)
        self.assertEqual(self._tune("kDisplayTroll"), str(visuals.DISPLAY_JEKLIK_TROLL))
        self.assertEqual(self._tune("kDisplayBatForm"), str(visuals.DISPLAY_BAT_FORM))
        self.assertEqual(self._tune("kDisplayShade"), str(visuals.DISPLAY_HIREEK_SHADE))

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_registry_hits_are_resolve_copies(self):
        for name, school in RESOLVES.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], school)
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)

    def test_her_own_hits_ignore_caster_modifiers(self):
        for name, school in PERCENT_HITS.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], school)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell["id"], PERCENT_HIT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(raw["DefenseType"], 1)
        self.assertIn("RegisterSpellScript(spell_zg_jeklik_percent_hit)", self.script)

    def test_heals_and_ticks_are_scripted(self):
        for name in HEALS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_HEAL)
                self.assertIn((spell["id"], PERCENT_HEAL), self.scripts)
        for name in TICKS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
                self.assertEqual(spell["school"], SCHOOL_SHADOW)
                self.assertIn((spell["id"], PERIODIC), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        for script in ("spell_zg_jeklik_percent_heal", "spell_zg_jeklik_periodic"):
            self.assertIn(f"RegisterSpellScript({script})", self.script)

    def test_the_kick_table(self):
        # Rule 20: Great Heal (Holy) and Mind Flay (Shadow) are the only kickable casts.
        heal = self._spell("SPELL_GREAT_HEAL")
        self.assertEqual(heal["school"], SCHOOL_HOLY)
        self.assertEqual(heal["cast_time_ms"], jk.GREAT_HEAL_CAST_MS)
        self.assertEqual(heal["raw_overrides"]["InterruptFlags"], 0x8)
        self.assertEqual(heal["raw_overrides"]["PreventionType"], 1)
        flay = self._spell("SPELL_MIND_FLAY")
        self.assertEqual(flay["duration_ms"], jk.FLAY_MS)
        self.assertTrue(flay["raw_overrides"]["AttributesEx"] & IS_CHANNELED)
        self.assertEqual(flay["raw_overrides"]["ChannelInterruptFlags"], 0x8)
        kickable = {heal["id"], flay["id"]}
        for spell_id, spell in self.spells.items():
            if spell_id in kickable:
                continue
            with self.subTest(spell=spell_id):
                raw = spell["raw_overrides"]
                self.assertEqual(int(raw.get("InterruptFlags", 0)), 0)
                self.assertEqual(int(raw.get("ChannelInterruptFlags", 0)), 0)
        # The must-land bars skip a kicked school's lockout (cast with the bar flag).
        for name in ("SPELL_SHRIEK_BAR", "SPELL_SCREAM_BAR"):
            self.assertIn(f"CastSpell(me, {name}, kBarCastFlags)", self.script)
        self.assertEqual(self._spell("SPELL_SHRIEK_BAR")["cast_time_ms"], jk.SHRIEK_CAST_MS)
        self.assertEqual(self._spell("SPELL_SCREAM_BAR")["cast_time_ms"], jk.SCREAM_CAST_MS)
        self.assertEqual(self._tune("kShriekCastMs"), str(jk.SHRIEK_CAST_MS))
        self.assertEqual(self._tune("kScreamCastMs"), str(jk.SCREAM_CAST_MS))
        self.assertEqual(self._tune("kGreatHealCastMs"), str(jk.GREAT_HEAL_CAST_MS))
        self.assertEqual(self._tune("kFlayMs"), str(jk.FLAY_MS))

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_the_debuffs(self):
        deaf = self._spell("SPELL_DEAFENED")
        self.assertEqual(deaf["effect1"]["apply_aura"], AURA_MOD_SILENCE)
        self.assertEqual(deaf["duration_ms"], jk.DEAFENED_MS)
        self.assertEqual(self._tune("kDeafenedMs"), str(jk.DEAFENED_MS))
        knock = self._spell("SPELL_DIVE_KNOCKDOWN")
        self.assertEqual(knock["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(knock["duration_ms"], jk.KNOCKDOWN_MS)
        self.assertEqual(self._tune("kKnockdownMs"), str(jk.KNOCKDOWN_MS))
        fear = self._spell("SPELL_SCREAM_FEAR")
        self.assertEqual(fear["effect1"]["apply_aura"], AURA_MOD_FEAR)
        self.assertEqual(fear["dispel"], 1)
        self.assertEqual(fear["duration_ms"], jk.FEAR_MS)
        self.assertEqual(self._tune("kFearMs"), str(jk.FEAR_MS))
        pain = self._spell("SPELL_SHADOW_WORD_PAIN")
        self.assertEqual(pain["dispel"], 1)
        self.assertEqual(pain["duration_ms"], jk.PAIN_MS)
        self.assertEqual(pain["effect1"]["amplitude"], jk.PAIN_TICK_MS)
        self.assertEqual(self._tune("kPainMs"), str(jk.PAIN_MS))
        self.assertEqual(self._tune("kPainTickMs"), str(jk.PAIN_TICK_MS))
        drained = self._spell("SPELL_DRAINED")
        self.assertEqual(drained["dispel"], 0)
        self.assertEqual(drained["effect1"]["apply_aura"], AURA_MOD_HEALING_PCT)
        self.assertEqual(drained["effect1"]["base_points"] + drained["effect1"]["die_sides"],
                         -jk.DRAINED_PCT_PER_STACK)
        self.assertEqual(drained["raw_overrides"]["CumulativeAura"], jk.DRAINED_MAX_STACKS)
        self.assertEqual(self._tune("kDrainedPctPerStack"), str(jk.DRAINED_PCT_PER_STACK))
        self.assertEqual(self._tune("kDrainedMaxStacks"), str(jk.DRAINED_MAX_STACKS))
        self.assertEqual(self._tune("kDrainedMs"), str(jk.DRAINED_MS))
        hold = self._spell("SPELL_SNATCH_HOLD")
        self.assertEqual(hold["dispel"], 0)
        self.assertEqual(hold["effect2"]["apply_aura"], AURA_MOD_ROOT)
        self.assertTrue(hold["attributes"] & NO_IMMUNITIES)
        # Rule 31: the hold outlasts the Snatch by a second (the script ends it).
        self.assertEqual(hold["duration_ms"], 1000 + int(self._tune("kSnatchMaxMs")))
        frenzy = self._spell("SPELL_FRENZY")
        self.assertEqual(frenzy["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(frenzy["effect1"]["base_points"], jk.FRENZY_PCT)
        self.assertEqual(frenzy["dispel"], 0)
        self.assertEqual(float(self._tune("kFrenzyFactor")), 1 + jk.FRENZY_PCT / 100)

    def test_the_looks(self):
        self.assertEqual(self._spell("SPELL_FIRE_LOOK")["raw_overrides"]["SpellVisualID_1"],
                         visuals.SV_LIQUID_FIRE_6)
        self.assertEqual(self._spell("SPELL_WAKE_LOOK")["raw_overrides"]["SpellVisualID_1"],
                         visuals.SHIPPED_FLAME_ZONE_8)
        self.assertEqual(self._spell("SPELL_THROW_FIRE")["raw_overrides"]["SpellVisualID_1"],
                         visuals.JK_LIQUID_FIRE_THROW)
        self.assertEqual(self._spell("SPELL_SNATCH_CHAIN")["raw_overrides"]["SpellVisualID_1"], visuals.JK_SNATCH)
        self.assertEqual(self._spell("SPELL_DIVE_TRAIL")["raw_overrides"]["SpellVisualID_1"], visuals.JK_DIVE)
        for name in ("SPELL_FIRE_LOOK", "SPELL_WAKE_LOOK"):
            self.assertNotIn(self._spell(name)["raw_overrides"]["SpellVisualID_1"], WRONG_VISUALS)
        # Never the stock patch object 180125 or Blaze 23972 (VR flags 1 and 5).
        self.assertNotIn("180125", self.script)
        self.assertNotIn("23972", self.script)

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_texts(self):
        rows = re.findall(r"\(14517, (\d+), 0, '([^']*)', (\d+), 0, 100, 0, 0, 0, (\d+), (\d+),", self.sql)
        groups = {int(g): (text, int(kind), int(bt), int(rng)) for g, text, kind, bt, rng in rows}
        self.assertEqual(sorted(groups), [5, 6, 7, 8, 9])
        for group, (_, kind, _, rng) in groups.items():
            with self.subTest(group=group):
                self.assertEqual(kind, 41)      # raid boss emote (rule 2)
                self.assertEqual(rng, 3)        # the whole instance (Df-27)
        self.assertEqual(groups[5][2], 10370)   # the stock Shriek emote's broadcast text
        self.assertEqual(groups[6][2], 10494)   # the stock Great Heal emote's
        self.assertIn("GroupID` IN (5, 6, 7, 8, 9)", self.sql)
        for name, group in (("EMOTE_SHRIEK", 5), ("EMOTE_GREAT_HEAL", 6), ("EMOTE_DIVE", 7), ("EMOTE_SNATCH", 8),
                            ("EMOTE_FRENZY", 9), ("SAY_LOW_FLIGHT", 10)):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},", name)
        self.assertNotIn("`flags_extra` =", self.sql)      # INSTANCE_BIND stays (s7 #1 B)

    def test_the_flyers_movement_rows(self):
        rows = re.findall(r"\((3014\d\d), 1, 0, (\d), 0, 0, 0, NULL\)", self.sql)
        self.assertEqual({int(e): int(f) for e, f in rows}, {301400: 2, 301401: 1, 301402: 2})


if __name__ == "__main__":
    unittest.main()
