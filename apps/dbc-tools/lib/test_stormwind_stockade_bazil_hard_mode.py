"""
Stormwind Stockade build WP-D6H, Storm the Room: source/npcs/stormwind_stockade/bazil_hard_mode.py against its C++
(modules/mod-dungeon-bosses src/Stockade/BazilHardModeLogic.h, bazil_hard_mode.cpp) and its SQL rev.

Checks:
  - the spells sit in the hard mode's slice (216930-216944 of 216930-217009) and BazilHardModeLogic.h names the same
    ids; the lieutenants' bars are 1.5 s and not kickable; the room choke is a resolve copy; the bombs are a flat 2,500
    Fire; Pinned is +50% damage taken; Stalked is an 8 s debuff; no aura is dispellable; the looks carry WP-V's HM_ ids
    and never a WRONG one;
  - the units 301529-301534: faction 17, level 60, no loot or gold, no heroic copy (heroic only, their normal entry),
    their scripts registered, the header's health on the level 60 base;
  - the SQL rev writes Bazil's 14-17, the shared guard entry's 60-63 (inside D6H's band 60-69) and the new entries'
    own groups, as the header names them.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_bazil_hard_mode.py
"""

from __future__ import annotations

import math
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
HEADER = MODULE_DIR / "BazilHardModeLogic.h"
SHARED_HEADER = MODULE_DIR / "StockadeRework.h"
SCRIPT = MODULE_DIR / "bazil_hard_mode.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_bazil_hard_mode_stormwind_stockade.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(216930, 217010)
(SHIELD_BASH, TORCH, LEFTOVER_BOMB, RAISE_BAR, LIGHT_BAR, STALKED, PINNED, MARZON_HIDDEN, MARZON_FADE, STALK_STRIKE,
 LANTERN_LIGHT, LANTERN_LIGHT_WIDE, ROOM_SMOKE, ROOM_CHOKE, SMASH_LAMPS) = range(216930, 216945)
UNITS = {
    301529: ("The Headsman", "npc_stockade_lieutenant", "kLieutenant"),
    301530: ("The Bottle Man", "npc_stockade_lieutenant", "kLieutenant"),
    301531: ("The Sapper", "npc_stockade_lieutenant", "kLieutenant"),
    301532: ("The Brute", "npc_stockade_lieutenant", "kLieutenant"),
    301533: ("Raised Rioter", "npc_stockade_risen_rework", "kRaisedRioter"),
    301534: ("Marzon the Silent Blade", "npc_stockade_marzon_rework", "kMarzon"),
}
BASE_60 = 3052      # creature_classlevelstats basehp0, warrior and rogue at 60 (SELECT 2026-12-06)

APPLY_AURA = 6
SCHOOL_DAMAGE = 2
AURA_DUMMY, AURA_TAKEN = 4, 87
RESOLVE = "spell_boss_mechanics_resolve"
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000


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
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _shared_health(name: str) -> int:
    match = re.search(rf"std::uint32_t constexpr {name} = (\d+);", SHARED_HEADER.read_text(encoding="utf-8"))
    assert match, name
    return int(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class StormTheRoomDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in UNITS}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")
        cls.registered = set()
        for path in MODULE_DIR.glob("*.cpp"):
            cls.registered.update(re.findall(r"^\s*RegisterDungeonReworkCreatureAI\((\w+),", path.read_text(), re.M))

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SHIELD_BASH, SMASH_LAMPS + 1)))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsStormTheRoom\.first \+ (\d+)", _header())}
        self.assertEqual({SHIELD_BASH + n for n in offsets}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))

    def test_bars(self):
        for bar in (RAISE_BAR, LIGHT_BAR):
            self.assertEqual(self.spells[bar]["cast_time_ms"], int(_header_number("kBarMs")))
            self.assertGreaterEqual(self.spells[bar]["cast_time_ms"], 1500)
            self.assertEqual(_raw(self.spells[bar], "InterruptFlags"), 0)

    def test_hits(self):
        self.assertIn((ROOM_CHOKE, RESOLVE), self.scripts)
        self.assertEqual(self.spells[ROOM_CHOKE]["school"], 8)      # Nature (school mask)
        bomb = self.spells[LEFTOVER_BOMB]
        effect = bomb["effect1"]
        self.assertEqual(effect["type"], SCHOOL_DAMAGE)
        self.assertEqual(effect["base_points"] + effect["die_sides"], int(_header_number("kBombDamage")))
        self.assertEqual(bomb["school"], 4)                         # Fire
        self.assertTrue(_raw(bomb, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertNotIn(LEFTOVER_BOMB, {s for s, _ in self.scripts})

    def test_auras(self):
        pinned = self.spells[PINNED]["effect1"]
        self.assertEqual(pinned["apply_aura"], AURA_TAKEN)
        self.assertEqual(pinned["base_points"], int(_header_number("kPinnedTakenPct")))
        self.assertEqual(self.spells[PINNED]["duration_ms"],
                         int(_header_number("kStalkMs")) + int(_header_number("kPinExtraMs")))
        self.assertEqual(self.spells[STALKED]["duration_ms"], int(_header_number("kStalkMs")))
        self.assertEqual(self.spells[TORCH]["duration_ms"], int(_header_number("kTorchLookMs")))
        for spell_id in (TORCH, STALKED, MARZON_HIDDEN, LANTERN_LIGHT, LANTERN_LIGHT_WIDE, ROOM_SMOKE):
            self.assertEqual(self.spells[spell_id]["effect1"]["apply_aura"], AURA_DUMMY, spell_id)
            self.assertTrue(_raw(self.spells[spell_id], "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP, spell_id)
        for spell_id in (STALKED, PINNED, MARZON_HIDDEN, LANTERN_LIGHT, LANTERN_LIGHT_WIDE, ROOM_SMOKE, TORCH):
            self.assertEqual(self.spells[spell_id]["dispel"], 0, spell_id)

    def test_looks(self):
        looks = {
            SHIELD_BASH: "HM_SHIELD_BASH", TORCH: "HM_TORCH", LEFTOVER_BOMB: "HM_BOMB", STALKED: "HM_STALK",
            PINNED: "HM_PIN", MARZON_HIDDEN: "HM_MARZON_FADE", MARZON_FADE: "HM_MARZON_FADE", STALK_STRIKE: "BT_STRIKE",
            LANTERN_LIGHT: "HM_LANTERN_5", LANTERN_LIGHT_WIDE: "HM_LANTERN_8", ROOM_SMOKE: "HM_ROOM_SMOKE",
            SMASH_LAMPS: "HM_SMASH_LAMPS",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        self.assertEqual(_raw(self.spells[LANTERN_LIGHT], "SpellVisualID_1"), 90952)
        self.assertEqual(_raw(self.spells[LANTERN_LIGHT_WIDE], "SpellVisualID_1"), 90953)
        self.assertEqual(_raw(self.spells[ROOM_SMOKE], "SpellVisualID_1"), 90951)
        for wrong in (211, 10387, 804, 1164, 121):     # s3.10: never wired
            for s in self.spells.values():
                self.assertNotEqual(_raw(s, "SpellVisualID_1"), wrong)

    def test_units(self):
        self.assertEqual(sorted(self.creatures), sorted(UNITS))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"creature": sorted(UNITS)}), [])
        for entry, (name, script, health_name) in UNITS.items():
            with self.subTest(entry=entry):
                c = self.creatures[entry]
                self.assertEqual(c["name"], name)
                self.assertEqual(c["faction"], 17)
                self.assertEqual((c["minlevel"], c["maxlevel"]), (60, 60))
                self.assertEqual(c["lootid"], 0)
                self.assertEqual(c["mingold"], 0)
                self.assertEqual(int(c.get("difficulty_entry_1", 0) or 0), 0, "heroic only: no heroic copy")
                self.assertEqual(c["ScriptName"], script)
                self.assertIn(script, self.registered)
                self.assertTrue(c["flags_extra"] & 0x02000000 and c["flags_extra"] & 0x04000000)
                self.assertLessEqual(abs(math.ceil(BASE_60 * float(c["HealthModifier"])) - _shared_health(health_name)),
                                     1)
        for script in ("npc_stockade_lieutenant", "npc_stockade_marzon_rework"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script}", self.cpp)
        self.assertEqual(self.creatures[301534]["DamageModifier"], 0.0)     # Marzon: no melee (passive)
        self.assertTrue(self.creatures[301534]["flags_extra"] & 0x40)       # no XP: he never dies

    def test_script(self):
        self.assertIn("RegisterBazilHardMode", self.cpp)
        self.assertIn("DungeonKit::IsHeroicMap(boss)", self.cpp)               # heroic only
        self.assertIn("DATA_HARD_MODE", self.cpp)
        self.assertIn("RegisterBoss(kKey", self.cpp)                           # `.dbtest stockade stormroom`
        self.assertIn('"hardmode", Acore::StringFormat("armed', self.cpp)      # one log line on arming
        self.assertNotIn("SetHardModeLoot", self.cpp)                          # the loot bit is the instance's
        self.assertNotIn("JustDied", self.cpp)                                 # rule 1: nothing at his death

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 1716 AND `GroupID` BETWEEN 14 AND 17;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 301527 AND `GroupID` BETWEEN 60 AND 69;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        groups: dict[int, set[int]] = {}
        for entry, group, _text, _type in lines:
            groups.setdefault(int(entry), set()).add(int(group))
        self.assertEqual(groups[1716], {14, 15, 16, 17})
        self.assertEqual(groups[301527], {60, 61, 62, 63})
        self.assertEqual(groups[301529], {0, 1})
        for entry in (301530, 301531, 301532, 301534):
            self.assertEqual(groups[entry], {0})
        self.assertNotIn(301520, groups)
        self.assertNotIn(301528, groups)
        for name, group in (("YELL_STORM_START", 14), ("YELL_LIEUTENANTS", 15), ("YELL_MARZON", 16),
                            ("YELL_LIGHTS_OUT", 17), ("GUARD_YELL_HOLD_DOOR", 60), ("GUARD_YELL_LAST_SECONDS", 61),
                            ("GUARD_YELL_LANTERNS", 62), ("GUARD_YELL_PINNED", 63)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)
        for name, group in (("LT_TRICK", 0), ("LT_HEADSMAN_KILL", 1), ("MARZON_SAY_ESCAPE", 0)):
            self.assertEqual(int(_header_number(name)), group)


if __name__ == "__main__":
    unittest.main()
