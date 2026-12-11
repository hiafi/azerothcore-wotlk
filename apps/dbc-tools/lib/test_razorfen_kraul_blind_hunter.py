"""
Razorfen Kraul build WP-D7, the Blind Hunter: source/npcs/razorfen_kraul/blind_hunter.py against its C++
(modules/mod-dungeon-bosses src/RazorfenKraul/BlindHunterLogic.h, boss_blind_hunter_rework.cpp) and the D7 SQL rev.

Checks:
  - the six spells sit in his slice (220710-220729 of the reservation) and the header names the same ids at the same
    offsets; no stock spell (Piercing Screech 16576, Blood Swoop 50922, Shock 12553, Hunter's Mark 1130, Frenzy 8269)
    is declared (they are look donors only);
  - the Screech bar is the header's 2 s, Shadow, not kickable (InterruptFlags 0, PreventionType 0) and carries V's
    screech look; the dive look is a self visual with V's dive id;
  - the dive hit and the Shock are exact-amount script hits (base points 0, die sides 0; the amount is the script's,
    rule 93), the dive in Shadow and the Shock in Nature, with the resolve attribute set;
  - Lost is a 4 s self aura of 25% more damage taken from every school; Sharpened Senses is a permanent 20% melee haste
    aura that stacks to the client's counter (CumulativeAura 255); both match the header's numbers and carry V's looks;
  - every aura text and tooltip is number-free (rule 99);
  - his binding: boss_blind_hunter_rework, SmartAI off, immunity 1977, 34,000 normal health on the level 27 warrior
    base 800 (the header's Health table), the stock DamageModifier and faction (not set);
  - the rev's creature_text equals creature_text_sql's rendering of the one boss emote.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_blind_hunter.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
LOGIC = MODULE_DIR / "BlindHunterLogic.h"
HEADER = MODULE_DIR / "RazorfenKraulRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
VISUALS = PACKAGE / "_visuals.py"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_blind_hunter_razorfen_kraul.sql"

SLICE = range(220710, 220730)
(SCREECH, DIVE_LOOK, DIVE_HIT, LOST, SENSES, SHOCK) = range(220710, 220716)
HUNTER = 4425
BASE_HP = 800                               # creature_classlevelstats basehp0, warrior level 27
IMMUNITY = 1977
SCHOOL_SHADOW, SCHOOL_NATURE = 32, 8        # the spell's school mask
SCHOOL_MASK_ALL = 127
STOCK_DONORS = (16576, 50922, 12553, 1130, 8269)
EMOTE = "screeches and listens..."


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "blind_hunter.py"):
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


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


def _flat(sql: str) -> str:
    """The statements of a rev without its comment lines, whitespace collapsed."""
    lines = [line for line in sql.splitlines() if not line.lstrip().startswith("--")]
    return re.sub(r"\s+", " ", " ".join(lines)).strip()


class BlindHunterDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == HUNTER]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SCREECH, SHOCK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+)", _logic())}
        self.assertEqual({SCREECH + n for n in header_ids}, set(mine))
        self.assertEqual(_logic_number("kSpellsUsed"), len(mine))
        self.assertIn("IdSlice constexpr kSpellsBlindHunter{ 220710, 220729 };", HEADER.read_text(encoding="utf-8"))
        for stock in STOCK_DONORS:
            self.assertNotIn(stock, self.all_spell_ids)

    def test_the_screech_bar(self):
        bar = self.spells[SCREECH]
        self.assertEqual(bar["cast_time_ms"], _logic_number("kScreechBarMs"))
        self.assertGreaterEqual(bar["cast_time_ms"], 1500)                  # rule 81: the 1.5 s floor
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)                    # it must land
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(bar["school"]), SCHOOL_SHADOW)
        self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("BH_SCREECH"))

    def test_the_dive(self):
        look = self.spells[DIVE_LOOK]
        self.assertEqual(_raw(look, "SpellVisualID_1"), _visual("BH_DIVE"))
        self.assertEqual(look["effect1"]["type"], 3)                        # an instant DUMMY, no handler
        hit = self.spells[DIVE_HIT]
        self.assertEqual(int(hit["school"]), SCHOOL_SHADOW)
        self.assertEqual(hit["cast_time_ms"], 0)

    def test_the_hits_are_exact_script_amounts(self):
        for sid, school in ((DIVE_HIT, SCHOOL_SHADOW), (SHOCK, SCHOOL_NATURE)):
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                effect = spell["effect1"]
                self.assertEqual(int(effect["type"]), int(EffectType.SCHOOL_DAMAGE))
                # the amount is the script's (CastCustomSpell base point 0 of the reference row), never a number here
                self.assertEqual((effect["base_points"], effect["die_sides"]), (0, 0))
                self.assertEqual(int(spell["school"]), school)
                self.assertTrue(_raw(spell, "Attributes"))                  # the resolve attribute set
                self.assertTrue(_raw(spell, "AttributesEx3"))               # always hits, not a proc, no caster mods
        self.assertEqual(_raw(self.spells[SHOCK], "SpellVisualID_1"), _visual("BH_SHOCK"))

    def test_lost(self):
        lost = self.spells[LOST]
        effect = lost["effect1"]
        self.assertEqual(lost["duration_ms"], _logic_number("kLostMs"))
        self.assertEqual(int(effect["apply_aura"]), int(AuraType.MOD_DAMAGE_PERCENT_TAKEN))
        self.assertEqual(effect["base_points"] + effect["die_sides"], 25)    # base 24 + 1 die side: 25 flat
        self.assertEqual(effect["base_points"], 24)
        self.assertEqual(effect["die_sides"], 1)
        self.assertEqual(int(effect["misc_value"]), SCHOOL_MASK_ALL)          # every school
        self.assertEqual(_raw(lost, "SpellVisualID_1"), _visual("BH_LOST"))
        self.assertEqual(_logic_number("kLostTakenPct"), 25)

    def test_sharpened_senses(self):
        senses = self.spells[SENSES]
        effect = senses["effect1"]
        self.assertEqual(senses["duration_ms"], -1)                           # for good, removed at a reset
        self.assertEqual(int(effect["apply_aura"]), int(AuraType.MOD_MELEE_HASTE))
        self.assertEqual(effect["base_points"] + 1, _logic_number("kHastePctPerStack"))
        self.assertEqual(effect["die_sides"], 1)
        self.assertEqual(_raw(senses, "CumulativeAura"), _logic_number("kHasteStackCeiling"))
        self.assertEqual(_raw(senses, "SpellVisualID_1"), _visual("BH_HASTE"))
        # a melee haste only: the Screech bar's length is the HoldStill's warning and must never shorten
        self.assertNotEqual(int(effect["apply_aura"]), int(AuraType.MOD_CASTING_SPEED_NOT_STACK))

    def test_aura_text_is_number_free(self):
        for sid in (LOST, SENSES):
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                for key in ("description", "aura_description", "tooltip"):
                    text = spell.get(key) or ""
                    self.assertNotRegex(text, r"[0-9$]", f"{sid} {key}")
                for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                    text = (spell.get("raw_overrides") or {}).get(column) or ""
                    self.assertNotRegex(str(text), r"[0-9$]", f"{sid} {column}")

    def test_the_binding(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_blind_hunter_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), IMMUNITY)
        self.assertNotIn("DamageModifier", cols)                            # the stock 1.7
        self.assertNotIn("faction", cols)
        header = HEADER.read_text(encoding="utf-8")
        health = int(re.search(r"kBlindHunter\{ (\d+), \d+ \}", header).group(1))
        self.assertEqual(health, 34000)
        self.assertGreaterEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), health)
        self.assertLessEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), health + 5)

    def test_the_rev_is_the_rendered_emote(self):
        spec = importlib.util.spec_from_file_location("rfk_common_d7", PACKAGE / "_common.py")
        c = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(c)
        lines = [c.boss_emote(0, EMOTE)]
        self.assertEqual(lines[0]["text"], "%s " + EMOTE)
        rendered = c.creature_text_sql(HUNTER, lines, "Blind Hunter - Screech")
        self.assertEqual(_flat(REV.read_text(encoding="utf-8")), _flat(rendered))
        self.assertEqual(lines[0]["type"], 41)                              # a boss emote
        match = re.search(r"TEXT_SCREECH\s*=\s*(\d+),", _logic())
        self.assertIsNotNone(match)
        self.assertEqual(lines[0]["group"], int(match.group(1)))

if __name__ == "__main__":
    unittest.main()
