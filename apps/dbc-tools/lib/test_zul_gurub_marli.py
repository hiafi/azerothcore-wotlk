"""
Zul'Gurub build WP-D3, High Priestess Mar'li: source/npcs/zul_gurub/marli.py (her binding, the Spawn of Mar'li's, the
Silk Cocoon 301420, the heroic adds 301421-301424 and the spells 215600-215623), the D3 rev (her texts, the stock eggs
made dressing, the adds' model info) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/
MarliLogic.h and boss_marli_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_marli.py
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

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "marli.py"
VISUALS_FILE = PACKAGE / "_visuals.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "MarliLogic.h"
SCRIPT = MDB / "boss_marli_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_1796343203042161016.sql"

FIRST = 215600
SLICE = range(215600, 215670)
NAMES = ("SPELL_SILK_WRAP", "SPELL_POISON_BOLT_VOLLEY", "SPELL_DRAIN_LIFE", "SPELL_DRAIN_LIFE_HEAL", "SPELL_ENLARGE",
         "SPELL_CORROSIVE_POISON", "SPELL_POISON_SHOCK", "SPELL_WEB_SPRAY", "SPELL_WEBBED", "SPELL_FEED",
         "SPELL_LATCHED", "SPELL_FEEDING", "SPELL_FULL_GROWN", "SPELL_BROOD_WAKES", "SPELL_HATCH",
         "SPELL_EGG_CARRIER", "SPELL_BROOD_VENOM", "SPELL_BURST", "SPELL_BURST_SMALL", "SPELL_LEAP", "SPELL_WEB_PULL",
         "SPELL_WEBBER_WRAP", "SPELL_MOTHER_FEED", "SPELL_MOTHER_FEED_HEAL")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
MARLI = 14510
SPAWN = 15041
UNITS = {"NPC_SILK_COCOON": (301420, "npc_marli_cocoon_rework"), "NPC_HATCHLING": (301421, "npc_marli_brood_rework"),
         "NPC_BROOD_WEBBER": (301422, "npc_marli_webber_rework"),
         "NPC_BROOD_BURSTER": (301423, "npc_marli_burster_rework"),
         "NPC_BROOD_LEAPER": (301424, "npc_marli_leaper_rework")}
# The stock rows she uses as they are (rule 22: a rescaled one is a copy in the slice, never declared here).
STOCK = {24084, 24085, 3391, 24099, 24300, 24109, 24110, 24111, 24112, 24086, 24088, 24081, 24082, 24083, 22911}

EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL, EFFECT_APPLY_AURA = 2, 10, 6
AURA_PERIODIC_DAMAGE, AURA_MOD_RESISTANCE_PCT, AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_MELEE_HASTE = 3, 101, 79, 138
DISPEL_POISON = 4
IGNORE_CASTER_MODIFIERS = 0x20000000
IS_CHANNELED = 0x4


def _literals(path: Path) -> SimpleNamespace:
    """A module's top-level literal constants (and the aliases of other names)."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    for node in tree.body:
        if isinstance(node, ast.Assign) and isinstance(node.value, ast.Name) and node.value.id in values:
            values[node.targets[0].id] = values[node.value.id]
    return SimpleNamespace(**values)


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
    """The effect's shown value (EffectBasePoints + 1 for DieSides 1, the kit's EffectShownValue)."""
    die = int(effect.get("die_sides", 1))
    return int(effect["base_points"]) + (1 if die >= 1 else (-1 if die <= -1 else 0))


ml = _literals(DT_FILE)
vis = _literals(VISUALS_FILE)


class MarliTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// S0's names for the frame")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ------------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d3_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")
        self.assertFalse(STOCK & self.all_spell_ids)

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)
        for name, (entry, script) in UNITS.items():
            with self.subTest(unit=name):
                self.assertRegex(self.logic, rf"{name}\s*=\s*{entry},")
                self.assertIn(entry, self.creatures)
                self.assertEqual(self.creatures[entry]["ScriptName"], script)
                self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.script)
                self.assertIn(entry, self.models)
        self.assertEqual((ml.SILK_COCOON, ml.HATCHLING, ml.BROOD_WEBBER, ml.BROOD_BURSTER, ml.BROOD_LEAPER),
                         tuple(e for e, _ in UNITS.values()))
        self.assertEqual(id_blocks.out_of_reservation(
            "zul_gurub", {"creature": [e for e, _ in UNITS.values()]}), [])
        # D3H keeps the top of the range
        self.assertTrue(all(e < 301427 for e, _ in UNITS.values()))

    def test_the_spell_scripts_are_registered(self):
        for name in ("spell_zg_marli_fight_only", "spell_zg_marli_drain_life", "spell_zg_marli_venom_rider"):
            self.assertIn(f"RegisterSpellScript({name});", self.script)
        self.assertIn((IDS["SPELL_DRAIN_LIFE"], "spell_zg_marli_drain_life"), self.scripts)
        for name in ("SPELL_POISON_BOLT_VOLLEY", "SPELL_BURST", "SPELL_BURST_SMALL"):
            self.assertIn((IDS[name], "spell_zg_marli_fight_only"), self.scripts)
        for name in ("SPELL_BURST", "SPELL_BURST_SMALL", "SPELL_LEAP"):
            self.assertIn((IDS[name], "spell_zg_marli_venom_rider"), self.scripts)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_her_binding_and_the_spawn(self):
        self.assertEqual(self.edits[MARLI]["ScriptName"], "boss_marli_rework")
        self.assertNotIn("flags_extra", self.edits[MARLI]["_update_columns"])
        self.assertNotIn("HealthModifier", self.edits[MARLI]["_update_columns"])
        self.assertEqual(self.edits[SPAWN]["ScriptName"], "npc_marli_brood_rework")
        self.assertEqual(self.edits[SPAWN]["speed_run"], 1.19)
        self.assertEqual(self._tune("kBroodRunRate"), "1.19f")
        self.assertEqual(self.creatures[301421]["speed_run"], 1.19)

    def test_the_cocoon_is_the_vehicle(self):
        c = self.creatures[ml.SILK_COCOON]
        self.assertEqual(c["VehicleId"], 531)
        self.assertEqual(vis.VEHICLE_COCOON, 531)
        self.assertRegex(self.logic, r"kVehicleCocoon = 531;")
        self.assertEqual(self.models[ml.SILK_COCOON]["CreatureDisplayID"], vis.DISPLAY_COCOON)
        self.assertEqual(self.models[ml.SILK_COCOON]["DisplayScale"], vis.COCOON_SCALE)
        self.assertEqual(c["DamageModifier"], 0.0)
        self.assertEqual(c["speed_walk"], 1.0)
        self.assertEqual(c["speed_run"], ml.DRAG_RUN_RATE)
        self.assertEqual(self._tune("kDragWalkRate"), "1.f")
        self.assertEqual(self._tune("kDragRunRate"), "0.45f")
        self.assertEqual(ml.DRAG_RUN_RATE, 0.45)
        self.assertEqual(self.creatures[ml.BROOD_BURSTER]["speed_run"], 0.5)
        self.assertEqual(self._tune("kBursterRunRate"), "0.5f")

    def test_flat_health_matches_the_header(self):
        for dt, cpp in (("COCOON_HEALTH", "kCocoonHealth"), ("HATCHLING_HEALTH", "kHatchlingHealth"),
                        ("WEBBER_HEALTH", "kWebberHealth"), ("BURSTER_HEALTH", "kBursterHealth"),
                        ("LEAPER_HEALTH", "kLeaperHealth")):
            self.assertEqual(int(self._tune(cpp)), getattr(ml, dt), dt)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_every_percent_matches_the_header(self):
        refflat = {"SPELL_POISON_BOLT_VOLLEY": ("kVolleyPct", 2000), "SPELL_FEED": ("kFeedPct", 500),
                   "SPELL_BURST": ("kBurstPct", 3000), "SPELL_BURST_SMALL": ("kBurstPct", 3000),
                   "SPELL_LEAP": ("kLeapPct", 1500), "SPELL_MOTHER_FEED": ("kMotherFeedPct", 2000)}
        for name, (tune, hundredths) in refflat.items():
            with self.subTest(spell=name):
                spell = self.spells[IDS[name]]
                self.assertEqual(int(float(self._tune(tune)[:-1]) * 100), hundredths)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertIn((IDS[name], "spell_dungeon_refflat_damage"), self.scripts)
                self.assertTrue(int(spell["raw_overrides"].get("AttributesEx3", 0)) & IGNORE_CASTER_MODIFIERS)
        # heroic feeding 20% (EffectMiscValueB)
        self.assertEqual(int(self.spells[IDS["SPELL_FEED"]]["raw_overrides"]["EffectMiscValueB_1"]), ml.FEED_HEROIC_PCT)
        self.assertEqual(ml.FEED_HEROIC_PCT, int(float(self._tune("kHeroicFeedPct")[:-1]) * 100))

    def test_the_periodic_percents(self):
        periodic = {"SPELL_DRAIN_LIFE": (1, ml.DRAIN_TICK_PCT, 1000), "SPELL_CORROSIVE_POISON": (1, 200, 3000),
                    "SPELL_BROOD_VENOM": (1, 500, 1000), "SPELL_POISON_BOLT_VOLLEY": (2, 300, 2000)}
        for name, (effect, hundredths, period) in periodic.items():
            with self.subTest(spell=name):
                e = self.spells[IDS[name]][f"effect{effect}"]
                self.assertEqual(e["apply_aura"], AURA_PERIODIC_DAMAGE)
                self.assertEqual(_shown(e), hundredths)
                self.assertEqual(int(e["amplitude"]), period)
                self.assertIn((IDS[name], "spell_dungeon_refflat_periodic"), self.scripts)
        # 20% over 30 s: 10 ticks of 2%; the Volley's 15% over 10 s: 5 ticks of 3%; 12% a second for 7 s
        self.assertEqual(ml.CORROSIVE_MS // ml.CORROSIVE_TICK_MS * ml.CORROSIVE_TICK_PCT, 2000)
        self.assertEqual(ml.VOLLEY_DOT_MS // ml.VOLLEY_DOT_TICK_MS * ml.VOLLEY_DOT_TICK_PCT, 1500)
        self.assertEqual(self._tune("kCorrosivePct"), "20.f")
        self.assertEqual(self._tune("kVolleyDotPct"), "15.f")
        self.assertEqual(self._tune("kDrainPct"), "12.f")
        armor = self.spells[IDS["SPELL_CORROSIVE_POISON"]]["effect2"]
        self.assertEqual(armor["apply_aura"], AURA_MOD_RESISTANCE_PCT)
        self.assertEqual(_shown(armor), -int(self._tune("kCorrosiveArmorPct")))
        stacks = {name: int(self.spells[IDS[name]]["raw_overrides"]["CumulativeAura"])
                  for name in ("SPELL_CORROSIVE_POISON", "SPELL_EGG_CARRIER")}
        self.assertEqual(stacks["SPELL_CORROSIVE_POISON"], int(self._tune("kCorrosiveMaxStacks")))
        self.assertEqual(stacks["SPELL_EGG_CARRIER"], int(self._tune("kEggCap")))

    def test_the_modifiers(self):
        fg = self.spells[IDS["SPELL_FULL_GROWN"]]
        self.assertEqual(fg["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(fg["effect1"]), int(self._tune("kFullGrownDamagePct")))
        self.assertEqual(fg["effect2"]["apply_aura"], AURA_MOD_MELEE_HASTE)
        self.assertEqual(_shown(fg["effect2"]), int(self._tune("kFullGrownHastePct")))
        self.assertEqual(_shown(self.spells[IDS["SPELL_BROOD_WAKES"]]["effect1"]),
                         int(self._tune("kEnrageDamagePct")))
        self.assertEqual(_shown(self.spells[IDS["SPELL_ENLARGE"]]["effect1"]), int(self._tune("kEnlargeDamagePct")))

    def test_the_kicks_and_dispels(self):
        drain = self.spells[IDS["SPELL_DRAIN_LIFE"]]
        self.assertTrue(int(drain["raw_overrides"]["AttributesEx"]) & IS_CHANNELED)
        self.assertEqual(int(drain["raw_overrides"]["ChannelInterruptFlags"]), 0x08)    # a kick, never movement (RB-12)
        self.assertEqual(int(drain["duration_ms"]), int(self._tune("kDrainMs")))
        self.assertEqual(int(self.spells[IDS["SPELL_ENLARGE"]]["cast_time_ms"]), int(self._tune("kEnlargeCastMs")))
        self.assertEqual(int(self.spells[IDS["SPELL_WEB_PULL"]]["cast_time_ms"]), int(self._tune("kWebPullCastMs")))
        self.assertEqual(int(self.spells[IDS["SPELL_WEBBER_WRAP"]]["duration_ms"]), int(self._tune("kWebberWrapMs")))
        # rule 20: the must-kick casts use schools her must-land hits do not (they are Nature and triggered)
        self.assertEqual(int(drain["school"]), 32)
        self.assertEqual(int(self.spells[IDS["SPELL_ENLARGE"]]["school"]), 64)
        self.assertEqual(int(self.spells[IDS["SPELL_POISON_BOLT_VOLLEY"]]["dispel"]), DISPEL_POISON)
        self.assertEqual(int(self.spells[IDS["SPELL_BROOD_VENOM"]]["dispel"]), DISPEL_POISON)
        for name in ("SPELL_CORROSIVE_POISON", "SPELL_SILK_WRAP", "SPELL_EGG_CARRIER"):
            self.assertEqual(int(self.spells[IDS[name]]["dispel"]), 0, name)
        self.assertIn("SPELL_DRAIN_LIFE, 3", self.script)
        self.assertIn("SPELL_ENLARGE, 2", self.script)

    def test_every_spell_has_a_range(self):
        # mem dbc-null-range: a row with no range gets near zero range and triggered casts fail silently
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertIsNotNone(spell.get("range_yards"))

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        for group, text in ((5, "%s wraps $n in silk!"), (6, "The egg field stirs!"),
                            (7, "%s turns to feed on $n!"), (8, "$n is given to the brood!"),
                            (9, "The whole brood wakes!")):
            self.assertRegex(self.sql, rf"\(14510, {group}, 0, '{re.escape(text)}', 41, 0, 100, 0, 0, 0, 0, 3,")
        self.assertRegex(self.logic, r"EMOTE_WRAP\s*= 5,")
        self.assertRegex(self.logic, r"EMOTE_BROOD_WAKES\s*= 9,")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 14510 AND `GroupID` BETWEEN 5 AND 9;",
                      self.sql)
        self.assertIn("UPDATE `gameobject_template_addon` SET `flags` = `flags` | 16 WHERE `entry` = 179985;",
                      self.sql)
        for display in (vis.DISPLAY_WEBBER, vis.DISPLAY_LEAPER):
            self.assertRegex(self.sql, rf"\({display}, [0-9.]+, [0-9.]+, [0-2], 0, 0\)")
        self.assertNotIn("flags_extra", self.sql)


if __name__ == "__main__":
    unittest.main()
