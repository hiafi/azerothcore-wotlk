"""
Wailing Caverns build WP-D7: Lord Serpentis's declarations (source/npcs/wailing_caverns/lord_serpentis.py) against his
C++ (modules/mod-dungeon-bosses src/WailingCaverns/SerpentisLogic.h, WailingCavernsRework.h kSpellsSerpentis) and the
rulings: the kick table (s7 #28 A: Healing Touch kickable, Lightning Bolt and Druid's Slumber never, Kill Command a
triggered mark; rule 26: the Slumber's school apart from the kick's), the soothe's sleep (+50%, not dispellable), King's
Guard (-25% a stack, 3 at most), the looks (s3.10: never a WRONG id), the pets and the twins (301790-301795), and the
rev (texts, the twins' spellclick rows: KT-WC's 219446, cast_flags 1, user_type 0).

lord_serpentis.py is loaded alone (a temporary package of _common.py, _visuals.py and lord_serpentis.py), so the other
boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_serpentis.py
"""

from __future__ import annotations

import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
LOGIC = MODULE_DIR / "SerpentisLogic.h"
SCRIPT = MODULE_DIR / "boss_lord_serpentis_rework.cpp"
REWORK = MODULE_DIR / "WailingCavernsRework.h"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lord_serpentis_wailing_caverns.sql"

SERPENTIS = 3673
PETS = {301790: ("Zephyra", 2703), 301791: ("Ripclaw", 2573), 301792: ("Old Coil", 25164)}
TWINS = {301793: ("Zephyra", 2703), 301794: ("Ripclaw", 2573), 301795: ("Old Coil", 25164)}
GEAR_RIPCLAW = 301360

_SCHOOL_NATURE = 8
_SCHOOL_SHADOW = 32
_EFFECT_HEAL = 10
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_RESOLVE = "spell_boss_mechanics_resolve"
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # s3.10 "WRONG, never wired"


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "lord_serpentis.py"):
            shutil.copy(PACKAGE / name, pkg / name)
        return registry.load_class_package(
            pkg, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _cpp_enum(name: str) -> dict[str, int]:
    text = LOGIC.read_text(encoding="utf-8")
    body = text[text.index(f"enum {name}"):]
    body = body[:body.index("};")]
    return {k: int(v) for k, v in re.findall(r"(\w+)\s*=\s*(\d+),", body)}


def _tune(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", LOGIC.read_text(encoding="utf-8"))
    assert match, name
    return float(match.group(1))


def _tune_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*([\d.]+)f?,\s*([\d.]+)f?\s*\}};", LOGIC.read_text(encoding="utf-8"))
    assert match, name
    return float(match.group(1)), float(match.group(2))


class WailingCavernsSerpentisTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in cls.reg.spell_script_names}
        cls.creatures = {int(e["entry"]): e for e in cls.reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in getattr(cls.reg, "creature_template_models", [])}
        cls.edits = [e for e in cls.reg.creature_template_edits if int(e["entry"]) == SERPENTIS]
        cls.text = (PACKAGE / "lord_serpentis.py").read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_enum("SerpentisSpells")
        self.assertEqual(len(cpp), 17)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsSerpentis\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219730", "219789")])
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"spell": sorted(self.spells)}), [])
        for spell_id in self.spells:
            self.assertTrue(219730 <= spell_id <= 219789, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)
        self.assertEqual(int(_tune("kSpellCount")), len(cpp))
        for stock in (9532, 8040, 6778, 5187):
            self.assertNotIn(stock, self.spells)

    def test_creatures_match_the_header(self):
        cpp = _cpp_enum("SerpentisCreatures")
        self.assertEqual(set(cpp.values()), set(PETS) | set(TWINS))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"creature": sorted(cpp.values())}), [])
        self.assertNotIn(GEAR_RIPCLAW, self.creatures)
        for entry, (name, display) in PETS.items():
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertEqual(c["ScriptName"], "npc_wc_serpentis_pet")
            self.assertEqual(int(c["faction"]), 270)
            self.assertEqual(int(c["type"]), 1)
            self.assertEqual(float(c["DamageModifier"]), 0.0)            # no melee: they act on Kill Command only
            self.assertEqual(int(c["lootid"]), 0)
            self.assertEqual(int(c["minlevel"]), 20)
            self.assertAlmostEqual(484 * float(c["HealthModifier"]), 2000, delta=10)     # s3.6: 2,000 each
            self.assertTrue(int(c["flags_extra"]) & 0x06000000)            # rule 29: no assist calls
            if self.models:
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)
        for entry, (name, display) in TWINS.items():
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertEqual(int(c["faction"]), 35)                         # friendly: never a target
            self.assertEqual(int(c["unit_flags"]) & 0x02000000, 0)         # selectable: the click
            self.assertEqual(c["ScriptName"], "")
            if self.models:
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_wc_serpentis_pet", SCRIPT.read_text(encoding="utf-8"))

    def test_binding_stays_s0s(self):
        self.assertEqual(len(self.edits), 1)
        cols = self.edits[0]
        self.assertEqual(cols["ScriptName"], "boss_lord_serpentis_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertNotIn("DamageModifier", cols)

    def test_kick_table(self):
        heal = self.spells[219735]
        self.assertEqual(heal.raw_overrides["InterruptFlags"], 15)
        self.assertEqual(heal.raw_overrides["PreventionType"], 1)
        self.assertEqual(heal.cast_time_ms, int(_tune("kHealCastMs")))
        self.assertEqual(int(heal.school), _SCHOOL_NATURE)
        self.assertEqual(int(heal.effects[0].type), _EFFECT_HEAL)
        for spell_id, name in ((219736, "kBoltCastMs"), (219734, "kSlumberCastMs")):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertEqual(s.cast_time_ms, int(_tune(name)), spell_id)
            self.assertGreaterEqual(s.cast_time_ms, 1500)
        # rule 26 / 83: Druid's Slumber never shares the kick's school
        self.assertEqual(int(self.spells[219734].school), _SCHOOL_SHADOW)
        # Kill Command: a triggered mark for the warning's length
        self.assertEqual(self.spells[219730].duration_ms, int(_tune("kKillCommandWarnMs")))
        self.assertEqual(self.spells[219730].dispel, 0)

    def test_hits_are_nature_resolve_copies(self):
        for spell_id in (219731, 219732, 219733, 219737):
            self.assertIn((spell_id, _RESOLVE), self.scripts, spell_id)
            self.assertEqual(int(self.spells[spell_id].school), _SCHOOL_NATURE, spell_id)   # rule 2

    def test_sleep_and_guard(self):
        sleep = self.spells[219738]
        self.assertEqual(sleep.duration_ms, int(_tune("kSleepMs")))
        self.assertEqual(sleep.dispel, 0)                                   # the kick table: not dispellable
        e = sleep.effects[0]
        self.assertEqual(int(e.apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(e.base_points + e.die_sides, int(_tune("kSleepDamageTakenPct")))
        self.assertEqual(e.misc_value, 127)
        guard = self.spells[219740]
        g = guard.effects[0]
        self.assertEqual(int(g.apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(g.base_points + g.die_sides, -int(_tune("kKingsGuardPctPerPet")))
        self.assertEqual(guard.raw_overrides["CumulativeAura"], 3)
        self.assertEqual(self.spells[219741].raw_overrides["CumulativeAura"], int(_tune("kKingsbloodCeiling")))
        self.assertEqual(self.spells[219739].raw_overrides["CumulativeAura"], int(_tune("kFeralCeiling")))
        for spell_id in (219739, 219740, 219741):
            self.assertLess(self.spells[spell_id].raw_overrides["CumulativeAura"], 255)
            self.assertEqual(self.spells[spell_id].dispel, 0)
        self.assertEqual(_tune_nh("kHealPct"), (10.0, 25.0))
        self.assertEqual(_tune_nh("kKillCommandPct"), (20.0, 50.0))

    def test_looks(self):
        looks = {219730: 3239, 219734: 87, 219735: 58, 219736: 173, 219738: 3379, 219739: 870, 219740: 8024,
                 219741: 6682, 219742: 344, 219743: 4200, 219744: 12500, 219745: 867, 219746: 14991}
        for spell_id, visual in looks.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)

    def test_rev(self):
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3673 AND `GroupID` BETWEEN 2 AND 7;", rev)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), "
                           r"(\d+),\s*'", rev)
        self.assertEqual(len(lines), 9)                                     # 13 values each (RB-94)
        groups = {(int(e[0]), int(e[1])): int(e[3]) for e in lines}
        self.assertEqual({g for (c, g) in groups if c == SERPENTIS}, {2, 3, 4, 5, 6, 7})
        self.assertEqual({c for (c, g) in groups if c != SERPENTIS}, set(PETS))
        cpp = _cpp_enum("SerpentisTexts")
        for name, emote in (("EMOTE_KILL_COMMAND", True), ("SAY_CALL_RIPCLAW", False), ("SAY_CALL_OLD_COIL", False),
                            ("EMOTE_SLUMBER", True), ("EMOTE_FERAL", True), ("SAY_DEATH", False)):
            self.assertEqual(groups[(SERPENTIS, cpp[name])], 41 if emote else 14, name)
        self.assertNotIn((SERPENTIS, 0), groups)                            # the instance's line stays stock
        self.assertNotIn((SERPENTIS, 1), groups)                            # the stock aggro yell stays
        clicks = re.findall(r"\((\d+), (\d+), (\d+), (\d+)\)", rev)
        self.assertEqual({(int(a), int(b), int(c), int(d)) for a, b, c, d in clicks},
                         {(t, 219446, 1, 0) for t in TWINS})
        self.assertIn("DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` BETWEEN 301793 AND 301795;", rev)


if __name__ == "__main__":
    unittest.main()
