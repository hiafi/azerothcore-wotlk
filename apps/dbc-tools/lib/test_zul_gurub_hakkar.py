"""
Zul'Gurub build WP-D10, Hakkar the Soulflayer: source/npcs/zul_gurub/hakkar.py (his binding behind the wave switch,
the Son and pool templates 301491-301492, the spells 216190-216206), data/sql/updates/pending_db_world/
rev_hakkar_zul_gurub.sql (his texts) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/
HakkarLogic.h and boss_hakkar_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_hakkar.py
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
from source.npcs.zul_gurub import _common as common  # noqa: E402
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "hakkar.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "HakkarLogic.h"
SCRIPT = MDB / "boss_hakkar_rework.cpp"
FIGHT = MDB / "HakkarFight.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_hakkar_zul_gurub.sql"

FIRST, COUNT = 216190, 17
SLICE = range(216190, 216260)
HAKKAR, SON, POOL = 14834, 301491, 301492
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_HEAL = 2, 3, 6, 10
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_MOD_FEAR, AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_DAMAGE_PERCENT_TAKEN = \
    3, 4, 7, 79, 87
SCHOOL_NATURE, SCHOOL_SHADOW = 8, 32
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
AURA_IS_DEBUFF = 0x04000000
REFFLAT, REFFLAT_PERIODIC = "spell_dungeon_refflat_damage", "spell_dungeon_refflat_periodic"


def _dt_constants() -> SimpleNamespace:
    """hakkar.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


hk = _dt_constants()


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


def _shown(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect["die_sides"])


class HakkarTest(unittest.TestCase):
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
        cls.fight = FIGHT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(hk, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)
        self.assertEqual(common.SPELL_SLICES["hakkar"], (216190, 216259))

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(hk, name), spell_id)
        self.assertIn("NPC_SON         = kCreatureRange.first + 0,", self.logic)
        self.assertIn("NPC_POOL        = kCreatureRange.first + 1,", self.logic)
        self.assertEqual((hk.NPC_SON, hk.NPC_POOL), (SON, POOL))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [SON, POOL]}), [])
        self.assertEqual(common.CREATURE_RANGES["hakkar"][0], SON)

    def test_df28_the_poisonous_blood_copy(self):
        self.assertEqual(hk.SPELL_POISONOUS_BLOOD, 216195)
        self.assertIn("kPoisonousBloodCopy = SPELL_POISONOUS_BLOOD;", self.logic)

    # --- the boss and the creatures -----------------------------------------------------------------------------------

    def test_hakkar_is_bound_only_with_wave_2(self):
        edit = self.edits.get(HAKKAR)
        if common.BIND_WAVE_2:
            self.assertEqual(edit["ScriptName"], "boss_hakkar_rework")
            self.assertEqual(edit["AIName"], "")
            self.assertEqual(int(edit["CreatureImmunitiesId"]), -273)     # Df-12: tauntable
            self.assertNotIn("flags_extra", edit)                         # s7 #1 B: INSTANCE_BIND stays
            self.assertNotIn("HealthModifier", edit)
        else:
            self.assertIsNone(edit, "wave 2 binds in W2-SETUP")
        self.assertEqual(hk.IMMUNITY_TAUNTABLE, -273)
        self.assertIn("if (kWave2Bound)\n        RegisterDungeonReworkCreatureAI(boss_hakkar_rework,", self.script)
        self.assertIn("kHealthPerPlayer = 515000;", self.logic)
        self.assertIn("kHeroicHealthPerPlayer = 1055000;", self.logic)

    def test_the_son(self):
        row = self.creatures[SON]
        self.assertEqual(row["name"], "Son of Hakkar")
        self.assertEqual(row["ScriptName"], hk.SCRIPT_SON)
        self.assertEqual(int(row["faction"]), 28)
        self.assertEqual(int(row["minlevel"]), 60)
        self.assertEqual(int(row["rank"]), 1)
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(float(row["DamageModifier"]), hk.SON_DAMAGE_MODIFIER)
        self.assertEqual(self.models[SON]["CreatureDisplayID"], visuals.DISPLAY_SON)
        self.assertIn(f"RegisterDungeonReworkCreatureAI({hk.SCRIPT_SON},", self.script)
        self.assertIn("kSonHealthPerPlayer = 4500;", self.logic)
        self.assertIn("kHeroicSonHealthPerPlayer = 5000;", self.logic)

    def test_the_pool_disc(self):
        row = self.creatures[POOL]
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)          # not selectable
        self.assertEqual(int(row["faction"]), 14)
        self.assertEqual(self.models[POOL]["CreatureDisplayID"], visuals.DISPLAY_POOL_POISONED)
        self.assertIn(f"kDisplayPoolPoisoned = {visuals.DISPLAY_POOL_POISONED};", self.logic)
        self.assertIn(f"kDisplayPoolSpoiled = {visuals.DISPLAY_POOL_SPOILED};", self.logic)
        self.assertIn(f"kDiscQuadRadiusYd = {visuals.DISC_QUAD_RADIUS}f;", self.logic)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        pct = {"SPELL_SIPHON_DRAIN": (hk.DRAIN_HUNDREDTHS, "kDrainHundredths"),
               "SPELL_POOL_TICK": (hk.POOL_TICK_HUNDREDTHS, "kPoolTickHundredths")}
        for name, (hundredths, tune) in pct.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune), str(hundredths))

    def test_periodic_auras_use_the_kit(self):
        for name, hundredths, amplitude, duration, tune in (
                ("SPELL_POISONOUS_BLOOD", hk.POISON_HUNDREDTHS, hk.POISON_TICK_MS, hk.POISON_MS, "kPoisonHundredths"),
                ("SPELL_CORRUPTED_BLOOD", hk.CORRUPT_HUNDREDTHS, hk.CORRUPT_TICK_MS, hk.CORRUPT_MS,
                 "kCorruptHundredths")):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertEqual(spell["effect1"]["amplitude"], amplitude)
                self.assertEqual(spell["duration_ms"], duration)
                self.assertIn((spell["id"], REFFLAT_PERIODIC), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertEqual(self._tune(tune), str(hundredths))
        self.assertEqual(self._tune("kPoisonMs"), str(hk.POISON_MS))
        self.assertEqual(self._tune("kCorruptMs"), str(hk.CORRUPT_MS))
        self.assertEqual(self._tune("kCorruptTickMs"), str(hk.CORRUPT_TICK_MS))

    def test_poisonous_blood_is_a_poison_and_corrupted_blood_has_no_dispel(self):
        self.assertEqual(self._spell("SPELL_POISONOUS_BLOOD")["dispel"], 4)
        self.assertEqual(self._spell("SPELL_CORRUPTED_BLOOD")["dispel"], 0)
        # The bots never cure it: the descriptor holds it.
        self.assertIn("DispelEntry(SPELL_POISONOUS_BLOOD, 1, false, Milliseconds(0),", self.script)

    def test_the_cup_and_the_heals_are_custom_values(self):
        poisoned = self._spell("SPELL_SIPHON_POISONED")
        self.assertEqual(poisoned["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertNotIn((poisoned["id"], REFFLAT), self.scripts)
        self.assertTrue(poisoned["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        self.assertIn("CastCustomSpell(me, SPELL_SIPHON_POISONED", self.script)
        for name in ("SPELL_SIPHON_HEAL", "SPELL_SON_DRINKS", "SPELL_DRUNK_DRY"):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_HEAL)
                self.assertIn(f"{name}, &bp", self.script)
        self.assertEqual(self._tune("kCupPct"), "5")
        self.assertEqual(self._tune("kHeroicCleanFeast"), "3")
        self.assertEqual(self._tune("kSonHealPctPerSecond"), "10")
        self.assertEqual(self._tune("kDrunkDryHealPct"), "5")

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                self.assertEqual(spell["cast_time_ms"], 0)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_the_pledge(self):
        favor = self._spell("SPELL_FAVOR")
        paid = self._spell("SPELL_FAVOR_PAID")
        for spell, pct, duration in ((favor, hk.FAVOR_PCT, hk.FAVOR_MS), (paid, hk.FAVOR_PAID_PCT, hk.FAVOR_PAID_MS)):
            self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
            self.assertEqual(_shown(spell["effect1"]), pct)
            self.assertEqual(spell["duration_ms"], duration)
            self.assertFalse(int(spell["attributes"]) & AURA_IS_DEBUFF)     # a buff the player may cancel
        self.assertEqual(self._tune("kFavorPct"), str(hk.FAVOR_PCT))
        self.assertEqual(self._tune("kFavorPaidPct"), str(hk.FAVOR_PAID_PCT))
        frenzy = self._spell("SPELL_BLOOD_FRENZY")
        self.assertEqual(_shown(frenzy["effect1"]), hk.FRENZY_PCT)
        self.assertEqual(frenzy["raw_overrides"]["CumulativeAura"], hk.FRENZY_MAX_STACKS)
        self.assertEqual(self._tune("kFrenzyMaxStacks"), str(hk.FRENZY_MAX_STACKS))
        self.assertIn("KeepBuffEntry(SPELL_FAVOR)", self.script)

    def test_soul_flay(self):
        flay = self._spell("SPELL_SOUL_FLAY")
        self.assertEqual(flay["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(_shown(flay["effect1"]), hk.SOUL_FLAY_PCT)
        self.assertEqual(flay["duration_ms"], hk.SOUL_FLAY_MS)
        self.assertEqual(flay["raw_overrides"]["CumulativeAura"], hk.SOUL_FLAY_MAX_STACKS)
        self.assertEqual(self._tune("kSoulFlayMaxStacks"), str(hk.SOUL_FLAY_MAX_STACKS))
        self.assertEqual(flay["dispel"], 0)
        self.assertIn("d.tauntSwaps.emplace_back(uint32(kEntry), uint32(SPELL_SOUL_FLAY), uint8(0));", self.script)
        self.assertIn("Mechanic::TauntSwapNow(me, me,", self.script)

    def test_dread_is_a_two_second_magic_fear(self):
        dread = self._spell("SPELL_DREAD")
        self.assertEqual(dread["effect1"]["apply_aura"], AURA_MOD_FEAR)
        self.assertEqual(dread["duration_ms"], hk.DREAD_MS)
        self.assertEqual(dread["dispel"], 1)
        self.assertEqual(dread["mechanic"], 5)
        self.assertEqual(self._tune("kDreadMs"), str(hk.DREAD_MS))

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_SIPHON_POISONED": visuals.HK_SIPHON_POISON, "SPELL_SIPHON_CLEAN": visuals.HK_SIPHON_CLEAN,
                 "SPELL_SIPHON_POSE": visuals.HK_SIPHON_POSE, "SPELL_POISONOUS_BLOOD": visuals.HK_POISONOUS_BLOOD,
                 "SPELL_SON_ARRIVAL": visuals.HK_SON_ARRIVE, "SPELL_CORRUPTED_BLOOD": visuals.HK_CORRUPTED_CARRIER,
                 "SPELL_FAVOR": visuals.HK_FAVOR, "SPELL_FAVOR_PAID": visuals.HK_FAVOR,
                 "SPELL_BLOOD_FRENZY": visuals.HK_FRENZY, "SPELL_SOUL_FLAY": visuals.HK_SOUL_FLAY,
                 "SPELL_DREAD": visuals.HK_DREAD, "SPELL_ENDLESS_THIRST": visuals.HK_TENTH}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the hooks header ---------------------------------------------------------------------------------------------

    def test_the_hard_mode_hooks_exist(self):
        for hook in ("ConfigurePools", "ConfigureDrink", "OnDrinkStart", "OnDrinkEnd", "OnSonsSummoned",
                     "OnSonDamageTaken", "OnSonDied", "OnMeleeHit", "OnKill", "OnEnd", "SonHealthPerPlayer",
                     "ConfigureDescriptor"):
            with self.subTest(hook=hook):
                self.assertIn(f"virtual void {hook}" if hook != "SonHealthPerPlayer" else "virtual uint32 "
                              "SonHealthPerPlayer", self.fight)
        self.assertIn("void RegisterHakkarHardMode(HakkarHardModeFactory factory, uint32 healthPerPlayer);",
                      self.fight)

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        groups = {"TEXT_DRINK": 8, "TEXT_FOUL": 9, "TEXT_SWEET": 10, "TEXT_SPOILED": 11, "TEXT_TENTH": 12,
                  "TEXT_DEATH": 13}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertRegex(self.logic, rf"{name}\s+= {group},")
                self.assertRegex(self.sql, rf"\(14834, {group}, 0, ")
        self.assertIn("`GroupID` BETWEEN 8 AND 13", self.sql)
        # The stock groups 0-7 are never touched (rule 35).
        self.assertNotRegex(self.sql, r"\(14834, [0-7], ")
        self.assertRegex(self.logic, r"TEXT_PULL\s+= 0,")
        self.assertRegex(self.logic, r"TEXT_DREAD\s+= 1,")
        self.assertRegex(self.logic, r"TEXT_PLEDGE\s+= 5,")
        self.assertEqual(self.sql.count(", 3,\n"), len(groups))       # TextRange 3, Df-27


if __name__ == "__main__":
    unittest.main()
