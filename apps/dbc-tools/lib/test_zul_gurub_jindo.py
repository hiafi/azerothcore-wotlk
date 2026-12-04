"""
Zul'Gurub build WP-D9, Jin'do the Hexxer: source/npcs/zul_gurub/jindo.py (his binding behind the wave switch, the
creatures 301481-301486, the spells 216120-216142, the Delusions item), source/items.csv (the item's Item.dbc row),
data/sql/updates/pending_db_world/rev_jindo_zul_gurub.sql (his texts, the item_template row, the stock trolls' spawns,
the Withered Mistress patrol) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/JindoLogic.h
and boss_jindo_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_jindo.py
"""

from __future__ import annotations

import ast
import csv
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
DT_FILE = PACKAGE / "jindo.py"
ITEMS_CSV = TOOL_ROOT / "source" / "items.csv"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "JindoLogic.h"
SCRIPT = MDB / "boss_jindo_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_jindo_zul_gurub.sql"

FIRST, COUNT = 216120, 23
SLICE = range(216120, 216190)
JINDO = 11380
CREATURES = range(301481, 301487)
ITEM = 70630
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_HEAL = 2, 3, 6, 10
AURA_DUMMY, AURA_MOD_CHARM, AURA_INVIS, AURA_INVIS_DETECT, AURA_TRANSFORM = 4, 6, 18, 19, 56
AURA_PACIFY_SILENCE, AURA_SCALE, AURA_DAMAGE_DONE = 60, 61, 79
SCHOOL_SHADOW, SCHOOL_NATURE = 32, 8
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
NO_AURA_CANCEL, IS_CHANNELED = 0x80000000, 0x4
RESOLVE, REFFLAT = "spell_boss_mechanics_resolve", "spell_dungeon_refflat_damage"


def _dt_constants() -> SimpleNamespace:
    """jindo.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


jd = _dt_constants()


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


class JindoTest(unittest.TestCase):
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
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}
        npcs = re.findall(r"(NPC_[A-Z_]+)\s*=\s*kCreatureRange\.first \+ (\d+),", cls.logic)
        cls.npcs = {name: 301481 + int(off) for name, off in npcs}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(jd, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)
        self.assertEqual(common.SPELL_SLICES["jindo"], (SLICE.start, SLICE.stop - 1))

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(jd, name), spell_id)
        self.assertEqual(len(self.npcs), len(CREATURES))
        for name, entry in self.npcs.items():
            with self.subTest(creature=name):
                self.assertEqual(getattr(jd, name), entry)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": list(CREATURES)}), [])
        self.assertEqual(common.CREATURE_RANGES["jindo"][0], CREATURES.start)
        self.assertIn(f"kItemDelusions = {ITEM};", self.logic)
        self.assertEqual(jd.ITEM_DELUSIONS, ITEM)

    # --- the boss and the creatures -----------------------------------------------------------------------------------

    def test_jindo_is_bound_only_with_wave_2(self):
        edit = self.edits.get(JINDO)
        if common.BIND_WAVE_2:
            self.assertEqual(edit["ScriptName"], "boss_jindo_rework")
            self.assertEqual(edit["AIName"], "")
            self.assertNotIn("flags_extra", edit)               # s7 #1 B: INSTANCE_BIND stays
        else:
            self.assertIsNone(edit, "wave 2 binds in W2-SETUP")
        self.assertIn("if (kWave2Bound)\n        RegisterDungeonReworkCreatureAI(boss_jindo_rework,", self.script)
        self.assertIn("kHealthPerPlayer = 310000;", self.logic)
        self.assertIn("kHeroicHealthPerPlayer = 375000;", self.logic)

    def test_the_creatures(self):
        expect = {
            jd.NPC_SHADE: ("Shade of Jin'do", visuals.DISPLAY_SHADE, jd.SCRIPT_SHADE, 28),
            jd.NPC_WARD: ("Powerful Healing Ward", visuals.DISPLAY_WARD, jd.SCRIPT_WARD, 28),
            jd.NPC_TROLL: ("Sacrificed Troll", visuals.DISPLAY_SACRIFICED_TROLL, jd.SCRIPT_TROLL, 28),
        }
        for entry, (name, display, script, faction) in expect.items():
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(int(row["faction"]), faction)
                self.assertEqual(int(row["lootid"]), 0)
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)
                self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.script)
        self.assertEqual(float(self.creatures[jd.NPC_TROLL]["DamageModifier"]), jd.TROLL_DAMAGE_MODIFIER)
        # One ward entry for the real ward and the false: the name and the look never tell them apart.
        self.assertNotIn("False", self.creatures[jd.NPC_WARD]["name"])
        for entry, display in ((jd.NPC_TOTEM, visuals.DISPLAY_BRAIN_WASH_TOTEM),
                               (jd.NPC_GLOW, visuals.DISPLAY_INVISIBLE_STALKER),
                               (jd.NPC_PIT_STALKER, visuals.DISPLAY_INVISIBLE_STALKER)):
            with self.subTest(helper=entry):
                row = self.creatures[entry]
                self.assertTrue(int(row["unit_flags"]) & 0x02000000)    # not selectable (the totem: ruling 125)
                self.assertTrue(int(row["unit_flags"]) & 0x2)           # not attackable
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)

    # --- JD1 the Delusions and its item -------------------------------------------------------------------------------

    def test_the_curse_detects_what_the_unseen_hides(self):
        curse = self._spell("SPELL_DELUSIONS")
        unseen = self._spell("SPELL_UNSEEN")
        self.assertEqual(curse["effect2"]["apply_aura"], AURA_INVIS_DETECT)
        self.assertEqual(unseen["effect1"]["apply_aura"], AURA_INVIS)
        self.assertEqual(curse["effect2"]["misc_value"], 2)         # stock 24306 / 24307's type
        self.assertEqual(unseen["effect1"]["misc_value"], curse["effect2"]["misc_value"])
        self.assertGreaterEqual(_shown(curse["effect2"]), _shown(unseen["effect1"]))
        self.assertEqual(unseen["duration_ms"], -1)                  # permanent: an unseen creature can still fight
        self.assertEqual(curse["duration_ms"], -1)
        self.assertEqual(curse["dispel"], 0)
        self.assertTrue(curse["attributes"] & NO_AURA_CANCEL)
        self.assertEqual(curse["raw_overrides"]["SpellVisualID_1"], visuals.JD_DELUSIONS)

    def test_the_pass_is_the_items_use(self):
        p = self._spell("SPELL_PASS")
        self.assertEqual(p["effect1"]["type"], EFFECT_DUMMY)
        self.assertEqual(p["effect1"]["implicit_target_a"], 21)     # a friendly player
        self.assertEqual(p["raw_overrides"]["CasterAuraSpell"], jd.SPELL_DELUSIONS)
        self.assertEqual(p["range_yards"], jd.PASS_RANGE)
        self.assertEqual(self._tune("kPassRangeYd"), "30.f")
        self.assertIn((p["id"], jd.SCRIPT_PASS), self.scripts)
        self.assertIn(f"RegisterSpellScript({jd.SCRIPT_PASS});", self.script)
        self.assertEqual(p["raw_overrides"]["SpellVisualID_1"], visuals.JD_PASS)

    def test_the_item_agrees_in_three_places(self):
        item = jd.DELUSIONS_ITEM
        self.assertEqual(item["spell"], jd.SPELL_PASS)
        self.assertEqual(item["map"], 309)
        with open(ITEMS_CSV, newline="", encoding="utf-8") as f:
            rows = {int(r["id"]): r for r in csv.DictReader(f)}
        row = rows[ITEM]
        self.assertEqual((int(row["class_id"]), int(row["subclass_id"]), int(row["material"]),
                          int(row["display_info_id"]), int(row["inventory_type"]), int(row["sheathe_type"])),
                         (item["class"], item["subclass"], item["material"], item["display"],
                          item["inventory_type"], item["sheath"]))
        name = item["name"].replace("'", "\\'")
        description = item["description"].replace("'", "\\'")
        self.assertIn(f"({ITEM}, {item['class']}, {item['subclass']}, -1, '{name}', {item['display']}, 1, 0, 1, 0, 0, "
                      f"{item['inventory_type']}, -1, -1, 60, 0, 1, 1, {item['spell']}, 0, 0, 0, -1, 0, -1, 1,",
                      self.sql)
        self.assertIn(f"'{description}', {item['material']}, {item['sheath']}, {item['map']}, 0)", self.sql)
        # The item block's hand-picked part, never the minted range (71000+).
        self.assertTrue(70000 <= ITEM < 71000)

    def test_the_burn_is_a_custom_value(self):
        burn = self._spell("SPELL_BURN")
        self.assertEqual(burn["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(burn["school"], SCHOOL_SHADOW)
        self.assertNotIn((burn["id"], REFFLAT), self.scripts)
        self.assertTrue(burn["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        self.assertIn("CastCustomSpell(SPELL_BURN, SPELLVALUE_BASE_POINT0", self.script)
        self.assertEqual(self._tune("kBurnStartPct"), "3")
        self.assertEqual(self._tune("kBurnStepPct"), "1")
        self.assertEqual(self._tune("kBurnHeroicStepPct"), "2")

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        pct = {"SPELL_SHADOW_SHOCK": (jd.SHADOW_SHOCK_HUNDREDTHS, 0, "kShadowShockPct", None),
               "SPELL_BLOOD_RITUAL": (jd.RITUAL_HUNDREDTHS, jd.RITUAL_HEROIC_HUNDREDTHS, "kRitualPct",
                                      "kRitualHeroicPct")}
        for name, (normal, heroic, tune, heroic_tune) in pct.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), normal)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune), f"{normal // 100}.f")
                if heroic:
                    self.assertEqual(raw["EffectMiscValueB_1"], heroic)
                    self.assertEqual(self._tune(heroic_tune), f"{heroic // 100}.f")
                else:
                    self.assertNotIn("EffectMiscValueB_1", raw)

    def test_registry_hits_are_resolve_copies(self):
        for name, school, tune, tune_h in (("SPELL_WARD_BURST_HIT", SCHOOL_NATURE, "kWardBurstPct",
                                            "kWardBurstHeroicPct"),
                                           ("SPELL_WHAMMY_HIT", SCHOOL_SHADOW, "kWhammyPct", "kWhammyHeroicPct")):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], school)
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)
        self.assertEqual(self._tune("kWardBurstPct"), "30.f")
        self.assertEqual(self._tune("kWardBurstHeroicPct"), "60.f")
        self.assertEqual(self._tune("kWhammyPct"), "40.f")
        self.assertEqual(self._tune("kWhammyHeroicPct"), "60.f")
        self.assertIn(".Rider(SPELL_SHRUNK)", self.script)

    def test_the_ward_heal_is_his_health(self):
        heal = self._spell("SPELL_WARD_HEAL")
        self.assertEqual(heal["effect1"]["type"], EFFECT_HEAL)
        self.assertIn("CastCustomSpell(SPELL_WARD_HEAL, SPELLVALUE_BASE_POINT0", self.script)
        self.assertEqual(self._tune("kWardHealPct"), "1")
        self.assertEqual(self._tune("kWardHeroicHealPct"), "2")
        self.assertEqual(self._tune("kWardHealEveryMs"), "3000")

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                self.assertEqual(spell["cast_time_ms"], 0)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_hex_is_a_frog_until_the_pass(self):
        hex_ = self._spell("SPELL_HEX")
        self.assertEqual(hex_["effect1"]["apply_aura"], AURA_TRANSFORM)
        self.assertEqual(hex_["effect1"]["misc_value"], 7552)       # stock Hex 17172's Island Frog
        self.assertEqual(hex_["effect2"]["apply_aura"], AURA_PACIFY_SILENCE)
        self.assertEqual(hex_["duration_ms"], -1)
        self.assertEqual(hex_["dispel"], 0)
        self.assertEqual(hex_["mechanic"], 0)
        self.assertEqual(hex_["raw_overrides"]["SpellVisualID_1"], visuals.JD_HEX)
        self.assertIn("d.tauntSwaps.emplace_back(kEntry, SPELL_HEX, uint8(0));", self.script)
        self.assertIn("Mechanic::TauntSwapNow(me)", self.script)
        self.assertIn("p->RemoveAurasDueToSpell(SPELL_HEX);", self.script)

    def test_the_brain_wash_is_a_lasting_charm(self):
        bw = self._spell("SPELL_BRAIN_WASH")
        self.assertEqual(bw["effect1"]["apply_aura"], AURA_MOD_CHARM)
        self.assertEqual(bw["duration_ms"], -1)
        self.assertEqual(bw["dispel"], 0)
        self.assertFalse(bw["raw_overrides"].get("AttributesEx", 0) & IS_CHANNELED)
        self.assertIn("d.hostilePlayerAuras = { SPELL_BRAIN_WASH };", self.script)
        self.assertIn("TargetEntry::HostilePlayers(-1)", self.script)
        self.assertEqual(self._tune("kBrainWashFromMs"), "300000")
        self.assertEqual(self._tune("kBrainWashEveryMs"), "20000")
        self.assertEqual(self._tune("kBrainWashHeroicEveryMs"), "15000")

    def test_shrunk(self):
        s = self._spell("SPELL_SHRUNK")
        self.assertEqual(s["effect1"]["apply_aura"], AURA_DAMAGE_DONE)
        self.assertEqual(_shown(s["effect1"]), -jd.SHRUNK_PCT)
        self.assertEqual(s["effect1"]["misc_value"], 127)
        self.assertEqual(s["effect2"]["apply_aura"], AURA_SCALE)
        self.assertEqual(s["duration_ms"], jd.SHRUNK_MS)
        self.assertEqual(self._tune("kShrunkMs"), str(jd.SHRUNK_MS))
        self.assertEqual(self._tune("kShrunkPct"), str(jd.SHRUNK_PCT))

    def test_the_swell_outlasts_its_wait(self):
        swell = self._spell("SPELL_WARD_SWELL")
        self.assertEqual(swell["effect1"]["apply_aura"], AURA_SCALE)
        self.assertEqual(self._tune("kWardSwellMs"), str(jd.SWELL_MS))
        self.assertGreater(swell["duration_ms"], jd.SWELL_MS)         # rule 31

    def test_the_ritual_beam_is_a_channel(self):
        beam = self._spell("SPELL_RITUAL_BEAM")
        self.assertTrue(beam["raw_overrides"]["AttributesEx"] & IS_CHANNELED)
        self.assertEqual(beam["raw_overrides"]["ChannelInterruptFlags"], 0)
        self.assertEqual(beam["raw_overrides"]["SpellVisualID_1"], visuals.JD_RITUAL)

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_SHOWN_LOOK": visuals.JD_SHOWN, "SPELL_SHADOW_SHOCK": visuals.JD_SHOCK,
                 "SPELL_WARD_PLANT_LOOK": visuals.JD_WARD_CAST, "SPELL_WARD_HEAL": visuals.JD_WARD_HEAL,
                 "SPELL_WARD_GLOW": visuals.JD_WARD_GLOW, "SPELL_WARD_BURST_HIT": visuals.JD_WARD_BURST,
                 "SPELL_WARD_BURST_LOOK": visuals.JD_WARD_BURST, "SPELL_WARD_SHUFFLE_LOOK": visuals.JD_VANISH,
                 "SPELL_BANISH_LOOK": visuals.JD_BANISH, "SPELL_VANISH_LOOK": visuals.JD_VANISH,
                 "SPELL_WHAMMY_HIT": visuals.JD_WHAMMY, "SPELL_SHRUNK": visuals.JD_SHRUNK,
                 "SPELL_BRAIN_WASH": visuals.JD_CHARM, "SPELL_BRAIN_WASH_LOOK": visuals.JD_BRAIN_WASH,
                 "SPELL_TOTEM_LOOK": visuals.JD_TOTEM}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        groups = {"TEXT_PULL": 2, "TEXT_PASS": 3, "TEXT_SHADES": 4, "TEXT_WARDS": 5, "TEXT_HEX": 6,
                  "TEXT_VOLUNTEERS": 7, "TEXT_FINALE": 8, "TEXT_SHOWN": 9, "TEXT_BRAIN_WASH": 10, "TEXT_DEATH": 11,
                  "TEXT_WARDS_HEROIC": 12}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertRegex(self.logic, rf"\b{name}\s*= {group},")
                self.assertRegex(self.sql, rf"\(11380, {group}, 0, '([^']|\\')+', (14|41), 0, 100, 0, 0, \d+, \d+, 3,")
        self.assertIn("8425, 10449, 3", self.sql)       # the stock pull line's sound and broadcast text
        self.assertIn("`GroupID` BETWEEN 2 AND 12", self.sql)
        self.assertNotRegex(self.sql, r"`GroupID` (=|IN|BETWEEN) *\(?(0|1)\b")

    def test_the_rev_spawns(self):
        # JD5: the ten stock trolls go (one rises per volunteer).
        self.assertIn("DELETE FROM `creature` WHERE `id` = 14826 AND `guid` BETWEEN 49078 AND 49087;", self.sql)
        self.assertIn("kStockTrollFirstGuid = 49078;", self.logic)
        self.assertIn("kStockTrollLastGuid = 49087;", self.logic)
        # Section 7 #21 A: the Withered Mistress stands at her first point.
        self.assertIn("UPDATE `creature` SET `MovementType` = 0 WHERE `guid` = 49359 AND `id` = 14825;", self.sql)
        self.assertIn("UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 49359;", self.sql)
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` = 493590;", self.sql)
        # Section 7 #21 A: the pit's landing copies the stock target at z 78.
        self.assertIn("kPitLanding{ -11582.9f, -1251.15f, 78.f,", self.logic)


if __name__ == "__main__":
    unittest.main()
