"""
Blackfathom Deeps build WP-D3, Lady Sarevess: source/npcs/blackfathom_deeps/lady_sarevess.py against its C++
(modules/mod-dungeon-bosses src/BlackfathomDeeps/LadySarevessLogic.h, boss_lady_sarevess_rework.cpp) and the D3 SQL rev.

Checks:
  - the thirteen spells sit in her slice (221120-221179 of the reservation) and the header names the same ids at the
    same offsets; no stock spell (Shoot 6660, Forked Lightning 8435, Frost Nova 865, Slow 246) is declared;
  - the two helpers (301930 Lightning Rod, 301931 Tornado) are KIT_HELPER rows with no script and no heroic template,
    with V's rod model at ROD_SCALE and the invisible stalker; the header names the same entries;
  - the Forked Lightning bar is the header's 3 s, Nature, not kickable (InterruptFlags 0, PreventionType 0) and carries
    V's look; the mark is the header's 3 s;
  - the own arrow hit and the thunder are exact-amount script hits (base points 0, die sides 0), Frost and Nature;
  - Chilled is a 50% Magic slow, 6 s on normal and until dispelled on heroic, with V's look;
  - the lockouts: Struck is a hidden 1 s aura; the toss is a straight knock up at the header's vertical speed and a
    hidden 2 s aura; the tornado look is a lasting aura with V's tornado;
  - every aura text and tooltip is number-free (rule 99);
  - her binding is S0's (boss_lady_sarevess_rework, SmartAI off, immunity 1977, 44,000 normal health on paladin 23
    base 533), the stock DamageModifier and faction (not set);
  - the registry tags equal G1's drill tags (MechanicDrill.h kBfdTagSa*) when the BM source is beside the core;
  - the rev's creature_text equals creature_text_sql's rendering of the one boss emote.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_lady_sarevess.py
"""

from __future__ import annotations

import importlib.util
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
from lib.dsl import AuraType, EffectType, registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
LOGIC = MODULE_DIR / "LadySarevessLogic.h"
HEADER = MODULE_DIR / "BlackfathomDeepsRework.h"
DRILL = REPO_ROOT / "modules" / "mod-boss-mechanics" / "src" / "MechanicDrill.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
VISUALS = PACKAGE / "_visuals.py"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lady_sarevess_blackfathom_deeps.sql"

SLICE = range(221120, 221180)
(MARK, ARROW, BURST, CHILLED, CHILLED_H, FORK_CAST, FORK_LINE, THUNDER, STRUCK, ROD_SHATTER, TORNADO_LOOK,
 TORNADO_HIT, TORNADO_TOSS) = range(221120, 221133)
SAREVESS = 4831
ROD, TORNADO = 301930, 301931
BASE_HP = 533                               # creature_classlevelstats basehp0, paladin level 23
IMMUNITY = 1977
SCHOOL_FROST, SCHOOL_NATURE = 16, 8         # the spell's school mask
DISPEL_MAGIC = 1
STOCK_DONORS = (6660, 8435, 865, 246)
EMOTE = "%s calls the storm down through her arrows!"
HELPER_FLAGS = 0x2 | 0x02000000             # UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE
ATTR0_HIDDEN = 0x80 | 0x100                 # DO_NOT_DISPLAY | DO_NOT_LOG
G1_TAGS = {"TAG_SA_ARROWS": "kBfdTagSaArrows", "TAG_SA_ROD": "kBfdTagSaRod", "TAG_SA_FORK": "kBfdTagSaFork",
           "TAG_SA_FORK_H": "kBfdTagSaForkH", "TAG_SA_LINK": "kBfdTagSaLink", "TAG_SA_TORNADO": "kBfdTagSaTornado"}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "blackfathom_deeps"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "lady_sarevess.py"):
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
    match = re.search(rf"\b{name}\s*=\s*(\d+)(?:\.\d*f)?;", _logic())
    assert match, name
    return int(match.group(1))


def _logic_tag(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*kTagBlock\.first \+ (\d+),", _logic())
    assert match, name
    return 940 + int(match.group(1))


def _visual(name: str) -> int | float:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+(?:\.\d+)?)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    value = values[name]
    return float(value) if "." in value else int(value)


def _flat(sql: str) -> str:
    """The statements of a rev without its comment lines, whitespace collapsed."""
    lines = [line for line in sql.splitlines() if not line.lstrip().startswith("--")]
    return re.sub(r"\s+", " ", " ".join(lines)).strip()


class LadySarevessDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == SAREVESS]
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(MARK, TORNADO_TOSS + 1)))
        self.assertEqual(id_blocks.out_of_reservation("blackfathom_deeps", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+)", _logic())}
        self.assertEqual({MARK + n for n in header_ids}, set(mine))
        self.assertEqual(_logic_number("kSpellsUsed"), len(mine))
        self.assertIn("IdSlice constexpr kSpellsSarevess{ 221120, 221179 };", HEADER.read_text(encoding="utf-8"))
        for stock in STOCK_DONORS:
            self.assertNotIn(stock, self.all_spell_ids)

    def test_the_helpers(self):
        self.assertEqual(set(self.rows), {ROD, TORNADO})
        self.assertEqual(_logic_number("NPC_SA_ROD"), ROD)
        self.assertEqual(_logic_number("NPC_SA_TORNADO"), TORNADO)
        self.assertIn("IdSlice constexpr kCreaturesSarevess{ 301930, 301933 };", HEADER.read_text(encoding="utf-8"))
        for entry in (ROD, TORNADO):
            with self.subTest(entry=entry):
                row = self.rows[entry]
                self.assertEqual(int(row["unit_flags"]) & HELPER_FLAGS, HELPER_FLAGS)
                self.assertEqual(row["ScriptName"], "")
                self.assertEqual(row.get("AIName", ""), "")
                self.assertFalse(int(row.get("difficulty_entry_1") or 0))     # helpers get no heroic template
                self.assertFalse(int(row["flags_extra"]) & 0x80)                # not a trigger: players must see it
        self.assertEqual(self.models[ROD]["CreatureDisplayID"], _visual("DISPLAY_SAREVESS_ROD"))
        self.assertAlmostEqual(float(self.models[ROD]["DisplayScale"]), float(_visual("ROD_SCALE")))
        self.assertEqual(self.models[TORNADO]["CreatureDisplayID"], _visual("DISPLAY_INVISIBLE_STALKER"))

    def test_the_fork_bar_and_the_mark(self):
        bar = self.spells[FORK_CAST]
        self.assertEqual(bar["cast_time_ms"], _logic_number("kCastMs"))
        self.assertGreaterEqual(bar["cast_time_ms"], 1500)                  # rule 7: the 1.5 s floor
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)                    # it must land
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(bar["school"]), SCHOOL_NATURE)
        self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("SA_FORKED"))
        self.assertEqual(bar["name"], "Forked Lightning")                   # keeps the stock name (S:487)
        mark = self.spells[MARK]
        self.assertEqual(mark["duration_ms"], _logic_number("kMarkMs"))
        self.assertEqual(int(mark["effect1"]["apply_aura"]), int(AuraType.DUMMY))

    def test_the_hits_are_exact_script_amounts(self):
        for sid, school in ((ARROW, SCHOOL_FROST), (THUNDER, SCHOOL_NATURE)):
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                effect = spell["effect1"]
                self.assertEqual(int(effect["type"]), int(EffectType.SCHOOL_DAMAGE))
                self.assertEqual((effect["base_points"], effect["die_sides"]), (0, 0))
                self.assertEqual(int(spell["school"]), school)
                self.assertTrue(_raw(spell, "AttributesEx3"))               # always hits, not a proc, no caster mods
        self.assertEqual(_raw(self.spells[ARROW], "SpellVisualID_1"), _visual("SA_FROST_ARROW"))
        for sid, school in ((BURST, SCHOOL_FROST), (FORK_LINE, SCHOOL_NATURE), (TORNADO_HIT, SCHOOL_NATURE)):
            with self.subTest(resolve=sid):
                spell = self.spells[sid]
                self.assertEqual(int(spell["effect1"]["type"]), int(EffectType.SCHOOL_DAMAGE))
                self.assertEqual(int(spell["school"]), school)

    def test_chilled(self):
        for sid, duration in ((CHILLED, _logic_number("kChilledMs")), (CHILLED_H, -1)):
            with self.subTest(spell=sid):
                chilled = self.spells[sid]
                effect = chilled["effect1"]
                self.assertEqual(int(effect["apply_aura"]), int(AuraType.MOD_DECREASE_SPEED))
                self.assertEqual(effect["base_points"] + effect["die_sides"], -_logic_number("kChilledSlowPct"))
                self.assertEqual(int(chilled["dispel"]), DISPEL_MAGIC)
                self.assertEqual(chilled["duration_ms"], duration)
                self.assertEqual(_raw(chilled, "SpellVisualID_1"), _visual("SA_CHILLED"))
        self.assertEqual(_logic_number("kChilledSlowPct"), 50)

    def test_the_lockouts_and_looks(self):
        struck = self.spells[STRUCK]
        self.assertEqual(struck["duration_ms"], _logic_number("kStruckMs"))
        self.assertEqual(int(struck["attributes"]) & ATTR0_HIDDEN, ATTR0_HIDDEN)
        self.assertEqual(int(struck["effect1"]["apply_aura"]), int(AuraType.DUMMY))
        toss = self.spells[TORNADO_TOSS]
        knock = toss["effect1"]
        self.assertEqual(int(knock["type"]), int(EffectType.KNOCK_BACK))
        self.assertEqual((knock["base_points"] + knock["die_sides"]) // 10, _logic_number("kTossSpeedZ"))
        self.assertEqual(int(knock["misc_value"]), 0)                       # straight up
        self.assertEqual(toss["duration_ms"], _logic_number("kTossLockMs"))
        self.assertEqual(int(toss["effect2"]["apply_aura"]), int(AuraType.DUMMY))
        self.assertEqual(int(toss["attributes"]) & ATTR0_HIDDEN, ATTR0_HIDDEN)
        look = self.spells[TORNADO_LOOK]
        self.assertEqual(look["duration_ms"], -1)
        self.assertEqual(_raw(look, "SpellVisualID_1"), _visual("SA_TORNADO"))
        shatter = self.spells[ROD_SHATTER]
        self.assertEqual(int(shatter["effect1"]["type"]), int(EffectType.DUMMY))
        self.assertEqual(_raw(shatter, "SpellVisualID_1"), _visual("SA_FORKED"))

    def test_aura_text_is_number_free(self):
        for sid in self.spells:
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                for key in ("description", "aura_description", "tooltip"):
                    self.assertNotRegex(spell.get(key) or "", r"[0-9$]", f"{sid} {key}")
                for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                    text = (spell.get("raw_overrides") or {}).get(column) or ""
                    self.assertNotRegex(str(text), r"[0-9$]", f"{sid} {column}")

    def test_the_binding(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_lady_sarevess_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), IMMUNITY)
        self.assertNotIn("DamageModifier", cols)                            # the stock 1.7
        self.assertNotIn("faction", cols)
        header = HEADER.read_text(encoding="utf-8")
        health = int(re.search(r"kSarevess\{ (\d+), \d+ \}", header).group(1))
        self.assertEqual(health, 44000)
        self.assertGreaterEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), health)
        self.assertLessEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), health + 5)

    def test_the_tags_are_g1s(self):
        if not DRILL.exists():
            self.skipTest("mod-boss-mechanics source not beside the core")
        drill = DRILL.read_text(encoding="utf-8")
        for mine, g1 in G1_TAGS.items():
            with self.subTest(tag=mine):
                match = re.search(rf"\b{g1}\s*=\s*(\d+);", drill)
                self.assertIsNotNone(match, g1)
                self.assertEqual(_logic_tag(mine), int(match.group(1)))

    def test_the_rev_is_the_rendered_emote(self):
        spec = importlib.util.spec_from_file_location("bfd_common_d3", PACKAGE / "_common.py")
        c = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(c)
        lines = [c.boss_emote(2, EMOTE)]
        self.assertEqual(lines[0]["text"], EMOTE)
        rendered = c.creature_text_sql(SAREVESS, lines, "Lady Sarevess - Forked Lightning (Blackfathom Deeps build D3)")
        self.assertEqual(_flat(REV.read_text(encoding="utf-8")), _flat(rendered))
        self.assertEqual(lines[0]["type"], 41)                              # a boss emote
        match = re.search(r"EMOTE_SA_FORK\s*=\s*(\d+),", _logic())
        self.assertIsNotNone(match)
        self.assertEqual(lines[0]["group"], int(match.group(1)))
        # the stock yells (groups 0 and 1) are kept: the rev never touches them
        self.assertNotRegex(REV.read_text(encoding="utf-8"), r"`GroupID` (IN|= [01]\b)")


if __name__ == "__main__":
    unittest.main()
