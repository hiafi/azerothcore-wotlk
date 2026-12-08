"""
Dire Maul build WP-D4, Alzzin the Wildshaper: source/npcs/dire_maul/alzzin.py against its C++ (modules/
mod-dungeon-bosses src/DireMaul/AlzzinLogic.h, boss_alzzin_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Alzzin's slice (217430-217453 of 217430-217499) and AlzzinLogic.h names the same ids and count;
    the stock spells he copies (Dire Wolf Form 22660, Tree Form 22688, Wither 22662, Enervate 22661, Mangle 22689,
    Wild Regeneration 7948, Vicious Bite 19319) are never declared;
  - the bars are the header's lengths (Wither and the Heir not kickable, Enervate kickable); the registry hits are
    resolve copies; the DoTs are the kit's refflat periodic at the header's hundredths (heroic in MiscValueB);
  - the Wither DoT is a Disease (the dispel list), Enervate and Mangle carry no dispel type;
  - the looks carry WP-V's AZ_ ids; the shape displays in the header are WP-V's;
  - the new creatures sit in D4's half of 301645-301654, their scripts are registered; the boss's binding is S0's;
  - the SQL rev writes groups 0-9 of 11492 (yells 14, emotes 41), drops the stock SmartAI rows and his path.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_alzzin.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "AlzzinLogic.h"
SCRIPT = MODULE_DIR / "boss_alzzin_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_alzzin_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217430, 217500)
(SHIFT_LOOK, DIRE_WOLF_FORM, TREE_FORM, CREEPING_FELVINE, TENDRIL_BEAM, WITHER_BAR, WITHER_PULSE, WITHER_DOT,
 ENERVATE, RUN_THE_VINE, MANGLE, TAKE_ROOT, WILD_REGENERATION, FELVINE_SHARD, FELVINE_SHARD_HM, FELVINE_PULSE,
 PLANT_SEED, HEIR_BAR, SEED_LOOK, RUN_LOOK, ROOT_LOOK, ENERVATE_DRAIN_LOOK, FELVINE_CONTACT,
 WITHERED) = range(217430, 217454)
ALZZIN = 11492
MINION = 11460
NODE, TENDRIL_STALKER, SEED_STALKER = 301645, 301646, 301647

RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"
AURA_PERIODIC_DAMAGE = 3
AURA_MELEE_HASTE = 138
AURA_DONE, AURA_HEALING_DONE_PCT = 79, 136
ATTR1_IS_CHANNELED = 0x00000004
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
DISPEL_DISEASE = 3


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


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?[;,]", _header())
    assert match, name
    return float(match.group(1))


def _header_nhm(name: str) -> tuple[float, float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2)), float(match.group(3))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class AlzzinDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates
                         if int(e["entry"]) in (NODE, TENDRIL_STALKER, SEED_STALKER)}
        cls.edits = {}
        for e in reg.creature_template_edits:
            if int(e["entry"]) in (ALZZIN, MINION):
                cls.edits.setdefault(int(e["entry"]), {}).update(e)
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SHIFT_LOOK, WITHERED + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*(2174\d\d),", _header())}
        self.assertEqual(header_ids, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (22660, 22688, 22662, 22661, 22689, 7948, 19319):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bars(self):
        self.assertEqual(self.spells[WITHER_BAR]["cast_time_ms"], int(_header_number("kWitherBarMs")))
        self.assertEqual(_raw(self.spells[WITHER_BAR], "InterruptFlags"), 0)
        self.assertEqual(self.spells[HEIR_BAR]["cast_time_ms"], int(_header_number("kHeirBarMs")))
        self.assertEqual(_raw(self.spells[HEIR_BAR], "InterruptFlags"), 0)
        enervate = self.spells[ENERVATE]
        self.assertEqual(enervate["cast_time_ms"], int(_header_number("kEnervateCastMs")))
        # Kickable (R-1-E MAJOR-3): Spell::EffectInterruptCast and BM's InterruptibleCasts need both fields.
        self.assertEqual(_raw(enervate, "InterruptFlags"), 0x08)
        self.assertEqual(_raw(enervate, "PreventionType"), 1)
        self.assertEqual(enervate["duration_ms"], int(_header_number("kEnervateDrainMs")))
        self.assertEqual(enervate["range_yards"], _header_number("kEnervateRangeYd"))
        for bar in (WITHER_BAR, HEIR_BAR, ENERVATE):
            self.assertGreaterEqual(self.spells[bar]["cast_time_ms"], 1500)

    def test_magic_hits_not_redirected(self):
        # Rule 2 (R-1-E MINOR-9): his magic script hits and Enervate carry NO_REDIRECTION | NO_REFLECTION.
        for spell_id in (WITHER_DOT, FELVINE_PULSE, ENERVATE):
            with self.subTest(spell=spell_id):
                self.assertEqual(_raw(self.spells[spell_id], "AttributesEx") & 0x88, 0x88)

    def test_registry_hits(self):
        for resolve in (CREEPING_FELVINE, WITHER_PULSE, RUN_THE_VINE):
            self.assertIn((resolve, RESOLVE), self.scripts)
        self.assertEqual(self.spells[RUN_THE_VINE]["school"], 1)
        self.assertEqual(self.spells[CREEPING_FELVINE]["school"], 8)
        self.assertEqual(_raw(self.spells[WITHER_PULSE], "SpellVisualID_1"), _visual("AZ_WITHER"))

    def test_dots(self):
        n, h, _ = _header_nhm("kWitherDotHundredths")
        dot = self.spells[WITHER_DOT]
        self.assertIn((WITHER_DOT, REFFLAT_PERIODIC), self.scripts)
        self.assertEqual(dot["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(dot["effect1"]["base_points"] + 1, round(n))
        self.assertEqual(_raw(dot, "EffectMiscValueB_1"), round(h))
        self.assertEqual(dot["effect1"]["amplitude"], int(_header_number("kWitherDotTickMs")))
        self.assertEqual(dot["duration_ms"], int(_header_number("kWitherDotMs")))
        self.assertEqual(dot["dispel"], DISPEL_DISEASE)
        mangle = self.spells[MANGLE]
        n, h, _ = _header_nhm("kMangleHundredths")
        self.assertIn((MANGLE, REFFLAT_PERIODIC), self.scripts)
        self.assertEqual(mangle["effect2"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(mangle["effect2"]["base_points"] + 1, round(n))
        self.assertEqual(_raw(mangle, "EffectMiscValueB_2"), round(h))
        self.assertEqual(mangle["effect2"]["amplitude"], int(_header_number("kMangleTickMs")))
        self.assertEqual(mangle["duration_ms"], int(_header_number("kMangleMs")))
        self.assertEqual(mangle["effect1"]["base_points"], -(int(_header_number("kMangleSlowPct")) + 1))
        for spell_id in (WITHER_DOT, MANGLE):
            self.assertTrue(_raw(self.spells[spell_id], "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        for spell_id in (ENERVATE, MANGLE, DIRE_WOLF_FORM, TAKE_ROOT, FELVINE_SHARD, FELVINE_SHARD_HM):
            self.assertEqual(self.spells[spell_id]["dispel"], 0, spell_id)

    def test_auras(self):
        wolf = self.spells[DIRE_WOLF_FORM]["effect1"]
        self.assertEqual(wolf["apply_aura"], AURA_MELEE_HASTE)
        self.assertEqual(wolf["base_points"], 75)
        self.assertEqual(self.spells[TAKE_ROOT]["effect1"]["base_points"], int(_header_number("kRootArmor")))
        normal, heroic, hard = _header_nhm("kShardPct")
        self.assertEqual(normal, heroic)
        for spell_id, pct in ((FELVINE_SHARD, normal), (FELVINE_SHARD_HM, hard)):
            s = self.spells[spell_id]
            self.assertEqual(s["effect1"]["apply_aura"], AURA_DONE)
            self.assertEqual(s["effect2"]["apply_aura"], AURA_HEALING_DONE_PCT)
            self.assertEqual(s["effect1"]["base_points"], round(pct))
            self.assertEqual(s["effect2"]["base_points"], round(pct))
            self.assertEqual(s["duration_ms"], int(_header_number("kShardBuffMs")))
        self.assertEqual(self.spells[FELVINE_CONTACT]["duration_ms"], 900)
        self.assertEqual(self.spells[WITHERED]["duration_ms"], 1000)
        self.assertTrue(_raw(self.spells[TENDRIL_BEAM], "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(_raw(self.spells[TENDRIL_BEAM], "ChannelInterruptFlags"), 0)

    def test_looks(self):
        looks = {
            SHIFT_LOOK: "AZ_SHIFT", TENDRIL_BEAM: "AZ_TENDRIL", WITHER_PULSE: "AZ_WITHER", WITHER_DOT: "AZ_WITHER",
            ENERVATE: "AZ_ENERVATE", ENERVATE_DRAIN_LOOK: "AZ_ENERVATE", MANGLE: "AZ_MANGLE",
            WILD_REGENERATION: "AZ_ROOT_HEAL", ROOT_LOOK: "AZ_ROOTS", SEED_LOOK: "AZ_ROOTS", RUN_LOOK: "AZ_SHIFT",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        # AZ_ROOTS is the root's look, never the tendril (handoff D4 digest: WRONG as the tendril).
        self.assertNotEqual(_raw(self.spells[TENDRIL_BEAM], "SpellVisualID_1"), _visual("AZ_ROOTS"))
        for name, header in (("DISPLAY_WOLF", "kDisplayWolf"), ("DISPLAY_TREE", "kDisplayTree"),
                             ("DISPLAY_HEIR", "kDisplayHeir")):
            self.assertEqual(_visual(name), int(_header_number(header)))

    def test_creatures(self):
        for entry in (NODE, TENDRIL_STALKER, SEED_STALKER):
            self.assertIn(entry, self.creatures)
            self.assertEqual(int(self.creatures[entry]["lootid"]), 0)
        self.assertEqual(self.creatures[NODE]["ScriptName"], "npc_dm_felvine_node")
        self.assertTrue(int(self.creatures[NODE]["flags_extra"]) & 0x40)       # no XP (R-1-E nit)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_dm_felvine_node", self.cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_dm_alzzins_minion", self.cpp)
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": [NODE, TENDRIL_STALKER,
                                                                                 SEED_STALKER]}), [])
        for entry, name in ((NODE, "NPC_FELVINE_NODE"), (TENDRIL_STALKER, "NPC_TENDRIL_STALKER"),
                            (SEED_STALKER, "NPC_SEED_STALKER")):
            self.assertEqual(int(_header_number(name)), entry)
        # 8,000 at level 58 class 1 (base 2,871).
        self.assertAlmostEqual(2871 * float(self.creatures[NODE]["HealthModifier"]), 8000, delta=1)

    def test_bindings(self):
        boss = self.edits[ALZZIN]
        self.assertEqual(boss["ScriptName"], "boss_alzzin_rework")
        self.assertEqual(boss["AIName"], "")
        self.assertEqual(int(boss["CreatureImmunitiesId"]), 1972)
        self.assertAlmostEqual(2297 * float(boss["HealthModifier"]), 220000, delta=1)
        minion = self.edits[MINION]
        self.assertEqual(minion["ScriptName"], "npc_dm_alzzins_minion")
        self.assertEqual(minion["AIName"], "")
        self.assertAlmostEqual(2699 * float(minion["HealthModifier"]), 900, delta=1)

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 11492 AND `GroupID` BETWEEN 0 AND 9;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {ALZZIN})
        groups = {int(g): int(t) for _, g, _, t in lines}
        self.assertEqual(sorted(groups), list(range(10)))
        self.assertEqual({g for g, t in groups.items() if t == 41}, {1, 2, 3})
        self.assertEqual({g for g, t in groups.items() if t == 14}, {0, 4, 5, 6, 7, 8, 9})
        for name, group in (("kSayAggro", 0), ("kEmoteSatyr", 1), ("kEmoteWolf", 2), ("kEmoteTree", 3),
                            ("kSayTakeRoot", 4), ("kSayBreach", 5), ("kSayHardModePull", 6), ("kSayTurned", 7),
                            ("kSayHeir", 8), ("kSayDeath", 9)):
            self.assertEqual(int(_header_number(name)), group)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` IN (11492, 11460) AND `source_type` = 0;", sql)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` BETWEEN 1149200 AND 1149203 "
                      "AND `source_type` = 9;", sql)
        self.assertIn("DELETE FROM `waypoint_data` WHERE `id` = 2485610;", sql)
        self.assertIn("(301500,", sql)
        self.assertNotIn("DELETE FROM `gameobject_template`", sql)


if __name__ == "__main__":
    unittest.main()
