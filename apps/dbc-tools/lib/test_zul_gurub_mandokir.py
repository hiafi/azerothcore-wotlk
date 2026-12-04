"""
Zul'Gurub build WP-D6, Bloodlord Mandokir: source/npcs/zul_gurub/mandokir.py (the wave 2 bindings of Mandokir 11382 and
Ohgan 14988, the Evil Spirit and the Vilebranch Tribute 301457-301458, the spells 215900-215928),
data/sql/updates/pending_db_world/rev_mandokir_zul_gurub.sql (his texts) and the C++ they must agree with
(modules/mod-dungeon-bosses src/ZulGurub/MandokirLogic.h and boss_mandokir_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_mandokir.py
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
DT_FILE = PACKAGE / "mandokir.py"
COMMON = PACKAGE / "_common.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "MandokirLogic.h"
SCRIPT = MDB / "boss_mandokir_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_mandokir_zul_gurub.sql"

FIRST, COUNT = 215900, 29
SLICE = range(215900, 215970)
MANDOKIR, OHGAN, EVIL_SPIRIT, TRIBUTE = 11382, 14988, 301457, 301458
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_MOD_STUN, AURA_MOD_ROOT = 3, 4, 12, 26
AURA_MOD_SHAPESHIFT, AURA_MOD_PACIFY_SILENCE, AURA_MOD_SCALE = 36, 60, 61
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_UNATTACKABLE, AURA_MOD_MELEE_HASTE = 79, 93, 138
AURA_SPIRIT_OF_REDEMPTION = 176
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
AURA_IS_DEBUFF, NO_IMMUNITIES = 0x04000000, 0x20000000
CU_IGNORE_ARMOR, CU_AURA_CANNOT_BE_SAVED = 0x00008000, 0x01000000
INTERRUPT_CHANGE_MAP = 0x00080000
RESOLVE, REFFLAT_PERIODIC, HIT = "spell_boss_mechanics_resolve", "spell_dungeon_refflat_periodic", \
    "spell_zg_mandokir_hit"
PERCENT_HITS = ("SPELL_DING_HIT", "SPELL_SHOUT_HIT", "SPELL_GUILLOTINE")
RESOLVES = ("SPELL_WHIRLWIND_HIT", "SPELL_CHARGE_HIT", "SPELL_LEAP_HIT")


def _constants(path: Path) -> SimpleNamespace:
    """A module's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


mk = _constants(DT_FILE)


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


def _effects(spell: dict) -> list[dict]:
    return [spell[f"effect{i}"] for i in (1, 2, 3) if spell.get(f"effect{i}")]


class MandokirTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.custom = {int(e["spell_id"]): int(e["attributes"]) for e in reg.custom_attrs
                      if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.wave2 = re.search(r"^BIND_WAVE_2\s*=\s*True\s*$", COMMON.read_text(encoding="utf-8"), re.M) is not None
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(mk, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(mk, name), spell_id)
        self.assertIn("NPC_EVIL_SPIRIT = kCreatureRange.first + 0,", self.logic)
        self.assertIn("NPC_TRIBUTE     = kCreatureRange.first + 1,", self.logic)
        self.assertEqual((mk.NPC_EVIL_SPIRIT, mk.NPC_TRIBUTE), (EVIL_SPIRIT, TRIBUTE))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [EVIL_SPIRIT, TRIBUTE]}), [])

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_wave_2_bindings_wait_for_the_switch(self):
        self.assertIn("if (kWave2Bound)\n        RegisterDungeonReworkCreatureAI(boss_mandokir_rework,", self.script)
        self.assertIn("if (kWave2Bound)\n        RegisterDungeonReworkCreatureAI(npc_zg_mandokir_ohgan,", self.script)
        if not self.wave2:
            self.assertNotIn(MANDOKIR, self.edits, "a wave 2 boss stays stock until its wave")
            self.assertNotIn(OHGAN, self.edits, "Ohgan stays stock until the wave")
            return
        edit = self.edits[MANDOKIR]
        self.assertEqual(edit["ScriptName"], mk.SCRIPT_BOSS)
        self.assertEqual(edit["AIName"], "")
        self.assertNotIn("flags_extra", edit)             # s7 #1 B: INSTANCE_BIND stays
        self.assertNotIn("HealthModifier", edit)          # the raid frame sets health
        self.assertEqual(self.edits[OHGAN]["ScriptName"], mk.SCRIPT_OHGAN)
        self.assertEqual(set(self.edits[OHGAN]) & {"HealthModifier", "flags_extra"}, set())

    def test_the_health_numbers(self):
        self.assertEqual(self._tune("kHealthPerPlayer"), "300000")
        self.assertEqual(self._tune("kHeroicHealthPerPlayer"), "335000")
        self.assertEqual(self._tune("kOhganHealthPerPlayer"), "30000")
        self.assertEqual(self._tune("kTributeHealth"), str(mk.TRIBUTE_HEALTH))

    def test_the_new_creatures(self):
        evil = self.creatures[EVIL_SPIRIT]
        self.assertEqual(evil["name"], "Evil Spirit")
        self.assertTrue(int(evil["unit_flags"]) & 0x02000000)       # not selectable
        self.assertTrue(int(evil["unit_flags"]) & 0x2)              # not attackable
        self.assertEqual(int(evil["faction"]), 14)
        self.assertEqual(self.models[EVIL_SPIRIT]["CreatureDisplayID"], visuals.DISPLAY_EVIL_SPIRIT)
        tribute = self.creatures[TRIBUTE]
        self.assertEqual(tribute["name"], "Vilebranch Tribute")
        self.assertEqual(tribute["ScriptName"], mk.SCRIPT_TRIBUTE)
        self.assertEqual(int(tribute["faction"]), 28)
        self.assertEqual(int(tribute["lootid"]), 0)
        self.assertEqual(float(tribute["DamageModifier"]), 0.0)
        self.assertEqual(self.models[TRIBUTE]["CreatureDisplayID"], visuals.DISPLAY_TRIBUTE)
        self.assertIn(f"RegisterDungeonReworkCreatureAI({mk.SCRIPT_TRIBUTE},", self.script)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_are_scripted_and_ignore_caster_modifiers(self):
        for name in PERCENT_HITS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell["id"], HIT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertTrue(self.custom[spell["id"]] & CU_IGNORE_ARMOR)
                self.assertIn(f"case {name}:", self.script)
        self.assertIn("RegisterSpellScript(spell_zg_mandokir_hit);", self.script)
        self.assertEqual(self._tune("kDingPct"), "20.f")
        self.assertEqual(self._tune("kShoutPct"), "15.f")
        self.assertEqual(self._tune("kHeroicShoutPct"), "20.f")
        self.assertEqual(self._tune("kGuillotinePct"), "80.f")

    def test_registry_hits_are_resolve_copies(self):
        for name in RESOLVES:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], 1)        # Physical
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)
                self.assertTrue(self.custom[spell["id"]] & CU_IGNORE_ARMOR)
        self.assertEqual(self._tune("kWhirlwindPct"), "30.f")
        self.assertEqual(self._tune("kChargePct"), "50.f")
        self.assertEqual(self._tune("kLeapPct"), "40.f")

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        for name, ms, tune in (("SPELL_GAZE_CAST", mk.GAZE_CAST_MS, "kGazeCastMs"),
                               ("SPELL_WHIRLWIND_WINDUP", mk.WHIRLWIND_WINDUP_MS, "kWhirlwindWindupMs")):
            with self.subTest(bar=name):
                self.assertEqual(self._spell(name)["cast_time_ms"], ms)
                self.assertEqual(self._tune(tune), str(ms))
                self.assertIn(f"{name}, kBarCastFlags", self.script)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_the_levels(self):
        for name, pct in (("SPELL_LEVEL", mk.LEVEL_DAMAGE_PCT), ("SPELL_LEVEL_HEROIC", mk.LEVEL_DAMAGE_PCT_HEROIC)):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
                self.assertEqual(_shown(spell["effect1"]), pct)
                self.assertEqual(spell["effect1"]["misc_value"], 127)
                self.assertEqual(spell["raw_overrides"]["CumulativeAura"], mk.LEVEL_MAX_STACKS)
                self.assertEqual(spell["dispel"], 0)
        self.assertEqual(self._tune("kGrowthPerLevel"), f"0.{mk.LEVEL_DAMAGE_PCT:02d}f")
        self.assertEqual(self._tune("kHeroicGrowthPerLevel"), f"0.{mk.LEVEL_DAMAGE_PCT_HEROIC:02d}f")
        size = self._spell("SPELL_LEVEL_SIZE")
        self.assertEqual(size["effect1"]["apply_aura"], AURA_MOD_SCALE)
        self.assertEqual(_shown(size["effect1"]), mk.LEVEL_SIZE_PCT)
        self.assertEqual(size["raw_overrides"]["CumulativeAura"], mk.SIZE_MAX_STACKS)
        self.assertEqual(self._tune("kMaxSizeStacks"), str(mk.SIZE_MAX_STACKS))
        self.assertEqual(self._tune("kSizePctPerLevel"), str(mk.LEVEL_SIZE_PCT))

    def test_the_enrages(self):
        enrage = self._spell("SPELL_ENRAGE")
        self.assertEqual(enrage["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(enrage["effect1"]), mk.ENRAGE_PCT)
        self.assertEqual(self._tune("kEnragePct"), str(mk.ENRAGE_PCT))
        frenzy = self._spell("SPELL_FRENZY")
        self.assertEqual(frenzy["duration_ms"], mk.FRENZY_MS)
        self.assertEqual(self._tune("kFrenzyMs"), str(mk.FRENZY_MS))
        self.assertEqual([e["apply_aura"] for e in _effects(frenzy)],
                         [AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_MELEE_HASTE, AURA_MOD_SCALE])
        self.assertEqual([_shown(e) for e in _effects(frenzy)],
                         [mk.FRENZY_DAMAGE_PCT, mk.FRENZY_HASTE_PCT, mk.FRENZY_SCALE_PCT])

    def test_the_gaze_and_the_mark(self):
        gaze = self._spell("SPELL_GAZE")
        self.assertEqual(gaze["duration_ms"], mk.GAZE_AURA_MS)
        self.assertEqual(int(self._tune("kGazeCastMs")) + int(self._tune("kGazeGraceMs"))
                         + int(self._tune("kGazeWindowMs")), mk.GAZE_AURA_MS)
        self.assertEqual(gaze["dispel"], 0)
        self.assertIn("NoAttack().AllowMove().Tag(TAG_GAZE)", self.script)
        mark = self._spell("SPELL_EXECUTE_MARK")
        self.assertEqual(mark["duration_ms"], int(self._tune("kExecuteMarkMs")) + 1000)   # rule 31
        self.assertEqual(mark["dispel"], 0)
        self.assertIn("d.healUntil.emplace_back(uint32(SPELL_EXECUTE_MARK)", self.script)

    def test_the_knockdown_and_the_stun(self):
        for name, ms in (("SPELL_KNOCKDOWN", mk.KNOCKDOWN_MS), ("SPELL_GHOST_STUN", mk.GHOST_STUN_MS)):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_STUN)
                self.assertEqual(spell["duration_ms"], ms)
        self.assertEqual(self._tune("kKnockdownMs"), str(mk.KNOCKDOWN_MS))
        self.assertEqual(self._tune("kGhostStunMs"), str(mk.GHOST_STUN_MS))
        self.assertIn(".Rider(SPELL_KNOCKDOWN)", self.script)

    def test_the_whirlwind_spins_in_place(self):
        spin = self._spell("SPELL_WHIRLWIND_SPIN")
        self.assertEqual(spin["duration_ms"], mk.WHIRLWIND_SPIN_MS)
        self.assertIn(AURA_MOD_ROOT, [e["apply_aura"] for e in _effects(spin)])
        self.assertTrue(spin["attributes"] & NO_IMMUNITIES)             # RB-5: his own root lands
        self.assertEqual(self._tune("kWhirlwindSpinMs"), str(mk.WHIRLWIND_SPIN_MS))

    def test_the_bleed(self):
        bleed = self._spell("SPELL_LEAP_BLEED")
        self.assertEqual(bleed["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(_shown(bleed["effect1"]), mk.BLEED_TICK_HUNDREDTHS)
        self.assertEqual(bleed["effect1"]["amplitude"], mk.BLEED_TICK_MS)
        self.assertEqual(bleed["duration_ms"], mk.BLEED_MS)
        self.assertEqual(bleed["dispel"], 0)
        self.assertIn((bleed["id"], REFFLAT_PERIODIC), self.scripts)
        self.assertEqual(self._tune("kBleedTickHundredths"), str(mk.BLEED_TICK_HUNDREDTHS))
        self.assertIn("ref.Rider(SPELL_LEAP_BLEED)", self.script)

    def test_the_ghost_is_never_form_32_nor_aura_176(self):
        # KT-R (STAGE-KT-R section 6, Q4): form 32 auto-casts 27795, whose aura 176 kills when removed.
        ghost = self._spell("SPELL_GHOST")
        auras = [e["apply_aura"] for e in _effects(ghost)]
        self.assertNotIn(AURA_MOD_SHAPESHIFT, auras)
        self.assertNotIn(AURA_SPIRIT_OF_REDEMPTION, auras)
        self.assertEqual(auras, [AURA_MOD_PACIFY_SILENCE, AURA_MOD_UNATTACKABLE])
        self.assertEqual(ghost["duration_ms"], -1)
        self.assertEqual(ghost["dispel"], 0)
        self.assertTrue(ghost["attributes"] & AURA_IS_DEBUFF)            # cannot be cancelled
        self.assertTrue(self.custom[ghost["id"]] & CU_AURA_CANNOT_BE_SAVED)
        self.assertTrue(ghost["raw_overrides"]["AuraInterruptFlags"] & INTERRUPT_CHANGE_MAP)
        # The look by display (the kit's SetDisplayId), the same id on both sides.
        self.assertIn("GHOST_DISPLAY = DISPLAY_GHOST_FORM", DT_FILE.read_text(encoding="utf-8"))
        self.assertEqual(visuals.DISPLAY_GHOST_FORM, 16031)
        self.assertEqual(self._tune("kGhostDisplay"), str(visuals.DISPLAY_GHOST_FORM))
        self.assertIn("spec.displayId = kGhostDisplay;", self.script)
        self.assertIn("spec.ghostAura = SPELL_GHOST;", self.script)
        self.assertNotIn("FORM_GHOST", DT_FILE.read_text(encoding="utf-8"))

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_DING": visuals.MK_LEVEL_UP, "SPELL_SHOUT": visuals.MK_SHOUT, "SPELL_GAZE": visuals.MK_GAZE,
                 "SPELL_GUILLOTINE": visuals.MK_GUILLOTINE, "SPELL_WHIRLWIND_SPIN": visuals.MK_WHIRLWIND,
                 "SPELL_CHARGE_LOOK": visuals.MK_CHARGE, "SPELL_EXECUTE_MARK": visuals.MK_EXECUTE_MARK,
                 "SPELL_EXECUTE": visuals.MK_GUILLOTINE, "SPELL_ENRAGE": visuals.MK_ENRAGE,
                 "SPELL_FRENZY": visuals.MK_ENRAGE, "SPELL_LEAP_BLEED": visuals.MK_BLEED,
                 "SPELL_LEAP_LOOK": visuals.MK_LEAP, "SPELL_REVIVE_LOOK": visuals.MK_REVIVE,
                 "SPELL_SPIRIT_SPENT": visuals.MK_SPIRIT_SPENT, "SPELL_BEHEAD": visuals.MK_GUILLOTINE,
                 "SPELL_EVIL_SPIRIT_LOOK": visuals.MK_GHOST_AURA}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        groups = {"YELL_PULL": 5, "YELL_DING": 6, "YELL_DEATHS": 7, "YELL_WATCH": 8, "WHISPER_WATCHED": 9,
                  "EMOTE_OHGAN_DIED": 10, "EMOTE_LEARN_WHIRLWIND": 11, "EMOTE_LEARN_CHARGE": 12,
                  "EMOTE_LEARN_EXECUTE": 13, "EMOTE_LEARN_CHARGE_SPIN": 14, "EMOTE_FULL_STRENGTH": 15,
                  "YELL_TRIBUTE": 16, "EMOTE_TRIBUTE": 17, "EMOTE_LEARN_GAZE_MORE": 18,
                  "EMOTE_LEARN_TWO_CHARGES": 19, "EMOTE_LEARN_EXECUTE_MORE": 20}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertRegex(self.logic, rf"\b{name}\s+= {group},")
                self.assertRegex(self.sql, rf"\(11382, {group}, 0, ")
        # The stock groups 0-4 stay (rule 35); the moved lines reuse their broadcast texts.
        self.assertIn("`GroupID` BETWEEN 5 AND 20", self.sql)
        self.assertNotRegex(self.sql, r"`GroupID` (=|IN|BETWEEN) *\(?[0-4]\b")
        for bt in ("10505", "10507", "10545", "8413"):
            with self.subTest(broadcast=bt):
                self.assertIn(bt, self.sql)
        self.assertRegex(self.sql, r"\(11382, 9, 0, '[^']*(''[^']*)*', 15,")     # the whisper


if __name__ == "__main__":
    unittest.main()
