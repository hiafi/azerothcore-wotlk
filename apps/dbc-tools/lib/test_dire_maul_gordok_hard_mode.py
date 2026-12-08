"""
Dire Maul build WP-D15H, Da Court: source/npcs/dire_maul/gordok_hard_mode.py against its C++ (modules/
mod-dungeon-bosses src/DireMaul/GordokHardModeLogic.h, gordok_hard_mode.cpp).

Checks:
  - the spells sit in D15H's slice (218340-218344 of 218340-218459) and GordokHardModeLogic.h names the same ids and
    count; the knights 301735-301739 sit in the reservation and the header names them in favor order;
  - Out of Bounds is a Fire resolve copy and the C++ registers it with the header's 50% and tag 616;
  - the Yank's mark is a 1.5 s dummy debuff on the player with WP-V's HM_YANK, not dispellable, off on a map change;
    the drag's hit and the sprung trap's hit are script-valued (no caster modifiers, never miss, never redirected or
    reflected, no dispel), Physical and Frost, cast with the header's 30% and 90%;
  - the sudden death pulse is a look with WP-V's HM_SUDDEN;
  - the knights: ogre faction 45, not selectable, not attackable, no loot, no XP, no assist calls, the stock
    henchmen's skins, the C++ AI's ScriptName;
  - no SQL rev (the lines are D15's rev).

Loads only this WP's file beside the shared modules (the sibling WPs' files are theirs to test).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_gordok_hard_mode.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "GordokHardModeLogic.h"
SCRIPT = MODULE_DIR / "gordok_hard_mode.cpp"
SQL_DIR = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(218340, 218460)
OUT_OF_BOUNDS, YANK_MARK, YANK_HIT, YANK_TRAP_HIT, SUDDEN_LOOK = range(218340, 218345)
KNIGHTS = {301735: ("Guard Mol'dar", 11561), 301736: ("Stomper Kreeg", 11545), 301737: ("Guard Fengus", 11561),
           301738: ("Guard Slip'kik", 11561), 301739: ("Captain Kromcrush", 11564)}

EFFECT_SCHOOL_DAMAGE = 2
AURA_DUMMY = 4
ATTR0_DO_NOT_DISPLAY = 0x00000080
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR1_NO_REDIRECTION = 0x00000008
ATTR1_NO_REFLECTION = 0x00000080
ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
ATTR3_ALWAYS_HIT = 0x00040000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
SCHOOL_NORMAL = 1
SCHOOL_FIRE = 4
SCHOOL_FROST = 16
FACTION_OGRE = 45
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_DONT_CALL_ASSISTANCE = 0x02000000
FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS = 0x04000000


def _load():
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "gordok_hard_mode.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        t = id_blocks
        return registry.load_class_package(
            package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class DaCourtDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in KNIGHTS}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models
                      if int(e["CreatureID"]) in KNIGHTS}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, [OUT_OF_BOUNDS, YANK_MARK, YANK_HIT, YANK_TRAP_HIT, SUDDEN_LOOK])
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        self.assertIn("kSpellsDaCourt{ 218340, 218459 }", (MODULE_DIR / "DireMaulRework.h").read_text(
            encoding="utf-8"))
        for name, offset in (("SPELL_OUT_OF_BOUNDS", 0), ("SPELL_YANK_MARK", 1), ("SPELL_YANK_HIT", 2),
                             ("SPELL_YANK_TRAP_HIT", 3), ("SPELL_SUDDEN_LOOK", 4)):
            self.assertRegex(_header(), rf"{name}\s*= kSpellSlice\.first \+ {offset},")
        self.assertIn("IdSlice constexpr kSpellSlice = DireMaulRework::kSpellsDaCourt;", _header())
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))

    def test_knights(self):
        self.assertEqual(sorted(self.creatures), sorted(KNIGHTS))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": sorted(KNIGHTS)}), [])
        for name, entry in (("NPC_KNIGHT_MOLDAR", 301735), ("NPC_KNIGHT_KREEG", 301736),
                            ("NPC_KNIGHT_FENGUS", 301737), ("NPC_KNIGHT_SLIPKIK", 301738),
                            ("NPC_KNIGHT_KROMCRUSH", 301739)):
            self.assertEqual(int(_header_number(name)), entry)
        self.assertIn("struct npc_dm_court_knight", self.cpp)
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_dm_court_knight", self.cpp)
        for entry, (name, display) in KNIGHTS.items():
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertEqual(int(c["faction"]), FACTION_OGRE)
            self.assertEqual(int(c["unit_flags"]) & 0x02000002, 0x02000002)     # not selectable, not attackable
            self.assertEqual(int(c["lootid"]), 0)
            self.assertEqual(float(c["DamageModifier"]), 0.0)
            extra = int(c["flags_extra"])
            self.assertTrue(extra & FLAGS_EXTRA_NO_XP)
            self.assertTrue(extra & FLAGS_EXTRA_DONT_CALL_ASSISTANCE)
            self.assertTrue(extra & FLAGS_EXTRA_IGNORE_ALL_ASSISTANCE_CALLS)
            self.assertEqual(c["ScriptName"], "npc_dm_court_knight")
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), display)

    def test_out_of_bounds(self):
        s = self.spells[OUT_OF_BOUNDS]
        self.assertEqual(s["school"], SCHOOL_FIRE)
        self.assertEqual(s["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(_header_number("kOutOfBoundsPct"), 50.0)
        self.assertEqual(int(_header_number("kOutOfBoundsTickMs")), 1000)
        self.assertEqual(int(_header_number("kTagOutOfBounds")), 616)
        self.assertIn(".Spell(SPELL_OUT_OF_BOUNDS)", self.cpp)
        self.assertIn(".Damage(Tune::kOutOfBoundsPct)", self.cpp)

    def test_yank_mark(self):
        s = self.spells[YANK_MARK]
        self.assertEqual(s["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertTrue(s["attributes"] & ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(s["attributes"] & ATTR0_NO_IMMUNITIES)
        self.assertFalse(s["attributes"] & ATTR0_DO_NOT_DISPLAY)
        self.assertEqual(int(s.get("dispel", 0) or 0), 0)
        self.assertEqual(s["duration_ms"], int(_header_number("kYankMarkMs")))
        self.assertEqual(_raw(s, "AuraInterruptFlags"), AURA_INTERRUPT_CHANGE_MAP)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("HM_YANK"))
        self.assertIn("boss->CastSpell(target, SPELL_YANK_MARK, true)", self.cpp)

    def _script_hit(self, spell_id: int, school: int):
        s = self.spells[spell_id]
        self.assertEqual(s["school"], school)
        self.assertEqual(s["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(s["effect1"]["base_points"]), 0)
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_ALWAYS_HIT)
        self.assertTrue(_raw(s, "AttributesEx2") & ATTR2_IGNORE_LINE_OF_SIGHT)
        ex1 = _raw(s, "AttributesEx")
        self.assertEqual(ex1 & (ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION), ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION)
        self.assertEqual(int(s.get("dispel", 0) or 0), 0)

    def test_yank_hits(self):
        self._script_hit(YANK_HIT, SCHOOL_NORMAL)
        self._script_hit(YANK_TRAP_HIT, SCHOOL_FROST)
        self.assertEqual(_header_number("kYankPct"), 30.0)
        self.assertEqual(_header_number("kYankTrapPct"), 90.0)
        self.assertIn("boss->CastCustomSpell(player, SPELL_YANK_HIT", self.cpp)
        self.assertIn("fight.RefFlatOn(player, pct)", self.cpp)
        self.assertIn("caster->CastCustomSpell(player, SPELL_YANK_TRAP_HIT", self.cpp)
        self.assertIn("fight.RefFlatOn(player, Tune::kYankTrapPct)", self.cpp)

    def test_sudden_look(self):
        s = self.spells[SUDDEN_LOOK]
        self.assertTrue(s["attributes"] & ATTR0_DO_NOT_DISPLAY)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("HM_SUDDEN"))
        self.assertIn("boss->CastSpell(boss, SPELL_SUDDEN_LOOK, true)", self.cpp)

    def test_no_sql_rev(self):
        # The round calls, the cheating call and the sudden death yell are D15's rev; D15H writes no SQL.
        self.assertFalse(list(SQL_DIR.glob("rev_gordok_hard_mode*.sql")))
        self.assertFalse(list(SQL_DIR.glob("rev_da_court*.sql")))
        d15 = (SQL_DIR / "rev_king_gordok_dire_maul.sql").read_text(encoding="utf-8")
        for line in ("Round one! Da Door and da Chase!", "Last round! Da Whole Court!",
                     "Out of da circle! Dat is cheating!", "Da king not lose! Da king get ANGRY!"):
            self.assertIn(line, d15)


if __name__ == "__main__":
    unittest.main()
