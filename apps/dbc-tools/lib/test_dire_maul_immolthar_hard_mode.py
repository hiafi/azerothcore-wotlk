"""
Dire Maul build WP-D9H, Chain Him Yourselves: source/npcs/dire_maul/immolthar_hard_mode.py against its C++ (modules/
mod-dungeon-bosses src/DireMaul/ImmoltharHardModeLogic.h, immolthar_hard_mode.cpp).

Checks:
  - the spells sit in D9H's slice (217900-217901 of 217900-217959) and ImmoltharHardModeLogic.h names the same ids and
    count; the creature 301682 sits in the reservation and the header names it;
  - Forge the Chain's burn is a script-valued Arcane hit: no caster modifiers, never misses, never redirected or
    reflected, no dispel; the C++ casts it with the header's 12%;
  - the heated chain is a hidden channeled look on the forger with WP-V's IM_CHAIN_HEAT, the header's life, off on a
    map change; the stock look rows the visuals survey ruled out are never wired;
  - the heat stalker is a not selectable, not attackable helper with no loot and the invisible stalker skin;
  - no SQL rev (the lines are D9's rev).

Loads only this WP's file beside the shared modules (the sibling WPs' files are theirs to test).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_immolthar_hard_mode.py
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
HEADER = MODULE_DIR / "ImmoltharHardModeLogic.h"
SCRIPT = MODULE_DIR / "immolthar_hard_mode.cpp"
SQL_DIR = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217900, 217960)
FORGE_BURN, FORGE_HEAT = 217900, 217901
FORGE_HEAT_STALKER = 301682

EFFECT_SCHOOL_DAMAGE = 2
AURA_DUMMY = 4
ATTR0_DO_NOT_DISPLAY = 0x00000080
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR1_IS_CHANNELED = 0x00000004
ATTR1_NO_REDIRECTION = 0x00000008
ATTR1_NO_REFLECTION = 0x00000080
ATTR2_IGNORE_LINE_OF_SIGHT = 0x00000004
ATTR3_ALWAYS_HIT = 0x00040000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
SCHOOL_ARCANE = 64


def _load():
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "immolthar_hard_mode.py"):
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


def _invisible_stalker() -> int:
    match = re.search(r"^DISPLAY_INVISIBLE_STALKER\s*=\s*(\d+)", (PACKAGE / "_common.py").read_text(encoding="utf-8"),
                      re.M)
    assert match
    return int(match.group(1))


class ChainHimYourselvesDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) == FORGE_HEAT_STALKER}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models
                      if int(e["CreatureID"]) == FORGE_HEAT_STALKER}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, [FORGE_BURN, FORGE_HEAT])
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        self.assertIn("kSpellsChainHim{ 217900, 217959 }", (MODULE_DIR / "DireMaulRework.h").read_text(
            encoding="utf-8"))
        self.assertIn("SPELL_FORGE_BURN    = kSpellsChainHim.first + 0", _header())
        self.assertIn("SPELL_FORGE_HEAT    = kSpellsChainHim.first + 1", _header())
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))

    def test_creature(self):
        self.assertEqual(sorted(self.creatures), [FORGE_HEAT_STALKER])
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": [FORGE_HEAT_STALKER]}), [])
        self.assertEqual(int(_header_number("NPC_FORGE_HEAT")), FORGE_HEAT_STALKER)
        c = self.creatures[FORGE_HEAT_STALKER]
        self.assertEqual(int(c["lootid"]), 0)
        self.assertEqual(int(c["unit_flags"]) & 0x02000002, 0x02000002)     # not selectable, not attackable
        self.assertEqual(c["ScriptName"], "")
        self.assertEqual(int(self.models[FORGE_HEAT_STALKER]["CreatureDisplayID"]), _invisible_stalker())
        self.assertIn("NPC_FORGE_HEAT", self.cpp)

    def test_forge_burn(self):
        s = self.spells[FORGE_BURN]
        self.assertEqual(s["school"], SCHOOL_ARCANE)
        self.assertEqual(s["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(s["effect1"]["base_points"]), 0)
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_ALWAYS_HIT)
        self.assertTrue(_raw(s, "AttributesEx2") & ATTR2_IGNORE_LINE_OF_SIGHT)
        self.assertTrue(_raw(s, "AttributesEx7") & 0x40)    # DONT_CAUSE_SPELL_PUSHBACK: the forge stays 5 s (m1)
        ex1 = _raw(s, "AttributesEx")
        self.assertEqual(ex1 & (ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION), ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION)
        self.assertEqual(int(s.get("dispel", 0) or 0), 0)
        self.assertEqual(_header_number("kForgeBurnPct"), 12.0)
        self.assertEqual(int(_header_number("kForgeBurnTickMs")), 1000)
        self.assertIn("CastCustomSpell(p, SPELL_FORGE_BURN", self.cpp)
        self.assertIn("fight.RefFlatOn(p, Tune::kForgeBurnPct)", self.cpp)

    def test_heated_chain(self):
        s = self.spells[FORGE_HEAT]
        self.assertEqual(s["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertTrue(_raw(s, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertTrue(s["attributes"] & ATTR0_DO_NOT_DISPLAY)
        self.assertTrue(s["attributes"] & ATTR0_NO_IMMUNITIES)
        self.assertEqual(int(s.get("dispel", 0) or 0), 0)
        self.assertEqual(s["duration_ms"], int(_header_number("kHeatChannelMs")))
        self.assertEqual(_raw(s, "AuraInterruptFlags"), AURA_INTERRUPT_CHANGE_MAP)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("IM_CHAIN_HEAT"))
        self.assertIn("CastSpell(target, SPELL_FORGE_HEAT", self.cpp)

    def test_no_wrong_looks(self):
        # The stock look rows the visuals survey ruled out (handoff s3.10) are never wired.
        for spell_id, s in self.spells.items():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), (7434, 672, 8629, 8372, 7597), spell_id)

    def test_no_sql_rev(self):
        # The Summoners' hard mode lines and his snap emote's fixed half are D9's rev; D9H writes no SQL.
        self.assertFalse(list(SQL_DIR.glob("rev_immolthar_hard_mode*.sql")))
        d9 = (SQL_DIR / "rev_immolthar_dire_maul.sql").read_text(encoding="utf-8")
        self.assertIn("We are spent. Run, strangers.", d9)


if __name__ == "__main__":
    unittest.main()
