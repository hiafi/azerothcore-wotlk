"""
Razorfen Downs build WP-D6H: The Long Cold's declarations (source/npcs/razorfen_downs/amnennar_hard_mode.py) against
its C++ (modules/mod-dungeon-bosses src/RazorfenDowns/TheLongColdLogic.h, RazorfenDownsRework.h kSpellsLongCold,
amnennar_hard_mode.cpp, go_coldbringers_phylactery.cpp) and the rulings: the ids at their offsets, the numbers both
sides, Deepening Cold's stack ceiling (CumulativeAura 255) and slow, the per-player storm slow (gear HM-Q1 A: a unit
aura with MOD_DECREASE_SPEED), number-free aura text (rule 99), the looks (WP-V's constants), the two helpers, the rev
(the texts against creature_text_sql of TEXTS, the Phylactery's pages against PHYLACTERY_TEXTS, every INSERT counted
against the live columns).

amnennar_hard_mode.py is loaded alone (a temporary package of _common.py, _visuals.py and that file), so the other
boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_the_long_cold.py
"""

from __future__ import annotations

import ast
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
from lib.dsl import registry  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
FILE = PACKAGE / "amnennar_hard_mode.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
LOGIC = MODULE_DIR / "TheLongColdLogic.h"
REWORK = MODULE_DIR / "RazorfenDownsRework.h"
PACKAGE_CPP = MODULE_DIR / "amnennar_hard_mode.cpp"
GO_CPP = MODULE_DIR / "go_coldbringers_phylactery.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_the_long_cold_razorfen_downs.sql"

FIRST = 221980
_SCHOOL_FROST = 16
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_DUMMY = 3
_EFFECT_APPLY_AURA = 6
_AURA_DUMMY = 4
_AURA_MOD_DECREASE_SPEED = 33
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
_MECHANIC_SNARE = 11

# The column counts of the rev's INSERTs: creature_text names all 13 live columns (SELECT 2026-12-12,
# information_schema); npc_text names 6 of its 90 (the rest keep their defaults).
INSERT_COLUMNS = {"creature_text": 13, "npc_text": 6}


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "razorfen_downs"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "amnennar_hard_mode.py"):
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


def _module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _cpp_enum(enum: str, base: str) -> dict[str, int]:
    text = LOGIC.read_text(encoding="utf-8")
    body = text[text.index(f"enum {enum}"):]
    body = body[:body.index("};")]
    return {k: int(v) for k, v in re.findall(rf"(\w+)\s*=\s*{re.escape(base)} \+ (\d+),", body)}


def _cpp_tune(name: str) -> str:
    found = re.findall(rf"\b{name}(?:\{{ | = )([^;}}]+)[}};]", LOGIC.read_text(encoding="utf-8"))
    assert len(found) == 1, (name, found)
    return found[0].strip()


def _assigned(name: str):
    """A top-level constant of the declaration file (a literal), read without running the file."""
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and node.targets[0].id == name:
            return node.value
    raise KeyError(name)


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers (the file itself only runs
    inside the package loader)."""
    common = _module(PACKAGE / "_common.py", "rfd_long_cold_common_under_test")
    lines = [getattr(common, call.func.id)(*[a.value for a in call.args]) for call in _assigned("TEXTS").elts]
    return common, lines, _assigned("TEXT_COMMENT").value


def _phylactery_texts() -> dict[int, str]:
    node = _assigned("PHYLACTERY_TEXTS")
    ids = {"PHYLACTERY_TEXT_OPEN": _assigned("PHYLACTERY_TEXT_OPEN").value,
           "PHYLACTERY_TEXT_ARMED": _assigned("PHYLACTERY_TEXT_ARMED").value}
    return {ids[k.id]: v.value for k, v in zip(node.keys, node.values)}


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    # adjacent SQL string literals concatenate ('a' 'b' is 'ab')
    text = re.sub(r"'\s*\n\s*'", "", text)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class RazorfenDownsTheLongColdTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}

    def test_spell_ids_match_the_header(self):
        cpp = {k: FIRST + v for k, v in _cpp_enum("TheLongColdSpells", "kSpellSlice.first").items()}
        self.assertEqual(len(cpp), 8)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"kSpellsLongCold\{ (\d+), (\d+) \}", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("221980", "222079")])
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('SPELL_')} = {value}\n", name)
        self.assertIn("kSpellsUsed = 8;", LOGIC.read_text(encoding="utf-8"))
        rework = REWORK.read_text(encoding="utf-8")
        for name, entry, py in (("NPC_RAMP_STORM", 301992, "RAMP_STORM"),
                                ("NPC_PHYLACTERY_GLOW_STALKER", 301995, "PHYLACTERY_GLOW_STALKER")):
            self.assertRegex(rework, rf"{name}\s*= {entry},")
            self.assertRegex(self.text, rf"\n{py} = {entry}\n")
        self.assertEqual(set(self.creatures), {301992, 301995})     # 301993 and 301994 reserved, undeclared

    def test_numbers_match_the_header(self):
        pairs = {
            "kColdSlowPctPerStack": ("COLD_SLOW_PCT_PER_STACK", 2), "kColdStackAmount": ("COLD_STACK_AMOUNT", 255),
            "kColdAuraMs": ("COLD_AURA_MS", 30000), "kRampStormSlowPct": ("RAMP_STORM_SLOW_PCT", 30),
            "kRampStormSlowMs": ("RAMP_STORM_SLOW_MS", 1500),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(self.spells[221981].duration_ms, 30000)
        self.assertEqual(self.spells[221985].duration_ms, 1500)
        for spell_id in (221983, 221986, 221987):
            self.assertEqual(self.spells[spell_id].duration_ms, -1, spell_id)
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertIn(f"kPhylacteryTextOpen = {_assigned('PHYLACTERY_TEXT_OPEN').value};", logic)
        self.assertIn(f"kPhylacteryTextArmed = {_assigned('PHYLACTERY_TEXT_ARMED').value};", logic)

    def test_deepening_cold(self):
        cold = self.spells[221981]
        self.assertEqual(cold.raw_overrides["CumulativeAura"], 255)    # an aura's stack count is a uint8: "no cap"
        effect = cold.effects[0]
        self.assertEqual(int(effect.type), _EFFECT_APPLY_AURA)
        self.assertEqual(int(effect.apply_aura), _AURA_MOD_DECREASE_SPEED)
        self.assertEqual(effect.base_points + effect.die_sides, -2)    # -2% a stack (section 10 #58 B)
        self.assertEqual((cold.dispel, cold.mechanic), (0, 0))
        self.assertTrue(cold.attributes & _ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(cold.school), _SCHOOL_FROST)

    def test_storm_slow_is_per_player(self):
        # Gear HM-Q1 A: Longclimb Greaves cut a MOD_DECREASE_SPEED unit aura the wearer alone owns: the rider is a
        # plain APPLY_AURA on one target (no area aura, no persistent area), cast per player by the registry.
        chill = self.spells[221985]
        effect = chill.effects[0]
        self.assertEqual(int(effect.type), _EFFECT_APPLY_AURA)
        self.assertEqual(int(effect.apply_aura), _AURA_MOD_DECREASE_SPEED)
        self.assertEqual(effect.base_points + effect.die_sides, -30)
        self.assertEqual(chill.mechanic, _MECHANIC_SNARE)
        self.assertEqual(chill.dispel, 0)
        self.assertIn(".Rider(LC::SPELL_RAMP_STORM_CHILL)", PACKAGE_CPP.read_text(encoding="utf-8"))

    def test_hits_and_looks(self):
        for spell_id in (221982, 221984):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(s.school), _SCHOOL_FROST, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
        self.assertEqual(int(self.spells[221980].effects[0].type), _EFFECT_DUMMY)
        for spell_id in (221983, 221986, 221987):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].apply_aura), _AURA_DUMMY, spell_id)
            self.assertFalse(s.attributes & _ATTR0_AURA_IS_DEBUFF, spell_id)
        visuals = _module(PACKAGE / "_visuals.py", "rfd_long_cold_visuals_under_test")
        expected = {221980: visuals.LC_CAST_DOWN, 221981: visuals.LC_DEEPENING_COLD, 221983: visuals.LC_STORM,
                    221986: visuals.AM_FROST_SLOW, 221987: visuals.LC_PHYLACTERY_GLOW}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        # every registry spell the package names is one of these
        package = PACKAGE_CPP.read_text(encoding="utf-8")
        for name in ("SPELL_RAMP_STORM_HIT", "SPELL_RAMP_STORM_CHILL", "SPELL_COLD_HIT", "SPELL_DEEPENING_COLD",
                     "SPELL_CAST_DOWN", "SPELL_COLD_CHANNEL", "SPELL_RAMP_STORM_LOOK"):
            self.assertIn(f"LC::{name}", package, name)
        self.assertIn("TheLongCold::SPELL_PHYLACTERY_GLOW", GO_CPP.read_text(encoding="utf-8"))
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_the_helpers(self):
        for entry, name in ((301992, "Blizzard"), (301995, "Coldbringer's Phylactery")):
            helper = self.creatures[entry]
            self.assertEqual(helper["name"], name)
            self.assertEqual(helper["ScriptName"], "")
            self.assertEqual(helper["unit_flags"] & 0x02000002, 0x02000002)  # not selectable, not attackable
            self.assertEqual((helper["minlevel"], helper["maxlevel"]), (37, 37))
            self.assertTrue(helper["flags_extra"] & 0x40)

    def test_rev(self):
        common, lines, comment = _texts()
        self.assertEqual([line["group"] for line in lines], [10, 11, 12, 13])
        self.assertEqual([line["type"] for line in lines], [14, 14, 14, 41])
        expected = common.creature_text_sql(7358, lines, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(" ".join(expected.split()), " ".join(rev.split()))
        for line in lines:
            self.assertIsNone(re.search(r"[0-9]", line["text"]), line["text"])
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("YELL_ARMED", 10), ("YELL_CAST_DOWN_1", 11), ("YELL_CAST_DOWN_2", 12),
                            ("EMOTE_RESUME", 13)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")
        statements = _statements(REV)
        joined = " ".join(statements)
        for text_id, text in _phylactery_texts().items():
            self.assertIsNone(re.search(r"[0-9]", text), text_id)
            sql = text.replace("'", "''")
            self.assertIn(f"({text_id}, '{sql}', '{sql}', 0, 0, 1)", joined, text_id)
        self.assertIn("DELETE FROM `npc_text` WHERE `ID` IN (900190, 900191)", statements)
        inserts = 0
        for s in statements:
            m = re.match(r"INSERT INTO `(\w+)` \((.*?)\) VALUES (.*)$", s)
            if not m:
                continue
            inserts += 1
            self.assertEqual(len(m.group(2).split(",")), INSERT_COLUMNS[m.group(1)], m.group(1))
        self.assertEqual(inserts, 2)
        self.assertNotIn("creature_template", rev.replace("creature_text", ""))  # template columns are dbc-tools'

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, PACKAGE_CPP, GO_CPP, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")
                self.assertNotIn("\t", line, f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
