"""
Zul'Gurub build WP-D7, Gahz'ranka: source/npcs/zul_gurub/gahzranka.py (his binding and the lure's, wave 2; the ice
block and look stalker 301467-301468; the spells 215970-215987), data/sql/updates/pending_db_world/
rev_gahzranka_zul_gurub.sql (his texts, the 17 stock spawns off the bank, s7 #15 A) and the C++ they must agree with
(modules/mod-dungeon-bosses src/ZulGurub/GahzrankaLogic.h and boss_gahzranka_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_gahzranka.py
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
DT_FILE = PACKAGE / "gahzranka.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "GahzrankaLogic.h"
SCRIPT = MDB / "boss_gahzranka_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_gahzranka_zul_gurub.sql"

FIRST, COUNT = 215970, 18
SLICE = range(215970, 216040)
GAHZRANKA, ICE_BLOCK, WATER = 15114, 301467, 301468
LURE = 24325
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_MOD_STUN, AURA_MOD_DECREASE_SPEED = 3, 4, 12, 33
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_DAMAGE_PERCENT_TAKEN = 79, 87
SCHOOL_NORMAL, SCHOOL_FROST = 1, 16
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
RESOLVE, REFFLAT, REFFLAT_PERIODIC = "spell_boss_mechanics_resolve", "spell_dungeon_refflat_damage", \
    "spell_dungeon_refflat_periodic"
REFFLAT_HITS = {"SPELL_COLD_SNAP_HIT": "COLD_SNAP", "SPELL_FROST_BREATH_TANK": "BREATH", "SPELL_SLAM": "SLAM",
                "SPELL_RIPTIDE": "RIPTIDE"}
RESOLVES = ("SPELL_GEYSER_HIT", "SPELL_FROST_BREATH_HIT")
# The 17 stock spawns on the bank (s7 #15 A; SELECT 2026-12-03): 12 on the bowl floor, 3 on the ring ledge, 2
# crocolisks.
BANK_GUIDS = (49656, 49658, 49659, 49662, 49663, 49664, 49665, 49669, 49676, 49706, 49709, 51421, 51422, 51423, 51427,
              51428, 51429)
# R-W2-A m4: the elites at the arena's edge (SELECT 2026-12-04): Berserker 49677 west, the crocolisk pack north-east.
EDGE_GUIDS = (49677, 91513, 91514, 91515, 91516, 91517)
# The pre-clear trash kept beside the arena (STAGE-D7 Q10).
KEPT_GUIDS = (49657, 49660, 49661, 49707, 49708)


def _dt_constants() -> SimpleNamespace:
    """gahzranka.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


gz = _dt_constants()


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


class GahzrankaTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}
        cls.removals = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.script_removals}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(gz, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)
        self.assertEqual(common.SPELL_SLICES["gahzranka"], (SLICE.start, SLICE.stop - 1))

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(gz, name), spell_id)
        self.assertIn("NPC_ICE_BLOCK   = kCreatureRange.first + 0,", self.logic)
        self.assertIn("NPC_WATER       = kCreatureRange.first + 1,", self.logic)
        self.assertEqual((gz.NPC_ICE_BLOCK, gz.NPC_WATER), (ICE_BLOCK, WATER))
        self.assertEqual(common.CREATURE_RANGES["gahzranka"][0], ICE_BLOCK)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [ICE_BLOCK, WATER]}), [])
        self.assertIn(f"kStockLureSpell = {LURE};", self.logic)

    # --- the boss and the lure (wave 2) -------------------------------------------------------------------------------

    def test_he_and_the_lure_bind_only_with_wave_2(self):
        edit = self.edits.get(GAHZRANKA)
        lure_new = (LURE, gz.SCRIPT_LURE)
        lure_stock = (LURE, gz.SCRIPT_LURE_STOCK)
        if common.BIND_WAVE_2:
            self.assertEqual(edit["ScriptName"], gz.SCRIPT_BOSS)
            self.assertEqual(edit["AIName"], "")
            self.assertNotIn("flags_extra", edit)         # s7 #1 B: INSTANCE_BIND stays
            self.assertNotIn("HealthModifier", edit)
            self.assertIn(lure_new, self.scripts)
            self.assertIn(lure_stock, self.removals)
        else:
            self.assertIsNone(edit, "a wave 2 boss stays stock until its wave")
            self.assertNotIn(lure_new, self.scripts)
            self.assertNotIn(lure_stock, self.removals)
        # The C++ registers both only behind the switch (no script name waits unbound at boot).
        self.assertIn("if (kWave2Bound)\n        RegisterDungeonReworkCreatureAI(boss_gahzranka_rework,", self.script)
        self.assertIn("if (kWave2Bound)\n        RegisterSpellScript(spell_zg_pagles_point_cast);", self.script)
        self.assertIn(f"class {gz.SCRIPT_LURE} : public SpellScript", self.script)
        self.assertIn(f"kHealthPerPlayer = {335000};", self.logic)
        self.assertIn(f"kHeroicHealthPerPlayer = {385000};", self.logic)

    def test_no_spell_of_the_slice_waits_on_an_unbound_script(self):
        own = {name for (spell_id, name) in self.scripts if spell_id in SLICE}
        self.assertLessEqual(own, {RESOLVE, REFFLAT, REFFLAT_PERIODIC})

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_ice_block(self):
        row = self.creatures[ICE_BLOCK]
        self.assertEqual(row["name"], "Ice Block")
        self.assertEqual(row["AIName"], "NullCreatureAI")
        self.assertEqual(row["ScriptName"], "")
        self.assertEqual(int(row["faction"]), 28)
        self.assertEqual(float(row["DamageModifier"]), 0.0)
        self.assertEqual(int(row["RegenHealth"]), 0)
        self.assertEqual(int(row["lootid"]), 0)
        self.assertFalse(int(row.get("unit_flags", 0)) & 0x02000000)       # selectable: the raid breaks it
        model = self.models[ICE_BLOCK]
        self.assertEqual(model["CreatureDisplayID"], visuals.DISPLAY_ICE_TOMB)
        self.assertEqual(float(model["DisplayScale"]), visuals.ICE_TOMB_SCALE)
        self.assertIn("kIceBlockHealth = 10000;", self.logic)
        self.assertIn("kHeroicIceBlockHealth = 15000;", self.logic)

    def test_the_look_stalker(self):
        row = self.creatures[WATER]
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)    # not selectable
        self.assertEqual(int(row["faction"]), 14)
        self.assertEqual(self.models[WATER]["CreatureDisplayID"], visuals.DISPLAY_INVISIBLE_STALKER)
        # The discs the script dresses it in are the visuals constants.
        self.assertIn(f"kDisplayPuddleDisc = {visuals.DISPLAY_PUDDLE_DISC};", self.logic)
        self.assertIn(f"kDisplayIceDisc = {visuals.DISPLAY_ICE_DISC};", self.logic)
        self.assertIn(f"kDiscQuadRadius = {visuals.DISC_QUAD_RADIUS}f;", self.logic)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        tune = {"COLD_SNAP": "kColdSnapPct", "BREATH": "kBreathPct", "SLAM": "kSlamPct", "RIPTIDE": "kRiptidePct"}
        for name, key in REFFLAT_HITS.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                hundredths = getattr(gz, f"{key}_HUNDREDTHS")
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune[key]), f"{hundredths // 100}.f")
                heroic = getattr(gz, f"{key}_HEROIC_HUNDREDTHS", 0)
                if heroic:
                    self.assertEqual(raw["EffectMiscValueB_1"], heroic)
                    self.assertEqual(self._tune(f"kHeroic{tune[key][1:]}"), f"{heroic // 100}.f")
        self.assertEqual(self._spell("SPELL_SLAM")["school"], SCHOOL_NORMAL)

    def test_registry_hits_are_resolve_copies(self):
        for name in RESOLVES:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], SCHOOL_FROST)
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)
        self.assertEqual(self._tune("kGeyserPct"), "30.f")
        self.assertEqual(self._tune("kHeroicGeyserPct"), "50.f")
        self.assertEqual(self._tune("kHeroicBreathPct"), "60.f")

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        for name, ms, tune in (("SPELL_FROST_BREATH_BAR", gz.BREATH_CAST_MS, "kBreathCastMs"),
                               ("SPELL_COLD_SNAP_BAR", gz.COLD_SNAP_CAST_MS, "kColdSnapCastMs")):
            with self.subTest(bar=name):
                bar = self._spell(name)
                self.assertEqual(bar["cast_time_ms"], ms)
                self.assertEqual(self._tune(tune), str(ms))
                self.assertIn(f"{name}, kBarCastFlags", self.script)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_drenched_and_flooded(self):
        drenched = self._spell("SPELL_DRENCHED")
        self.assertEqual(drenched["dispel"], 0)
        self.assertEqual(drenched["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(drenched["duration_ms"], gz.DRENCHED_MS)
        self.assertEqual(gz.DRENCHED_MS, int(self._tune("kDrenchedAfterMs")) + int(self._tune("kBeatMs")))
        flooded = self._spell("SPELL_FLOODED")
        self.assertEqual(flooded["effect1"]["apply_aura"], AURA_MOD_DECREASE_SPEED)
        self.assertEqual(_shown(flooded["effect1"]), -gz.FLOODED_SLOW_PCT)
        self.assertEqual(self._tune("kFloodSlowPct"), f"{gz.FLOODED_SLOW_PCT}.f")
        self.assertGreater(flooded["duration_ms"], int(self._tune("kBeatMs")))

    def test_frozen_is_magic_and_ticks(self):
        for name, ms, hundredths, pct in (("SPELL_FROZEN", gz.FROZEN_MS, gz.FROZEN_TICK_HUNDREDTHS, "kFrozenTickPct"),
                                          ("SPELL_FROZEN_HEROIC", -1, gz.FROZEN_HEROIC_TICK_HUNDREDTHS,
                                           "kHeroicFrozenTickPct")):
            with self.subTest(spell=name):
                frozen = self._spell(name)
                self.assertEqual(frozen["dispel"], 1)
                self.assertEqual(frozen["mechanic"], 0)          # a stun break does not free the player
                self.assertEqual(frozen["duration_ms"], ms)
                self.assertEqual(frozen["effect1"]["apply_aura"], AURA_MOD_STUN)
                self.assertEqual(frozen["effect2"]["apply_aura"], AURA_PERIODIC_DAMAGE)
                self.assertEqual(frozen["effect2"]["amplitude"], 1000)
                self.assertEqual(_shown(frozen["effect2"]), hundredths)
                self.assertIn((frozen["id"], REFFLAT_PERIODIC), self.scripts)
                self.assertEqual(self._tune(pct), f"{hundredths // 100}.f")
        self.assertEqual(self._tune("kFrozenMs"), str(gz.FROZEN_MS))
        self.assertIn("DispelEntry(SPELL_FROZEN, 3, true)", self.script)
        self.assertIn("DispelEntry(SPELL_FROZEN_HEROIC, 3, true)", self.script)

    def test_frost_breath_slow_and_frostbite(self):
        slow = self._spell("SPELL_FROST_BREATH_SLOW")
        self.assertEqual(_shown(slow["effect1"]), -gz.BREATH_SLOW_PCT)
        self.assertEqual(slow["duration_ms"], gz.BREATH_SLOW_MS)
        self.assertEqual(self._tune("kBreathSlowMs"), str(gz.BREATH_SLOW_MS))
        bite = self._spell("SPELL_FROSTBITE")
        self.assertEqual(bite["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(bite["effect1"]["misc_value"], SCHOOL_FROST)
        self.assertEqual(_shown(bite["effect1"]), gz.FROSTBITE_PCT)
        self.assertEqual(bite["duration_ms"], gz.FROSTBITE_MS)
        self.assertEqual(self._tune("kFrostbiteMs"), str(gz.FROSTBITE_MS))
        self.assertEqual(self._tune("kFrostbitePct"), f"{gz.FROSTBITE_PCT}.f")
        self.assertIn("d.tauntSwaps.emplace_back(kEntry, uint32(SPELL_FROSTBITE), uint8(1));", self.script)

    def test_the_hard_enrage(self):
        enrage = self._spell("SPELL_HARD_ENRAGE")
        self.assertEqual(enrage["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(enrage["effect1"]), gz.ENRAGE_PCT)
        self.assertEqual(enrage["effect1"]["misc_value"], 127)
        self.assertEqual(self._tune("kEnragePct"), f"{gz.ENRAGE_PCT}.f")
        self.assertEqual(self._tune("kEnrageMs"), "390000")

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_GEYSER_LOOK": visuals.GZ_GEYSER, "SPELL_COLD_SNAP_BAR": visuals.GZ_COLD_SNAP,
                 "SPELL_FROST_BREATH_BAR": visuals.GZ_BREATH, "SPELL_FROSTBITE": visuals.GZ_FROSTBITE,
                 "SPELL_SLAM": visuals.GZ_SLAM, "SPELL_RIPTIDE": visuals.GZ_RIPTIDE, "SPELL_SPLASH": visuals.GZ_LURE,
                 "SPELL_UNDERTOW": visuals.GZ_UNDERTOW}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_clears_the_bank(self):
        guids = ", ".join(str(g) for g in BANK_GUIDS)
        flat = re.sub(r"\s+", " ", self.sql)
        self.assertIn(f"DELETE FROM `creature_addon` WHERE `guid` IN ({guids});", flat)
        self.assertIn("DELETE FROM `creature` WHERE `id` IN (11340, 11352, 11357, 11359, 11389, 11830, 15043) AND "
                      f"`guid` IN ({guids});", flat)
        self.assertIn("DELETE FROM `creature_formations` WHERE `leaderGUID` IN (49663, 51421, 51427);", flat)
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` IN (496630, 514210, 514270);", flat)
        self.assertNotIn("49678", self.sql)        # Hakkar stays
        edge = ", ".join(str(g) for g in EDGE_GUIDS)
        self.assertIn(f"DELETE FROM `creature_addon` WHERE `guid` IN ({edge});", flat)
        self.assertIn(f"DELETE FROM `creature` WHERE `id` IN (11352, 15043) AND `guid` IN ({edge});", flat)
        for guid in KEPT_GUIDS:
            with self.subTest(kept=guid):
                self.assertNotIn(str(guid), re.sub(r"--[^\n]*", "", self.sql))
        self.assertNotIn("51403", self.sql)        # his deck pack stays

    def test_the_rev_texts(self):
        groups = {"TEXT_PULL": 0, "TEXT_TIDE_RISES": 1, "TEXT_COLD_SNAP": 2, "TEXT_EBB": 3, "TEXT_WHOLE_SHORE": 4,
                  "TEXT_TIDE_KEEPS": 5, "TEXT_HARD_ENRAGE": 6}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertIn(f"{name}{' ' * (20 - len(name))}= {group},", self.logic)
                self.assertRegex(self.sql, rf"\(15114, {group}, 0, '[^']+(''[^']*)*', 41, 0, 100, 0, 0, 0, 0, 3,\s")
        self.assertIn("`GroupID` BETWEEN 0 AND 6", self.sql)


if __name__ == "__main__":
    unittest.main()
