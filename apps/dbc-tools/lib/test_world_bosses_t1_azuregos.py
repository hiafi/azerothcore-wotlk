"""
T1 world bosses build WP-W1, Azuregos: source/npcs/world_bosses_t1/azuregos.py (his columns, the Manastorm stalker
301305 and the spells 215220-215249), data/sql/updates/pending_db_world/rev_1796255647966713661.sql (his immunity set
and texts), and the C++ they must agree with (modules/mod-dungeon-bosses src/WorldBosses/AzuregosLogic.h and
boss_azuregos_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_world_bosses_t1_azuregos.py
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
from source.npcs.world_bosses_t1 import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "world_bosses_t1"
DT_FILE = PACKAGE / "azuregos.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WorldBosses"
LOGIC = MDB / "AzuregosLogic.h"
SCRIPT = MDB / "boss_azuregos_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_1796255647966713661.sql"

FIRST, COUNT = 215220, 30
SLICE = range(215220, 215290)
AZUREGOS, MANASTORM = 6109, 301305
EFFECT_SCHOOL_DAMAGE, EFFECT_APPLY_AURA, EFFECT_PERSISTENT_AREA_AURA = 2, 6, 27
AURA_DUMMY, AURA_MOD_STUN, AURA_REFLECT_SPELLS, AURA_MOD_DECREASE_SPEED = 4, 12, 28, 33
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_PERIODIC_DUMMY = 79, 226
SCHOOL_FIRE, SCHOOL_FROST, SCHOOL_ARCANE = 4, 16, 64
IGNORE_CASTER_MODIFIERS, NO_IMMUNITIES, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x20000000, 0x80, 0x8
RESOLVE, PERCENT_HIT, CHILL = "spell_boss_mechanics_resolve", "spell_azuregos_percent_hit", "spell_azuregos_chill"
RESOLVES = ("SPELL_MANASTORM_TICK", "SPELL_BOMB_BURST", "SPELL_FROST_BREATH_HIT", "SPELL_FLAME_NOVA_HIT",
            "SPELL_IMPLOSION_HIT")
PERCENT_HITS = ("SPELL_BACKLASH_HIT", "SPELL_CHILL_FREEZE", "SPELL_ARCANE_BLAST", "SPELL_FROST_BREATH_TANK",
                "SPELL_BOMB_CARRIER")
BARS = ("SPELL_VACUUM_BAR", "SPELL_FROST_BREATH_BAR", "SPELL_FLAME_NOVA_BAR", "SPELL_IMPLOSION_BAR",
        "SPELL_BACKLASH_BAR")
NOT_DISPELLABLE = ("SPELL_BRITTLE", "SPELL_BOMB_FUSE", "SPELL_ARCANE_CHARGE", "SPELL_ASCENDANT_MAGIC",
                   "SPELL_STOLEN_MANA", "SPELL_REFLECTION", "SPELL_MARK_OF_FROST", "SPELL_AURA_OF_FROST",
                   "SPELL_FROST_BREATH_SLOW", "SPELL_CHILL_FREEZE")
STOCK_IMMUNITY_294_MECHANICS = 1235123966


def _dt_constants() -> SimpleNamespace:
    """azuregos.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


az = _dt_constants()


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


class AzuregosTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.ids = dict(re.findall(r"(SPELL_[A-Z_]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic))
        cls.ids = {name: FIRST + int(off) for name, off in cls.ids.items()}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(az, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("world_bosses_t1", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            self.assertEqual(getattr(az, name), spell_id, name)
        self.assertEqual(az.NPC_MANASTORM, MANASTORM)
        self.assertIn("NPC_MANASTORM = kCreatureSlice.first + 0;", self.logic)
        self.assertEqual(id_blocks.out_of_reservation("world_bosses_t1", {"creature": [MANASTORM]}), [])

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_registry_hits_are_resolve_copies(self):
        schools = {"SPELL_MANASTORM_TICK": SCHOOL_FROST, "SPELL_BOMB_BURST": SCHOOL_FIRE,
                   "SPELL_FROST_BREATH_HIT": SCHOOL_FROST, "SPELL_FLAME_NOVA_HIT": SCHOOL_FIRE,
                   "SPELL_IMPLOSION_HIT": SCHOOL_ARCANE}
        for name in RESOLVES:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], schools[name])
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)

    def test_his_own_hits_ignore_caster_modifiers(self):
        for name in PERCENT_HITS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell["id"], PERCENT_HIT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(raw["DefenseType"], 1)
                self.assertIn(f"case {name}:", self.script)

    def test_arcane_blast_is_the_only_kickable_cast(self):
        blast = self._spell("SPELL_ARCANE_BLAST")
        self.assertEqual(blast["school"], SCHOOL_ARCANE)
        self.assertEqual(blast["cast_time_ms"], az.BLAST_CAST_MS)
        self.assertEqual(blast["raw_overrides"]["InterruptFlags"], 0x8)
        self.assertEqual(blast["raw_overrides"]["PreventionType"], 1)
        self.assertEqual(self._tune("kBlastCastMs"), str(az.BLAST_CAST_MS))
        for spell_id, spell in self.spells.items():
            if spell_id == blast["id"]:
                continue
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)

    def test_the_bars(self):
        lengths = {"SPELL_VACUUM_BAR": az.VACUUM_BAR_MS, "SPELL_BACKLASH_BAR": az.BACKLASH_BAR_MS}
        for name in BARS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["cast_time_ms"], lengths.get(name, az.ANSWER_BAR_MS))
                self.assertEqual(spell["effect1"]["type"], 3)       # DUMMY on him: the registry owns the hit
        self.assertEqual(self._tune("kVacuumBarMs"), str(az.VACUUM_BAR_MS))
        self.assertEqual(self._tune("kAnswerBarMs"), str(az.ANSWER_BAR_MS))
        self.assertEqual(self._tune("kBacklashBarMs"), str(az.BACKLASH_BAR_MS))

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_chill_is_the_magic_dispel_and_grows(self):
        chill = self._spell("SPELL_CHILL")
        self.assertEqual(chill["dispel"], 1)
        self.assertEqual(chill["duration_ms"], az.CHILL_MS)
        self.assertIn((chill["id"], CHILL), self.scripts)
        self.assertEqual(chill["effect1"]["apply_aura"], AURA_MOD_DECREASE_SPEED)
        self.assertEqual(chill["effect1"]["base_points"] + chill["effect1"]["die_sides"], -az.CHILL_SLOW_START_PCT)
        self.assertEqual(chill["effect2"]["apply_aura"], AURA_PERIODIC_DUMMY)
        self.assertEqual(chill["effect2"]["amplitude"], az.CHILL_TICK_MS)
        self.assertEqual(self._tune("kChillSlowStartPct"), str(az.CHILL_SLOW_START_PCT))
        self.assertEqual(self._tune("kChillMs"), str(az.CHILL_MS))
        freeze = self._spell("SPELL_CHILL_FREEZE")
        self.assertEqual(freeze["effect2"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(freeze["duration_ms"], az.CHILL_FREEZE_MS)
        self.assertEqual(self._tune("kChillFreezeMs"), str(az.CHILL_FREEZE_MS))

    def test_nothing_else_can_be_dispelled(self):
        for name in NOT_DISPELLABLE:
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["dispel"], 0)
        for name in ("SPELL_BRITTLE", "SPELL_BOMB_FUSE", "SPELL_MARK_OF_FROST", "SPELL_AURA_OF_FROST"):
            with self.subTest(spell=name):
                self.assertTrue(self._spell(name)["attributes"] & NO_IMMUNITIES)

    def test_reflection_is_a_copy_with_no_dispel(self):
        spell = self._spell("SPELL_REFLECTION")
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_REFLECT_SPELLS)
        self.assertEqual(spell["effect1"]["base_points"] + spell["effect1"]["die_sides"], 100)
        self.assertEqual(spell["duration_ms"], az.REFLECTION_MS)
        self.assertEqual(self._tune("kReflectionMs"), str(az.REFLECTION_MS))
        self.assertNotIn(22067, self.spells)

    def test_the_stacks(self):
        ascend = self._spell("SPELL_ASCENDANT_MAGIC")
        self.assertEqual(ascend["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(ascend["effect1"]["base_points"] + ascend["effect1"]["die_sides"], az.ASCENDANT_PCT)
        self.assertEqual(ascend["effect1"]["misc_value"], 127)
        self.assertEqual(self._tune("kAscendantPctPerVacuum"), f"{az.ASCENDANT_PCT}.f")
        for name in ("SPELL_ASCENDANT_MAGIC", "SPELL_ARCANE_CHARGE", "SPELL_STOLEN_MANA"):
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["CumulativeAura"], az.STACK_LIMIT)
        self.assertEqual(self._tune("kMaxShownStacks"), str(az.STACK_LIMIT))
        # User 12 B: Backlash at 4 Stolen Mana per player, and the meter's tooltip says so.
        self.assertEqual(self._tune("kStolenManaPerPlayer"), "4")
        meter = self._spell("SPELL_STOLEN_MANA")["raw_overrides"]["AuraDescription_Lang_enUS"]
        self.assertIn("At 4 a player", meter)
        self.assertEqual(self._spell("SPELL_ARCANE_CHARGE")["duration_ms"], az.CHARGE_MS)
        self.assertEqual(self._tune("kChargeMs"), str(az.CHARGE_MS))

    def test_the_slows_and_brittle(self):
        slow = self._spell("SPELL_FROST_BREATH_SLOW")
        self.assertEqual(slow["effect1"]["base_points"] + slow["effect1"]["die_sides"], -az.BREATH_SLOW_PCT)
        self.assertEqual(slow["duration_ms"], az.BREATH_SLOW_MS)
        self.assertEqual(self._tune("kBreathSlowPct"), str(az.BREATH_SLOW_PCT))
        self.assertEqual(self._spell("SPELL_BRITTLE")["duration_ms"], az.BRITTLE_MS)
        self.assertEqual(self._tune("kBrittleMs"), str(az.BRITTLE_MS))
        # User 13 B: the design's 90 s, so a Frost answer 60 s after the last one (the soonest repeat) meets it.
        self.assertEqual(az.BRITTLE_MS, 90000)
        self.assertGreater(az.BRITTLE_MS, 2 * int(self._tune("kVacuumEveryMs")))
        # Design batch 4 A: the doubled hit is capped at 75%, and the tooltip says so.
        self.assertEqual(self._tune("kBrittleCapPct"), f"{az.BRITTLE_CAP_PCT}.f")
        brittle_text = self._spell("SPELL_BRITTLE")["raw_overrides"]["Description_Lang_enUS"]
        self.assertIn("75% of your maximum health", brittle_text)
        self.assertEqual(self._spell("SPELL_BOMB_FUSE")["duration_ms"], az.BOMB_FUSE_MS)
        self.assertEqual(self._tune("kBombFuseMs"), str(az.BOMB_FUSE_MS))
        self.assertIn(".Rider(SPELL_FROST_BREATH_SLOW)", self.script)

    def test_the_lockout_pair(self):
        mark = self._spell("SPELL_MARK_OF_FROST")
        self.assertEqual(mark["duration_ms"], 15 * 60 * 1000)
        self.assertTrue(mark["raw_overrides"]["AttributesEx2"] & 0x1)          # ALLOW_DEAD_TARGET: the ghost
        self.assertTrue(mark["raw_overrides"]["AttributesEx3"] & 0x00100000)   # ALLOW_AURA_WHILE_DEAD
        aura = self._spell("SPELL_AURA_OF_FROST")
        self.assertEqual(aura["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(aura["duration_ms"], az.AURA_OF_FROST_MS)
        self.assertEqual(self._tune("kAuraOfFrostMs"), str(az.AURA_OF_FROST_MS))
        self.assertIn("spec.lockoutMark = SPELL_MARK_OF_FROST;", self.script)

    # --- the storm and the looks --------------------------------------------------------------------------------------

    def test_the_storm_ground_is_an_effect_27_spell(self):
        look = self._spell("SPELL_MANASTORM_LOOK")
        self.assertEqual(look["effect1"]["type"], EFFECT_PERSISTENT_AREA_AURA)
        self.assertEqual(look["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(look["duration_ms"], az.STORM_LIFE_MS)
        self.assertEqual(look["raw_overrides"]["SpellVisualID_1"], visuals.AZ_MANASTORM)
        self.assertEqual(self._tune("kStormLifeMs"), str(az.STORM_LIFE_MS))
        self.assertEqual(self._tune("kStormRadiusYd"), f"{az.STORM_RADIUS:g}.f")
        # VR flag 2: SV 10386 only on the effect-27 spell, never on a registry hit.
        wired = [s for s in self.spells.values() if s["raw_overrides"].get("SpellVisualID_1") == visuals.AZ_MANASTORM]
        self.assertEqual([s["id"] for s in wired], [look["id"]])

    def test_the_bars_and_the_blast_show(self):
        # R-1 AZ N4: they are triggered casts (TRIGGERED_IGNORE_GCD), and Spell::IsNeedSendToClient sends SPELL_START
        # for a triggered cast only when it has a visual: a 0 here hides the bar, and the Blast cannot be kicked by eye.
        for name in (*BARS, "SPELL_ARCANE_BLAST"):
            with self.subTest(spell=name):
                self.assertNotEqual(int(self._spell(name)["raw_overrides"].get("SpellVisualID_1", 0)), 0)

    def test_the_discs_are_the_shipped_displays(self):
        # R-1 AZ m4, HANDOFF s3.10: the C++ disc displays are V's picks.
        for name, display in (("kDiscFireDisplay", visuals.AZ_DISC_FIRE),
                              ("kDiscArcaneDisplay", visuals.AZ_DISC_ARCANE),
                              ("kDiscFrostDisplay", visuals.AZ_STORM_DISC)):
            with self.subTest(disc=name):
                self.assertEqual(self._tune(name), str(display))
        self.assertEqual(self._tune("kDiscYdPerScale"), f"{visuals.DISC_QUAD_RADIUS}f")
        self.assertIn(visuals.AZ_DISC_FIRE, visuals.SHIPPED_CREATURE_DISPLAYS)

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_VACUUM_BAR", visuals.AZ_VACUUM), ("SPELL_VACUUM_LANDING", visuals.AZ_LAND_FLASH),
                             ("SPELL_FROST_BREATH_BAR", visuals.AZ_FROST_BREATH),
                             ("SPELL_FLAME_NOVA_BAR", visuals.AZ_FLAME_NOVA),
                             ("SPELL_IMPLOSION_BAR", visuals.AZ_IMPLOSION), ("SPELL_GLOW_FROST", visuals.AZ_GLOW_FROST),
                             ("SPELL_GLOW_FIRE", visuals.AZ_GLOW_FIRE), ("SPELL_GLOW_ARCANE", visuals.AZ_GLOW_ARCANE),
                             ("SPELL_BACKLASH_BAR", visuals.AZ_BACKLASH), ("SPELL_REFLECTION", visuals.AZ_REFLECTION),
                             ("SPELL_CHILL", visuals.AZ_CHILL), ("SPELL_BOMB_FUSE", visuals.AZ_BOMB_FUSE),
                             ("SPELL_ARCANE_BLAST", visuals.AZ_BLAST)):
            self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual, name)

    # --- the creatures and the SQL ------------------------------------------------------------------------------------

    def test_his_row(self):
        row = self.edits[AZUREGOS]
        self.assertEqual(row["ScriptName"], "boss_azuregos_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(int(row["CreatureImmunitiesId"]), az.IMMUNITY_AZUREGOS)
        self.assertNotIn("HealthModifier", row)       # health comes from the raid count at the pull (C++)

    def test_the_stalker(self):
        helper = self.creatures[MANASTORM]
        self.assertEqual(helper["name"], "Manastorm")
        self.assertEqual(helper.get("ScriptName", ""), "")
        self.assertEqual(int(helper["unit_flags"]), 0x2 | 0x02000000)
        self.assertEqual(int(helper["flags_extra"]), 0x40)
        self.assertEqual(int(self.models[MANASTORM]["CreatureDisplayID"]), visuals.DISPLAY_RIFT_STALKER)

    def test_the_sql_rev(self):
        # s7 #26 A: -294's mechanics without the Arcane school, a new positive id.
        self.assertEqual(az.STOCK_IMMUNITY_MECHANICS, STOCK_IMMUNITY_294_MECHANICS)
        self.assertIn(f"DELETE FROM `creature_immunities` WHERE `ID` = {az.IMMUNITY_AZUREGOS};", self.sql)
        self.assertIn(f"({az.IMMUNITY_AZUREGOS}, 0, 0, {STOCK_IMMUNITY_294_MECHANICS}, ", self.sql)
        # Groups 3-6: raid emotes (41) at TextRange 2; the stock groups 0-2 untouched.
        self.assertIn("WHERE `CreatureID` = 6109 AND `GroupID` BETWEEN 3 AND 6;", self.sql)
        rows = re.findall(r"\(6109, (\d), 0, '([^']+)', (\d+), 0, 100, 0, 0, 0, 0, (\d),", self.sql)
        self.assertEqual([int(g) for g, *_ in rows], [3, 4, 5, 6])
        for _, text, kind, text_range in rows:
            self.assertTrue(text.startswith("%s "))
            self.assertEqual((int(kind), int(text_range)), (41, 2))
        for group, name in ((3, "EMOTE_FROST_BREATH"), (4, "EMOTE_FLAME_NOVA"), (5, "EMOTE_IMPLOSION"),
                            (6, "EMOTE_BACKLASH")):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},")


if __name__ == "__main__":
    unittest.main()
