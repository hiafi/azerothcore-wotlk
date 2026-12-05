"""
Zul'Gurub build WP-D10H, Hakkar's hard mode (Aspects): source/npcs/zul_gurub/hakkar_hard_mode.py (the creatures
301493-301497, the spells 216260-216278), data/sql/updates/pending_db_world/rev_hakkar_hard_mode_zul_gurub.sql (his
lines 14-27 and the ladder chest 301426) and the C++ they must agree with (modules/mod-dungeon-bosses
src/ZulGurub/HakkarHardModeLogic.h and hakkar_hard_mode.cpp), plus the looks against source/npcs/zul_gurub/_visuals.py.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_hakkar_hard_mode.py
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
from lib.dsl.dungeon_kit import IMMUNITY_BOSS_STUN, RESOLVE_SCRIPT  # noqa: E402
from source.npcs.zul_gurub import _common as common  # noqa: E402
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "hakkar_hard_mode.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "HakkarHardModeLogic.h"
D10_LOGIC = MDB / "HakkarLogic.h"
REWORK = MDB / "ZulGurubRework.h"
SCRIPT = MDB / "hakkar_hard_mode.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_hakkar_hard_mode_zul_gurub.sql"

FIRST, COUNT = 216260, 19
SLICE = range(216260, 216330)
CREATURES = range(301493, 301498)
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_INSTAKILL = 2, 3, 6, 1
AURA_DUMMY, AURA_PERIODIC_DAMAGE, AURA_MOD_STUN, AURA_MOD_SILENCE = 4, 3, 12, 27
AURA_MOD_DAMAGE_PERCENT_DONE = 79
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
REFFLAT, REFFLAT_PERIODIC, LETHAL = ("spell_dungeon_refflat_damage", "spell_dungeon_refflat_periodic",
                                     "spell_dungeon_lethal_strike")


def _dt_constants() -> SimpleNamespace:
    """hakkar_hard_mode.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


hm = _dt_constants()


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


class HakkarHardModeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.d10_logic = D10_LOGIC.read_text(encoding="utf-8")
        cls.rework = REWORK.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(hm, name)]

    def _tune(self, name: str, text: str | None = None) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", text if text is not None else self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)
        self.assertEqual(common.SPELL_SLICES["hakkar_hard_mode"], (216260, 216329))

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(hm, name), spell_id)
        creatures = re.findall(r"(NPC_[A-Z_]+)\s*=\s*ZgHakkar::kHardModeCreatureFirst \+ (\d+),", self.logic)
        self.assertEqual(len(creatures), len(CREATURES))
        for name, off in creatures:
            with self.subTest(creature=name):
                self.assertEqual(getattr(hm, name), CREATURES[0] + int(off))
        self.assertIn("kHardModeCreatureFirst = kCreatureRange.first + kCreatureCount;", self.d10_logic)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": list(CREATURES)}), [])
        self.assertEqual(common.CREATURE_RANGES["hakkar"], (301491, 301509))

    def test_the_ladder_chest_and_lists(self):
        self.assertIn(f"GO_HAKKAR_LADDER_CHEST      = {hm.GO_LADDER_CHEST},", self.rework)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"gameobject": [hm.GO_LADDER_CHEST]}), [])
        self.assertEqual(self._tune("kLadderHeroicListRef"), str(hm.LADDER_HEROIC_LIST_REF))
        self.assertEqual(self._tune("kLadderHardModeListRef"), str(hm.LADDER_HARD_MODE_LIST_REF))
        for ref in (hm.LADDER_HEROIC_LIST_REF, hm.LADDER_HARD_MODE_LIST_REF):
            self.assertTrue(1700902 <= ref <= 1700959, ref)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_adds_fight_by_script_only(self):
        for entry, name, script, display in ((hm.NPC_SPAWN_OF_SHADRA, "Spawn of Shadra", hm.SCRIPT_ADD,
                                              visuals.DISPLAY_SPAWN),
                                             (hm.NPC_COCOON, "Cocoon of Shadra", hm.SCRIPT_COCOON,
                                              visuals.DISPLAY_HAKKAR_COCOON),
                                             (hm.NPC_DRAGGER, "Dragging Spider", hm.SCRIPT_ADD, visuals.DISPLAY_SPAWN),
                                             (hm.NPC_PROWLER, "Prowler of Bethekk", hm.SCRIPT_ADD,
                                              visuals.DISPLAY_PROWLER)):
            with self.subTest(creature=name):
                row = self.creatures[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(int(row["faction"]), common.FACTION_GURUBASHI)
                self.assertEqual(float(row["DamageModifier"]), 0.0)     # the bites are the script's
                self.assertEqual(int(row["lootid"]), 0)
                self.assertTrue(int(row["flags_extra"]) & 0x40)         # no XP
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)
                self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.script)
        cocoon = self.creatures[hm.NPC_COCOON]
        self.assertEqual(int(cocoon["VehicleId"]), visuals.VEHICLE_COCOON)
        self.assertEqual(int(cocoon["CreatureImmunitiesId"]), IMMUNITY_BOSS_STUN)
        self.assertEqual(self.models[hm.NPC_COCOON]["DisplayScale"], visuals.COCOON_SCALE)
        self.assertGreater(self.models[hm.NPC_DRAGGER]["DisplayScale"], self.models[hm.NPC_SPAWN_OF_SHADRA]
                           ["DisplayScale"])

    def test_the_shade_cannot_be_attacked(self):
        row = self.creatures[hm.NPC_HIREEK_SHADE]
        self.assertTrue(int(row["unit_flags"]) & 0x2)
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)
        self.assertEqual(self.models[hm.NPC_HIREEK_SHADE]["CreatureDisplayID"], visuals.DISPLAY_HIREEK_SHADE)
        self.assertIn("SummonCreature(NPC_HIREEK_SHADE", self.script)

    # --- the hits and ticks -------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        for name, hundredths, tune in (("SPELL_BROOD_BITE", hm.BROOD_BITE_HUNDREDTHS, "kBroodBiteHundredths"),
                                       ("SPELL_PROWLER_BITE", hm.PROWLER_BITE_HUNDREDTHS, "kProwlerBiteHundredths")):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune), str(hundredths))

    def test_the_stacking_ticks(self):
        for name, hundredths, tick, duration, stacks, tunes in (
                ("SPELL_NOXIOUS_FUMES", hm.FUMES_HUNDREDTHS, hm.FUMES_TICK_MS, hm.FUMES_MS, hm.FUMES_MAX_STACKS,
                 ("kFumesHundredths", "kFumesTickMs", "kFumesMs", "kFumesMaxStacks")),
                ("SPELL_VENOM", hm.VENOM_HUNDREDTHS, hm.VENOM_TICK_MS, -1, hm.VENOM_MAX_STACKS,
                 ("kVenomHundredths", "kVenomTickMs", None, "kVenomMaxStacks")),
                ("SPELL_LACERATE", hm.LACERATE_HUNDREDTHS, hm.LACERATE_TICK_MS, -1, hm.LACERATE_MAX_STACKS,
                 ("kLacerateHundredths", "kLacerateTickMs", None, "kLacerateMaxStacks"))):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertEqual(spell["effect1"]["amplitude"], tick)
                self.assertEqual(spell["duration_ms"], duration)
                self.assertEqual(spell["raw_overrides"]["CumulativeAura"], stacks)
                self.assertEqual(spell["dispel"], 0)                        # never cured
                self.assertIn((spell["id"], REFFLAT_PERIODIC), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                hundredths_t, tick_t, duration_t, stacks_t = tunes
                self.assertEqual(self._tune(hundredths_t), str(hundredths))
                self.assertEqual(self._tune(tick_t), str(tick))
                if duration_t:
                    self.assertEqual(self._tune(duration_t), str(duration))
                self.assertEqual(self._tune(stacks_t), str(stacks))

    def test_the_resolve_copies(self):
        for name, school in (("SPELL_DIVE_HIT", 0), ("SPELL_WAKE_BURN", 2), ("SPELL_PROWLER_BURST", 5)):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((spell["id"], RESOLVE_SCRIPT), self.scripts)
                self.assertEqual(int(spell["school"]), 1 << school)
                self.assertIn(f".Spell({name})", self.script)
        self.assertIn(".Rider(SPELL_DIVE_KNOCKDOWN)", self.script)

    def test_the_outright_kills(self):
        for name in ("SPELL_OVER_THE_EDGE", "SPELL_FEAST"):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_INSTAKILL)
                self.assertIn((spell["id"], LETHAL), self.scripts)

    def test_the_controls(self):
        for name, aura, duration, tune in (("SPELL_DEAFENED", AURA_MOD_SILENCE, hm.DEAFENED_MS, "kDeafenedMs"),
                                           ("SPELL_DIVE_KNOCKDOWN", AURA_MOD_STUN, hm.KNOCKDOWN_MS, "kKnockdownMs")):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], aura)
                self.assertEqual(spell["duration_ms"], duration)
                self.assertEqual(spell["dispel"], 0)
                self.assertEqual(self._tune(tune), str(duration))
        # Ruling 15: 2 s of loss of control without an answer at most; the silence is answered (do not cast).
        self.assertLessEqual(hm.KNOCKDOWN_MS, 2000)

    def test_the_bar_and_nothing_is_kickable(self):
        bar = self._spell("SPELL_SHRIEK_BAR")
        self.assertEqual(bar["cast_time_ms"], hm.SHRIEK_CAST_MS)
        self.assertEqual(self._tune("kShriekCastMs"), str(hm.SHRIEK_CAST_MS))
        self.assertIn("SPELL_SHRIEK_BAR, kBarCastFlags", self.script)
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)

    def test_fed_and_the_gaze_mirror(self):
        fed = self._spell("SPELL_FED")
        self.assertEqual(fed["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(fed["effect1"]), hm.FED_PCT)
        self.assertEqual(fed["raw_overrides"]["CumulativeAura"], hm.FED_MAX_STACKS)
        self.assertEqual(self._tune("kFedPct"), str(hm.FED_PCT))
        self.assertEqual(self._tune("kFedMaxStacks"), str(hm.FED_MAX_STACKS))
        mirror = self._spell("SPELL_GAZE_MIRROR")
        self.assertEqual(mirror["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(mirror["raw_overrides"]["CumulativeAura"], hm.GAZE_MAX)
        self.assertEqual(self._tune("kGazeMax"), str(hm.GAZE_MAX))
        for name in ("SPELL_MARK_HUNT", "SPELL_MARK_GAZE"):
            with self.subTest(spell=name):
                mark = self._spell(name)
                self.assertEqual(mark["effect1"]["apply_aura"], AURA_DUMMY)
                self.assertEqual(mark["duration_ms"], -1)
                self.assertEqual(mark["dispel"], 0)
        self.assertIn("spec.HolderAura(SPELL_MARK_GAZE);", self.script)

    def test_hard_mode_at_least_heroic(self):
        self.assertEqual(self._tune("kHealthPerPlayer"), "1055000")
        self.assertGreaterEqual(1055000, int(self._tune("kHeroicHealthPerPlayer", self.d10_logic)))
        self.assertGreater(int(self._tune("kSonHealthPerPlayer")),
                           int(self._tune("kHeroicSonHealthPerPlayer", self.d10_logic)))
        self.assertIn("RegisterHakkarHardMode(", self.script)
        self.assertIn("Tune::kHealthPerPlayer);", self.script)

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_SHRIEK_BAR": visuals.HK_SHRIEK, "SPELL_DIVE_LOOK": visuals.HK_DIVE,
                 "SPELL_NOXIOUS_FUMES": visuals.HK_FUMES, "SPELL_VENOM": visuals.HK_VENOM,
                 "SPELL_LACERATE": visuals.HK_LACERATE, "SPELL_OATH_RISE": visuals.HK_OATH,
                 "SPELL_PROWLER_BURST": visuals.HK_BURST, "SPELL_MARK_HUNT": visuals.SV_CAT_MARK_RED,
                 "SPELL_MARK_GAZE": visuals.SV_CAT_MARK_BLUE}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_lines_follow_d10s(self):
        groups = [int(g) for g in re.findall(r"^\(14834, (\d+), 0, ", self.sql, re.MULTILINE)]
        self.assertEqual(groups, list(range(14, 28)))
        self.assertIn("`GroupID` BETWEEN 14 AND 27", self.sql)
        self.assertIn("kLastText = TEXT_DEATH;", self.d10_logic)
        self.assertIn("TEXT_DEATH      = 13,", self.d10_logic)
        for loa, group in (("Hir\\'eek", 14), ("Hethiss", 15), ("Shadra", 16), ("Shirvallah", 17), ("Bethekk", 18)):
            with self.subTest(loa=loa):
                self.assertIn(f"(14834, {group}, 0, '{loa} is mine!', 14,", self.sql)
        for line in re.findall(r"^\(14834, \d+, 0, .*$", self.sql, re.MULTILINE):
            self.assertTrue(line.rstrip().endswith(", 3,"), line)        # TextRange 3 (Df-27)

    def test_the_chest_keeps_the_kit_contract(self):
        match = re.search(r"^\(301426, (\d+), (\d+), '([^']+)', '', '', '', ([\d.]+), ([^\n]+)", self.sql,
                          re.MULTILINE)
        self.assertIsNotNone(match)
        self.assertEqual(int(match.group(1)), 3)                           # GAMEOBJECT_TYPE_CHEST
        self.assertEqual(int(match.group(2)), visuals.GODI_LADDER_CHEST)   # the hand SQL spells the constant out
        data = [int(x) for x in re.findall(r"\d+", match.group(5))[:16]]
        self.assertEqual(data[0], 57)                                      # a stock open lock
        self.assertEqual(data[1], 0)                                       # lootId 0: the script fills it
        self.assertEqual(data[3], 1)                                       # consumable
        self.assertEqual(data[15], 1)                                      # groupLootRules
        self.assertIn("DELETE FROM `gameobject_template_addon` WHERE `entry` = 301426;", self.sql)
        self.assertNotIn("DELETE FROM `gameobject_template`", self.sql)


if __name__ == "__main__":
    unittest.main()
