"""
Wailing Caverns build WP-D9H: Wake Him All at Once's declarations (source/npcs/wailing_caverns/mutanus_hard_mode.py)
against its C++ (modules/mod-dungeon-bosses src/WailingCaverns/MutanusHardModeLogic.h, WailingCavernsRework.h
kSpellsWakeAll) and the rulings: the slice and the units, the numbers (the burn 30% a second, the pull-out 50% as an
exact amount with no caster modifiers, Gorged +25% a stack, the 45 s hold and its clock), nothing dispellable or
purgeable, the set pieces nobody targets (s7 #12 A: bots never attack anything of the hard mode), the looks (s3.10:
never a WRONG visual) and the Disciple's two lines in D9's rev.

mutanus_hard_mode.py is loaded alone (a temporary package of _common.py, _visuals.py and mutanus_hard_mode.py), so the
other boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_mutanus_hard_mode.py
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
LOGIC = MODULE_DIR / "MutanusHardModeLogic.h"
REWORK = MODULE_DIR / "WailingCavernsRework.h"
D9_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_mutanus_wailing_caverns.sql"

_SCHOOL_SHADOW = 32
_AURA_DUMMY = 4
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_DUMMY = 3
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
_UNIT_FLAGS_HELPER = 0x02000002
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # handoff s3.10 "WRONG, never wired"


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "mutanus_hard_mode.py"):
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


class WailingCavernsMutanusHardModeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = (PACKAGE / "mutanus_hard_mode.py").read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_enum("WakeAllSpells")
        self.assertEqual(len(cpp), 7)
        self.assertIn("std::uint32_t constexpr kSpellCount = 7;", self.logic)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsWakeAll\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219890", "219949")])
        for spell_id in self.spells:
            self.assertTrue(219890 <= spell_id <= 219949, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)

    def test_units_match_the_header(self):
        cpp = _cpp_enum("WakeAllCreatures")
        self.assertEqual(cpp, {"NPC_NIGHTMARE_SHADE": 301825, "NPC_NIGHTMARE_SERPENT": 301826,
                               "NPC_DEVOURED_DREAM": 301827})
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('NPC_')} = {value}\s", name)
        self.assertIn("IdSlice constexpr kCreatureSlice{ 301825, 301834 };", self.logic)
        rows = {int(r["entry"]): r for r in self.reg.creature_templates}
        self.assertEqual(set(rows), set(cpp.values()))
        for entry, row in rows.items():
            # s7 #12 A: nothing of the hard mode is a target (bots never attack it)
            self.assertEqual(int(row["unit_flags"]) & _UNIT_FLAGS_HELPER, _UNIT_FLAGS_HELPER, entry)
            self.assertEqual(int(row["minlevel"]), 60, entry)
            self.assertEqual(float(row["DamageModifier"]), 0.0, entry)
            self.assertEqual(int(row["lootid"]), 0, entry)
            self.assertEqual(int(row["difficulty_entry_1"]), 0, entry)    # helpers nobody targets: no heroic copy
        models = {int(m["CreatureID"]): (int(m["CreatureDisplayID"]), float(m["DisplayScale"]))
                  for m in self.reg.creature_template_models}
        self.assertEqual(models, {301825: (10553, 1.0), 301826: (4435, 1.0), 301827: (90927, 6.9)})
        # the looks (V): the shade, Cobrahn's serpent, the void disc at its scale
        self.assertIn("_piece(NIGHTMARE_SHADE, 'Nightmare Shade', DISPLAY_SHADE, 1.0)", self.text)
        self.assertIn("_piece(NIGHTMARE_SERPENT, 'Nightmare Serpent', DISPLAY_ECHO_SERPENT, 1.0)", self.text)
        self.assertIn("_piece(DEVOURED_DREAM, 'Devoured Dream', DISPLAY_SWALLOW_DISC, SWALLOW_DISC_SCALE)", self.text)

    def test_numbers(self):
        def amount(e):
            return e.base_points + e.die_sides

        gorged = self.spells[219894]
        self.assertEqual(int(gorged.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(amount(gorged.effects[0]), 25)
        self.assertEqual(gorged.raw_overrides["CumulativeAura"], 255)
        self.assertEqual(gorged.duration_ms, -1)
        # the burn: a resolve copy (Shadow) bound to the registry's resolve script
        burn = self.spells[219892]
        self.assertEqual(int(burn.school), _SCHOOL_SHADOW)
        self.assertEqual(int(burn.effects[0].type), _EFFECT_SCHOOL_DAMAGE)
        self.assertTrue(burn.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS)
        # the pull-out: the script's exact amount, no caster modifiers (Fed and Gorged never raise it)
        out = self.spells[219893]
        self.assertEqual(int(out.effects[0].type), _EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(out.effects[0].base_points, 0)
        self.assertTrue(out.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS)
        # the hold: a 45 s channel the Disciple wears, and the 45 s clock on each dreamer
        hold = self.spells[219891]
        self.assertEqual(hold.duration_ms, 45000)
        self.assertTrue(hold.raw_overrides["AttributesEx"] & _ATTR1_IS_CHANNELED)
        self.assertEqual(hold.raw_overrides["InterruptFlags"], 0)
        self.assertEqual(hold.raw_overrides["ChannelInterruptFlags"], 0)
        self.assertEqual(int(hold.effects[0].apply_aura), _AURA_DUMMY)
        self.assertEqual(self.spells[219896].duration_ms, 45000)
        self.assertEqual(int(self.spells[219890].effects[0].type), _EFFECT_DUMMY)
        # the C++ numbers these mirror
        for needle in ("kPullMs = 3000;", "kHoldMs = 45000;", "kBurnPct = 30.f;", "kPullOutPct = 50.f;",
                       "kGorgedPct = 25;", "kGorgedCeiling = 255;", "kSafeStartYd = 30.f;", "kSafeEndYd = 8.f;",
                       "kHealToPct = 40.f;", "kSwallowPct = 20.f;"):
            self.assertIn(needle, self.logic, needle)
        for needle in ("PULL_MS = 3000", "HOLD_MS = 45000", "BURN_PCT = 30", "PULL_OUT_PCT = 50", "GORGED_PCT = 25",
                       "STACK_LIMIT = 255", "HELPER_LEVEL = 60"):
            self.assertIn(needle, self.text, needle)

    def test_nothing_dispellable(self):
        # Gorged is not purgeable; nothing of the hard mode is a dispel
        for spell_id, s in self.spells.items():
            self.assertEqual(s.dispel, 0, spell_id)

    def test_looks(self):
        visuals = {s.raw_overrides.get("SpellVisualID_1", 0) for s in self.spells.values()}
        self.assertFalse(visuals & _NEVER_VISUALS)
        self.assertEqual(self.spells[219890].raw_overrides["SpellVisualID_1"], 10906)     # MU_SWALLOW_PULL
        self.assertEqual(self.spells[219891].raw_overrides["SpellVisualID_1"], 274)       # MU_AWAKENING
        self.assertEqual(self.spells[219893].raw_overrides["SpellVisualID_1"], 263)       # MU_OUT
        self.assertEqual(self.spells[219894].raw_overrides["SpellVisualID_1"], 4056)      # MU_GORGED
        self.assertEqual(self.spells[219895].raw_overrides["SpellVisualID_1"], 14991)     # DW_GHOST

    def test_disciple_lines_in_d9_rev(self):
        # the two lines D9's rev adds for this package (MutanusLogic.h SAY_DISCIPLE_SWALLOWED / _OUT_OF_TIME)
        rev = D9_REV.read_text(encoding="utf-8")
        self.assertIn("He has taken Naralex! I will hold the way. Finish it!", rev)
        self.assertIn("I cannot hold it! Out, all of you!", rev)
        self.assertFalse((REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
                          / "rev_mutanus_hard_mode_wailing_caverns.sql").exists())


if __name__ == "__main__":
    unittest.main()
