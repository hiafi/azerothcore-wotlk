"""
Blackfathom Deeps build WP-D1, Baron Aquanis: source/npcs/blackfathom_deeps/baron_aquanis.py against its C++
(modules/mod-dungeon-bosses src/BlackfathomDeeps/BaronAquanisLogic.h, boss_baron_aquanis_rework.cpp) and the D1 SQL
rev.

Checks:
  - the twelve spells sit in his slice (221000-221059 of the reservation) and the header names the same ids at the same
    offsets; no stock spell (Frostbolt 15043, Frost Nova 14907, the look donors) is declared;
  - the Surge bar is the header's 6 s, Physical and must land (InterruptFlags 0, PreventionType 0); the Frostbolt bar is
    the header's 3 s, Frost and kickable (InterruptFlags 15, silence prevention), at an enemy; never the same school
    (rule 26);
  - the Swell and Surge hits are resolve copies (Frost) with V's looks; the Frostbolt and Waterlogged hits
    are exact-amount script hits (base points 0, die sides 0) in Frost;
  - the two slows: Magic, -50% movement, 4 s and until dispelled (the header's kSlowPct, kSlowMs);
  - Waterlogged stacks to the header's ceiling (CumulativeAura 255), is not dispellable and lasts the fight;
  - the looks carry V's visuals, and the header's flood disc display is V's DISPLAY_ROCK_FLOOD_DISC;
  - every aura text and tooltip is number-free (rule 99);
  - his binding: S0's (boss_baron_aquanis_rework, level 23 elite) with his model row at V's scale 5; the rock stalker
    301922 is an invisible helper inside his creature slice;
  - the rev's creature_text equals creature_text_sql's rendering of TEXTS (group numbers as the header's), and the rev
    carries his movement row (Flight 1, Rooted 1) with its INSERT values counted against the live columns.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_baron_aquanis.py
"""

from __future__ import annotations

import importlib.util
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
LOGIC = MODULE_DIR / "BaronAquanisLogic.h"
HEADER = MODULE_DIR / "BlackfathomDeepsRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
VISUALS = PACKAGE / "_visuals.py"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_baron_aquanis_blackfathom_deeps.sql"

SLICE = range(221000, 221060)
(SWELL_HIT, FLOOD_LOOK, SURGE_BAR, SURGE_HIT, CALM_LOOK, FROSTBOLT, FROSTBOLT_HIT, FROSTBOLT_SLOW,
 FROSTBOLT_SLOW_HEROIC, SPAT_BACK, WATERLOGGED, WATERLOGGED_HIT) = range(221000, 221012)
BARON = 12876
ROCK_STALKER = 301922
SCHOOL_NORMAL, SCHOOL_FROST = 1, 16          # the spell's school mask
DISPEL_MAGIC = 1
STOCK_DONORS = (15043, 14907, 37730, 37427, 40100, 35929, 37850, 35499, 6136)
TEXT_COLUMNS = 13       # creature_text (SHOW COLUMNS 2026-12-11)
MOVEMENT_COLUMNS = 8    # creature_template_movement (SHOW COLUMNS 2026-12-11)


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "blackfathom_deeps"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "baron_aquanis.py"):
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


def _module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _logic() -> str:
    return LOGIC.read_text(encoding="utf-8")


def _logic_number(name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(\d+)(?:\.\d*f)?;", _logic())
    assert match, name
    return int(match.group(1))


def _logic_nh(name: str) -> tuple[int, int]:
    match = re.search(rf"\b{name}\{{ (\d+), (\d+) \}};", _logic())
    assert match, name
    return int(match.group(1)), int(match.group(2))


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


def _value_tuples(insert: str) -> list[list[str]]:
    """The VALUES tuples of one INSERT, split on the commas outside quotes."""
    body = insert.split("VALUES", 1)[1]
    tuples = []
    for match in re.finditer(r"\((?:[^()']|'(?:[^']|'')*')*\)", body):
        fields = re.findall(r"\s*('(?:[^']|'')*'|[^,]+)", match.group(0)[1:-1])
        tuples.append([f.strip() for f in fields])
    return tuples


class BaronAquanisDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == BARON]
        cls.templates = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = [m for m in reg.creature_template_models if int(m["CreatureID"]) in (BARON, ROCK_STALKER)]

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SWELL_HIT, WATERLOGGED_HIT + 1)))
        self.assertEqual(id_blocks.out_of_reservation("blackfathom_deeps", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+)", _logic())}
        self.assertEqual({SWELL_HIT + n for n in offsets}, set(mine))
        self.assertEqual(_logic_number("kSpellsUsed"), len(mine))
        self.assertIn("IdSlice constexpr kSpellsBaron{ 221000, 221059 };", HEADER.read_text(encoding="utf-8"))
        for stock in STOCK_DONORS:
            self.assertNotIn(stock, self.all_spell_ids)

    def test_the_bars(self):
        surge = self.spells[SURGE_BAR]
        self.assertEqual(surge["cast_time_ms"], _logic_number("kSurgeBarMs"))
        self.assertEqual(_raw(surge, "InterruptFlags"), 0)                  # it must land
        self.assertEqual(_raw(surge, "PreventionType"), 0)
        self.assertEqual(int(surge["school"]), SCHOOL_NORMAL)
        bolt = self.spells[FROSTBOLT]
        self.assertEqual(bolt["cast_time_ms"], _logic_number("kFrostboltCastMs"))
        self.assertEqual(_raw(bolt, "InterruptFlags"), 15)                  # the kick
        self.assertEqual(_raw(bolt, "PreventionType"), 1)
        self.assertEqual(int(bolt["school"]), SCHOOL_FROST)
        self.assertNotEqual(int(surge["school"]), int(bolt["school"]))      # rule 26: a kick never locks the Surge
        self.assertEqual(_raw(bolt, "SpellVisualID_1"), _visual("BA_FROSTBOLT"))
        for bar in (surge, bolt):
            self.assertGreaterEqual(bar["cast_time_ms"], 1500)              # rule 81: the 1.5 s floor
            self.assertTrue(_raw(bar, "AttributesEx2") & 0x00020000)        # DO_NOT_RESET_COMBAT_TIMERS
            self.assertEqual(_raw(bar, "DefenseType"), 0)

    def test_the_resolve_copies(self):
        for sid, visual in ((SWELL_HIT, "BA_SWELL_BURST"), (SURGE_HIT, "BA_SURGE")):
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                self.assertEqual(int(spell["effect1"]["type"]), int(EffectType.SCHOOL_DAMAGE))
                self.assertEqual(int(spell["school"]), SCHOOL_FROST)
                self.assertEqual(_raw(spell, "SpellVisualID_1"), _visual(visual))
                self.assertTrue(_raw(spell, "AttributesEx3"))

    def test_the_script_hits_are_exact_amounts(self):
        for sid in (FROSTBOLT_HIT, WATERLOGGED_HIT):
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                effect = spell["effect1"]
                self.assertEqual(int(effect["type"]), int(EffectType.SCHOOL_DAMAGE))
                self.assertEqual((effect["base_points"], effect["die_sides"]), (0, 0))
                self.assertEqual(int(spell["school"]), SCHOOL_FROST)
                self.assertTrue(_raw(spell, "Attributes"))                  # the resolve attribute set
                self.assertTrue(_raw(spell, "AttributesEx3"))

    def test_the_slows(self):
        normal_ms, heroic_ms = _logic_nh("kSlowMs")
        self.assertEqual((normal_ms, heroic_ms), (4000, 0))
        pct = _logic_number("kSlowPct")
        for sid, duration in ((FROSTBOLT_SLOW, normal_ms), (FROSTBOLT_SLOW_HEROIC, -1)):
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                effect = spell["effect1"]
                self.assertEqual(spell["duration_ms"], duration)
                self.assertEqual(int(spell["dispel"]), DISPEL_MAGIC)        # the dispel list
                self.assertEqual(int(effect["apply_aura"]), int(AuraType.MOD_DECREASE_SPEED))
                self.assertEqual(effect["base_points"] + effect["die_sides"], -pct)
                self.assertEqual(_raw(spell, "SpellVisualID_1"), _visual("BA_CHILLED"))

    def test_waterlogged(self):
        aura = self.spells[WATERLOGGED]
        self.assertEqual(aura["duration_ms"], -1)
        self.assertEqual(int(aura.get("dispel") or 0), 0)
        self.assertEqual(_raw(aura, "CumulativeAura"), _logic_number("kWaterloggedCeiling"))
        self.assertEqual(_raw(aura, "SpellVisualID_1"), _visual("BA_SPAT_BUBBLE"))
        self.assertTrue(int(aura.get("attributes") or 0) & 0x20000000)      # NO_IMMUNITIES: through Divine Shield

    def test_the_looks(self):
        self.assertEqual(_raw(self.spells[FLOOD_LOOK], "SpellVisualID_1"), _visual("BA_SWELL"))
        self.assertEqual(_raw(self.spells[CALM_LOOK], "SpellVisualID_1"), _visual("BA_CALM"))
        self.assertEqual(_raw(self.spells[SPAT_BACK], "SpellVisualID_1"), _visual("BA_SPAT"))
        self.assertEqual(self.spells[FLOOD_LOOK]["duration_ms"], -1)
        self.assertEqual(_logic_number("kFloodDiscDisplay"), _visual("DISPLAY_ROCK_FLOOD_DISC"))

    def test_aura_text_is_number_free(self):
        for sid in self.spells:
            with self.subTest(spell=sid):
                spell = self.spells[sid]
                for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                    text = (spell.get("raw_overrides") or {}).get(column) or ""
                    self.assertNotRegex(str(text), r"[0-9$]", f"{sid} {column}")

    def test_the_binding_and_the_stalker(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_baron_aquanis_rework")
        self.assertEqual((cols["minlevel"], cols["maxlevel"], cols["rank"]), (23, 23, 1))
        self.assertNotIn("faction", cols)
        visuals = _module("bfd_visuals_d1", VISUALS)
        baron = [m for m in self.models if int(m["CreatureID"]) == BARON]
        self.assertEqual(len(baron), 1)
        self.assertEqual(int(baron[0]["CreatureDisplayID"]), visuals.DISPLAY_BARON)
        self.assertAlmostEqual(float(baron[0]["DisplayScale"]), visuals.BARON_SCALE)
        self.assertEqual(float(visuals.BARON_SCALE), float(re.search(r"kScale = (\d+(?:\.\d*)?)f;", _logic())
                                                             .group(1)))
        stalker = self.templates[ROCK_STALKER]
        self.assertEqual(stalker["name"], "Baron's Rock")
        self.assertTrue(int(stalker["unit_flags"]) & 0x02000000)           # not selectable
        self.assertIn(f"NPC_ROCK_STALKER            = {ROCK_STALKER},", _logic())
        self.assertIn("IdSlice constexpr kCreaturesBaron{ 301922, 301925 };", HEADER.read_text(encoding="utf-8"))
        rock = [m for m in self.models if int(m["CreatureID"]) == ROCK_STALKER]
        self.assertEqual(int(rock[0]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)

    def test_the_rev(self):
        common = _module("bfd_common_d1", PACKAGE / "_common.py")
        own = (PACKAGE / "baron_aquanis.py").read_text(encoding="utf-8")
        texts = []
        for kind, group, text in re.findall(r"^\s+(yell|boss_emote)\((\d+), '([^']+)'\),", own, re.M):
            texts.append(getattr(common, kind)(int(group), text))
        self.assertEqual(len(texts), 5)
        comment = re.search(r"^TEXT_COMMENT = '([^']+)'", own, re.M).group(1)
        rendered = common.creature_text_sql(BARON, texts, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(_flat(rendered), _flat(rev))
        # The groups are the header's (BaronAquanisTexts).
        for name, group in (("TEXT_AGGRO", 0), ("TEXT_SWELL", 1), ("TEXT_SURGE_YELL", 2), ("TEXT_SURGE_EMOTE", 3),
                            ("TEXT_DEATH", 4)):
            self.assertEqual(int(re.search(rf"\b{name}\s*=\s*(\d+),", _logic()).group(1)), group)
        self.assertEqual([t["type"] for t in texts], [14, 41, 14, 41, 14])
        # Every INSERT's values against the live column counts; each DELETE sits right before its INSERT.
        statements = [s.strip() for s in _flat(rev).split(";") if s.strip()]
        inserts = [s for s in statements if s.startswith("INSERT")]
        self.assertEqual(len(inserts), 2)
        for insert, columns in zip(inserts, (TEXT_COLUMNS, MOVEMENT_COLUMNS)):
            header = insert.split("VALUES", 1)[0]
            self.assertEqual(header.count("`") // 2 - 1, columns)           # minus the table name
            for values in _value_tuples(insert):
                self.assertEqual(len(values), columns, values)
        for i, statement in enumerate(statements):
            if statement.startswith("INSERT"):
                self.assertTrue(statements[i - 1].startswith("DELETE"))
        self.assertIn("(12876, 1, 1, 1, 1, NULL, NULL, NULL)", _flat(rev))


if __name__ == "__main__":
    unittest.main()
