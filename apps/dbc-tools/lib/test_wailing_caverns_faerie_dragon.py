"""
Wailing Caverns build WP-D6, the Deviate Faerie Dragon: source/npcs/wailing_caverns/deviate_faerie_dragon.py against its
C++ (modules/mod-dungeon-bosses src/WailingCaverns/DeviateFaerieDragonLogic.h, boss_deviate_faerie_dragon_rework.cpp).

Checks:
  - the five spells sit in the dragon's slice (219710-219729 of the reservation) and the header names the same ids; the
    stalker 301785 is in his creature slice; no stock spell (Blink 1953, Poison Breath 48133) is declared;
  - the breath's bar is 2 s (the header's kMistWarnMs), Nature, not kickable (InterruptFlags 0, PreventionType 0) and
    carries V's breath look; the two hits are resolve copies (Arcane and Nature); the two self visuals carry V's blink
    and fog ids;
  - his binding: boss_deviate_faerie_dragon_rework, SmartAI off, immunity 1977, the stock DamageModifier, no faction,
    16,000 normal health on the level 19 warrior base 449 (the header's Health table);
  - the stalker: a level 19 helper nobody can target, the invisible stalker display, no script, no heroic copy.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_faerie_dragon.py
"""

from __future__ import annotations

import math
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
LOGIC = MODULE_DIR / "DeviateFaerieDragonLogic.h"
HEADER = MODULE_DIR / "WailingCavernsRework.h"
SCRIPT = MODULE_DIR / "boss_deviate_faerie_dragon_rework.cpp"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(219710, 219730)
(PHASE_SHIFT, PHASE_SHIFT_HIT, MIST_CAST, MIST_HIT, MIST_FOG) = range(219710, 219715)
STALKER = 301785
DRAGON = 5912
BASE_HP = 449
IMMUNITY = 1977                             # U7 B: _common IMMUNITY_WC_BOSS (fear, horror, stun; F-1a)
RESOLVE = "spell_boss_mechanics_resolve"
SCHOOL_ARCANE, SCHOOL_NATURE = 64, 8        # the spell's school mask (SPELL_SCHOOL_MASK_ARCANE, _NATURE)


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "wailing_caverns"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "deviate_faerie_dragon.py"):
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


def _logic() -> str:
    return LOGIC.read_text(encoding="utf-8")


def _logic_number(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+);", _logic())
    assert match, name
    return int(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class FaerieDragonDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == DRAGON]
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8") if SCRIPT.exists() else ""

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(PHASE_SHIFT, MIST_FOG + 1)))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns", {"spell": mine, "creature": [STALKER]}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+)", _logic())}
        self.assertEqual({PHASE_SHIFT + n for n in header_ids}, set(mine))
        self.assertEqual(_logic_number("kSpellsUsed"), len(mine))
        self.assertEqual(_logic_number("NPC_DREAM_MIST_STALKER"), STALKER)
        self.assertIn("IdSlice constexpr kSpellsFaerieDragon{ 219710, 219729 };", HEADER.read_text(encoding="utf-8"))
        # Stock Blink 1953 and Poison Breath 48133 are look donors, never declared.
        for stock in (1953, 48133):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_the_breath_bar(self):
        bar = self.spells[MIST_CAST]
        self.assertEqual(bar["cast_time_ms"], _logic_number("kMistWarnMs"))
        self.assertGreaterEqual(bar["cast_time_ms"], 1500)                  # rule 81: the 1.5 s floor
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)                    # it must land
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(bar["school"]), SCHOOL_NATURE)
        self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("FD_MIST"))

    def test_the_hits_are_resolve_copies(self):
        for sid, school in ((PHASE_SHIFT_HIT, SCHOOL_ARCANE), (MIST_HIT, SCHOOL_NATURE)):
            with self.subTest(spell=sid):
                self.assertIn((sid, RESOLVE), self.scripts)
                self.assertEqual(int(self.spells[sid]["school"]), school)
        # the numbers are the registry's (the script's), never a base point here
        for sid in (PHASE_SHIFT_HIT, MIST_HIT):
            self.assertEqual(self.spells[sid]["effect1"]["base_points"], 0)

    def test_looks(self):
        self.assertEqual(_raw(self.spells[PHASE_SHIFT], "SpellVisualID_1"), _visual("FD_BLINK"))
        self.assertEqual(_raw(self.spells[MIST_FOG], "SpellVisualID_1"), _visual("FD_FOG"))
        for sid in (PHASE_SHIFT, MIST_FOG):
            self.assertEqual(self.spells[sid]["effect1"]["type"], 3)          # an instant DUMMY, no handler
        # SV 94052 is V's minted row; the never-wired looks are not used (V's test pins them)
        self.assertEqual(_visual("FD_MIST"), 94052)
        self.assertNotIn(_raw(self.spells[MIST_CAST], "SpellVisualID_1"), (12437, 10713, 15199))

    def test_the_binding(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_deviate_faerie_dragon_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), IMMUNITY)
        self.assertNotIn("DamageModifier", cols)                            # the stock 1.7
        self.assertNotIn("faction", cols)
        header = HEADER.read_text(encoding="utf-8")
        health = int(re.search(r"kFaerieDragon\{ (\d+), \d+ \}", header).group(1))
        self.assertEqual(health, 16000)
        self.assertGreaterEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), health)
        self.assertLessEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), health + 5)
        if self.cpp:
            self.assertIn("RegisterDungeonReworkCreatureAI(boss_deviate_faerie_dragon_rework", self.cpp)

    def test_the_stalker(self):
        row = self.rows[STALKER]
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (19, 19))
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)                # not selectable
        self.assertTrue(int(row["unit_flags"]) & 0x2)                       # not attackable
        self.assertEqual(float(row["DamageModifier"]), 0.0)
        self.assertIn(row.get("ScriptName", ""), ("", None))
        self.assertEqual(int(row["difficulty_entry_1"]), 0)                 # nobody targets it: no heroic body
        self.assertEqual(int(row["lootid"]), 0)


if __name__ == "__main__":
    unittest.main()
