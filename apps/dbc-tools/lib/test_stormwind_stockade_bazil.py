"""
Stormwind Stockade build WP-D6, Bazil Thredd: source/npcs/stormwind_stockade/bazil_thredd.py against its C++
(modules/mod-dungeon-bosses src/Stockade/BazilLogic.h, boss_bazil_thredd_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Bazil's slice (216870-216888 of 216870-216929) and BazilLogic.h names the same ids; the stock
    Smoke Bomb 7964 and Battle Shout 9128 are never declared;
  - the bars (Rally, Smoke Bomb, Flurry) are 1.5 s and not kickable; the registry hits are resolve copies; the burst,
    the Flurry's tank tick and the guarded strike are the kit's percent spell at the header's numbers;
  - Riled +25% a stack (DBC ceiling = the header's), Choking -50% hit (melee and spells), Shrouded -75% taken, the
    mark and the looks carry WP-V's BT_ ids; no aura is dispellable;
  - the Stockade Rioter 301526: faction 17, no loot, the stock rioter looks, its script registered, its heroic entry;
  - the boss's binding stays S0's (boss_bazil_thredd_rework, SmartAI off, 1972);
  - the SQL rev writes groups 9-13 of 1716 only (emotes 41, yells 14) and no shared guard line.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_bazil.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
HEADER = MODULE_DIR / "BazilLogic.h"
SCRIPT = MODULE_DIR / "boss_bazil_thredd_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_bazil_thredd_stormwind_stockade.sql"
DUEL_SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_bazil_door_duel_stormwind_stockade.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(216870, 216930)
(RALLY, RILED, SMOKE_BOMB, SMOKE_BURST, SMOKE_CLOUD, CHOKING_TICK, CHOKING, SHROUDED, INTO_THE_SMOKE, MARKED,
 OUT_OF_THE_SMOKE, FLURRY, FLURRY_BLADES, FLURRY_TICK, FLURRY_TANK, DASH, CLOUD_CLEARED, AMBUSH,
 GUARDED_STRIKE) = range(216870, 216889)
RIOTER = 301526
BAZIL = 1716

APPLY_AURA = 6
AURA_DONE, AURA_TAKEN, AURA_HIT, AURA_SPELL_HIT = 79, 87, 54, 55
RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT = "spell_dungeon_refflat_damage"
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


def _header_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class BazilDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) == RIOTER}
        cls.models = [e for e in reg.creature_template_models if int(e["CreatureID"]) == RIOTER] \
            if hasattr(reg, "creature_template_models") else None
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == BAZIL]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(RALLY, GUARDED_STRIKE + 1)))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsBazil\.first \+ (\d+)", _header())}
        self.assertEqual({RALLY + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (7964, 9128, 674):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bars(self):
        for bar, name in ((RALLY, "kRallyCastMs"), (SMOKE_BOMB, "kSmokeCastMs"), (FLURRY, "kFlurryWindupMs")):
            self.assertEqual(self.spells[bar]["cast_time_ms"], int(_header_number(name)))
            self.assertGreaterEqual(self.spells[bar]["cast_time_ms"], 1500)
            self.assertEqual(_raw(self.spells[bar], "InterruptFlags"), 0)

    def test_hits(self):
        for resolve in (CHOKING_TICK, OUT_OF_THE_SMOKE, FLURRY_TICK, AMBUSH):
            self.assertIn((resolve, RESOLVE), self.scripts)
        for refflat, normal, heroic in ((SMOKE_BURST, "kBurstPct", None), (FLURRY_TANK, "kFlurryPct", None),
                                        (GUARDED_STRIKE, "kAmbushPct", "kAmbushPct")):
            self.assertIn((refflat, REFFLAT), self.scripts)
            s = self.spells[refflat]
            effect = s["effect1"]
            if heroic is None:
                n, h = _header_nh(normal)
            else:
                n = h = _header_number(normal)
            self.assertEqual(effect["base_points"] + 1, round(n * 100), refflat)
            self.assertEqual(_raw(s, "EffectMiscValueB_1"), round(h * 100), refflat)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, refflat)
        self.assertEqual(self.spells[SMOKE_BURST]["school"], 8)     # Nature (school mask)
        self.assertEqual(self.spells[FLURRY_TANK]["school"], 1)     # Physical: armor applies (SP)

    def test_auras(self):
        riled = self.spells[RILED]["effect1"]
        self.assertEqual(riled["apply_aura"], AURA_DONE)
        self.assertEqual(riled["base_points"], int(_header_number("kRiledPctPerStack")))
        self.assertEqual(_raw(self.spells[RILED], "CumulativeAura"), int(_header_number("kRiledCeiling")))
        choking = self.spells[CHOKING]
        self.assertEqual(choking["effect1"]["apply_aura"], AURA_HIT)
        self.assertEqual(choking["effect2"]["apply_aura"], AURA_SPELL_HIT)
        miss = -int(_header_number("kChokeMissPct"))
        self.assertEqual(choking["effect1"]["base_points"], miss)
        self.assertEqual(choking["effect2"]["base_points"], miss)
        self.assertEqual(choking["duration_ms"], int(_header_number("kSmokeAuraMs")))
        shrouded = self.spells[SHROUDED]
        self.assertEqual(shrouded["effect1"]["apply_aura"], AURA_TAKEN)
        self.assertEqual(shrouded["effect1"]["base_points"], -int(_header_number("kShroudedTakenPct")))
        self.assertEqual(self.spells[FLURRY_BLADES]["duration_ms"], int(_header_number("kFlurryMs")))
        for spell_id in (RILED, CHOKING, SHROUDED, MARKED, INTO_THE_SMOKE):
            self.assertEqual(self.spells[spell_id]["dispel"], 0, spell_id)
        for spell_id in (CHOKING, MARKED):
            self.assertTrue(_raw(self.spells[spell_id], "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP, spell_id)

    def test_looks(self):
        looks = {
            RALLY: "BT_RALLY", SMOKE_BOMB: "BT_SMOKE_BOMB_PALM", SMOKE_CLOUD: "BT_CLOUD", CHOKING: "BT_CHOKE",
            SHROUDED: "BT_SHROUDED", INTO_THE_SMOKE: "BT_VANISH", MARKED: "BT_MARK", OUT_OF_THE_SMOKE: "BT_STRIKE",
            FLURRY_BLADES: "BT_FLURRY", DASH: "BT_DASH", CLOUD_CLEARED: "BT_CLEAR_CLOUD", AMBUSH: "BT_STRIKE",
            RILED: "BT_RILED",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        for wrong in (211, 10387, 804):     # s3.10: never wired
            for s in self.spells.values():
                self.assertNotEqual(_raw(s, "SpellVisualID_1"), wrong)

    def test_rioter(self):
        self.assertIn(RIOTER, self.creatures)
        c = self.creatures[RIOTER]
        self.assertEqual(c["name"], "Stockade Rioter")
        self.assertEqual(c["faction"], 17)
        self.assertEqual(c["lootid"], 0)
        self.assertEqual(c["mingold"], 0)
        self.assertEqual(c["ScriptName"], "npc_stockade_rioter")
        self.assertTrue(c["flags_extra"] & 0x02000000 and c["flags_extra"] & 0x04000000)
        self.assertNotEqual(int(c.get("difficulty_entry_1", 0)), 0)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_stockade_rioter", self.cpp)
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade", {"creature": [RIOTER]}), [])

    def test_template(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_bazil_thredd_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), 1972)
        self.assertNotIn("DamageModifier", cols)     # BT7: the stock melee

    def test_script(self):
        self.assertIn("BossMechanics::TankExempt::Yes", self.cpp)      # F-1 QUEUE: the Flurry's protect list
        self.assertIn("DATA_HARD_MODE_VERDICT", self.cpp)              # RB-24: a verdict at every pull
        self.assertIn("StockadeRework::NoAssist(me);", self.cpp)
        self.assertIn("BazilArena()", self.cpp)                        # s10 #20: the leash is the hall

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 1716 AND `GroupID` BETWEEN 9 AND 13;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {BAZIL})
        groups = {int(g): int(t) for _, g, _, t in lines}
        self.assertEqual(sorted(groups), [9, 10, 11, 12, 13])
        self.assertEqual({g for g, t in groups.items() if t == 41}, {10, 11, 12})
        self.assertEqual({g for g, t in groups.items() if t == 14}, {9, 13})
        for name, group in (("YELL_RALLY", 9), ("EMOTE_SMOKE_BOMB", 10), ("EMOTE_MARK", 11), ("EMOTE_FLURRY", 12),
                            ("YELL_LAST_RALLY", 13)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)
        for guard in (301520, 301527, 301528):
            self.assertNotIn(f"({guard},", sql)

    def test_the_door_duel_yell(self):
        """PT1 (user 2026-12-18, ruling A): the guard's "Hold the door!", D6's band 50-59 on the shared 301527."""
        sql = DUEL_SQL.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 301527 AND `GroupID` BETWEEN 50 AND 59;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual(lines, [("301527", "50", "Hold the door!", "14")])
        match = re.search(r"\bGUARD_YELL_HOLD_DOOR\s*=\s*(\d+);", _header())
        self.assertTrue(match)
        self.assertEqual(int(match.group(1)), 50)
        self.assertIn("sCreatureTextMgr->SendChat(guard, GUARD_YELL_HOLD_DOOR);", SCRIPT.read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
