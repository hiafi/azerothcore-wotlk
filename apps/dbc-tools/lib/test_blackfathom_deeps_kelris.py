"""
Blackfathom Deeps build WP-D6: Twilight Lord Kelris's declarations
(source/npcs/blackfathom_deeps/twilight_lord_kelris.py) against his C++ (modules/mod-dungeon-bosses
src/BlackfathomDeeps/KelrisLogic.h, BlackfathomDeepsRework.h kSpellsKelris, boss_kelris_rework.cpp) and the rulings:
the ids at their offsets, the numbers both sides, the kick table (Mind Blast kickable and Shadow; the Dream must land,
Nature), Lucid's two percents, number-free aura text (rule 99), the looks (WP-V's constants), the four units and the
texts rev against creature_text_sql of TEXTS and LIGHT_TEXTS.

twilight_lord_kelris.py is loaded alone (a temporary package of _common.py, _visuals.py and twilight_lord_kelris.py),
so the other boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_kelris.py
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

PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
FILE = PACKAGE / "twilight_lord_kelris.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
LOGIC = MODULE_DIR / "KelrisLogic.h"
REWORK = MODULE_DIR / "BlackfathomDeepsRework.h"
BOSS = MODULE_DIR / "boss_kelris_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_kelris_blackfathom_deeps.sql"

FIRST = 221300
_SCHOOL_NATURE = 8
_SCHOOL_SHADOW = 32
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_DUMMY = 3
_AURA_DUMMY = 4
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_HEALING_DONE_PERCENT = 136
_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
# KE_NIGHTMARE_CLOUD (SV 15199) is RISKY (_visuals.py): nothing here wears it; the drifters use the add display.
_NEVER_VISUALS = {15199}


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "blackfathom_deeps"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "twilight_lord_kelris.py"):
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


def _cpp_spells() -> dict[str, int]:
    text = LOGIC.read_text(encoding="utf-8")
    body = text[text.index("enum KelrisSpells"):]
    body = body[:body.index("};")]
    return {k: FIRST + int(v) for k, v in re.findall(r"(\w+)\s*=\s*kSpellSlice\.first \+ (\d+),", body)}


def _cpp_tune(name: str) -> str:
    found = re.findall(rf"\b{name}(?:\{{ | = )([^;}}]+)[}};]", LOGIC.read_text(encoding="utf-8"))
    assert len(found) == 1, (name, found)
    return found[0].strip()


def _texts():
    """TEXTS, TEXT_COMMENT, LIGHT_TEXTS and LIGHT_TEXT_COMMENT of the declaration file, rebuilt through _common's
    helpers (the file itself only runs inside the package loader)."""
    common = _module(PACKAGE / "_common.py", "bfd_kelris_common_under_test")
    found = {}
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            name = node.targets[0].id
            if name in ("TEXTS", "LIGHT_TEXTS"):
                found[name] = [getattr(common, call.func.id)(
                    *[getattr(common, a.id) if isinstance(a, ast.Name) else a.value for a in call.args])
                    for call in node.value.elts]
            elif name in ("TEXT_COMMENT", "LIGHT_TEXT_COMMENT"):
                found[name] = node.value.value
    return common, found


class BlackfathomDeepsKelrisTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_spells()
        self.assertEqual(len(cpp), 6)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"kSpellsKelris\{ (\d+), (\d+) \}", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("221300", "221359")])
        for spell_id in self.spells:
            self.assertTrue(221300 <= spell_id <= 221359, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('SPELL_')} = {value}\n", name)
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertIn("kSpellsUsed = 6;", logic)
        for name, entry in (("NPC_WAKING_LIGHT", 301943), ("NPC_NIGHTMARE", 301944), ("NPC_WAKING_NIGHTMARE", 301945),
                            ("NPC_WAKING_LIGHT_TWIN", 301946)):
            self.assertRegex(logic, rf"\b{name}\s*= {entry},")

    def test_numbers_match_the_header(self):
        pairs = {
            "kDreamCastMs": ("DREAM_CAST_MS", 1500), "kLucidMs": ("LUCID_MS", 10000),
            "kLucidPct": ("LUCID_PCT", 30), "kMindBlastCastMs": ("MIND_BLAST_CAST_MS", 2000),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(_cpp_tune("kMindBlastRangeYd"), "40.f")
        self.assertEqual(_cpp_tune("kDreamRangeYd"), "100.f")
        self.assertEqual(self.spells[221300].cast_time_ms, 1500)
        self.assertEqual(self.spells[221303].cast_time_ms, 2000)
        self.assertEqual(self.spells[221303].range_yards, 40.0)
        self.assertEqual(self.spells[221300].range_yards, 100.0)
        self.assertEqual(self.spells[221302].duration_ms, 10000)

    def test_kick_table(self):
        blast = self.spells[221303]
        self.assertEqual(blast.raw_overrides["InterruptFlags"], 15)
        self.assertEqual(blast.raw_overrides["PreventionType"], 1)
        self.assertEqual(int(blast.school), _SCHOOL_SHADOW)
        dream = self.spells[221300]
        self.assertEqual(dream.raw_overrides["InterruptFlags"], 0)       # must land (rule 83)
        self.assertEqual(dream.raw_overrides["PreventionType"], 0)
        self.assertEqual(int(dream.school), _SCHOOL_NATURE)
        for spell_id in (221300, 221303):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_DUMMY, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx2"] & 0x20000, spell_id)
        boss = BOSS.read_text(encoding="utf-8")
        self.assertIn("uint32(SPELL_MIND_BLAST), Tune::kMindBlastKickPriority", boss)
        self.assertIn(".kickable = false", boss)
        self.assertEqual(self.spells[221302].dispel, 0)          # Lucid is not dispellable

    def test_lucid(self):
        lucid = self.spells[221302]
        auras = [int(e.apply_aura) for e in lucid.effects]
        self.assertEqual(auras, [_AURA_MOD_DAMAGE_PERCENT_DONE, _AURA_MOD_HEALING_DONE_PERCENT])
        self.assertEqual([e.base_points for e in lucid.effects], [30, 30])
        self.assertEqual(lucid.effects[0].misc_value, 127)
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_hits(self):
        for spell_id in (221301, 221304):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(s.school), _SCHOOL_SHADOW, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)

    def test_looks(self):
        visuals = _module(PACKAGE / "_visuals.py", "bfd_kelris_visuals_under_test")
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        self.assertEqual(self.spells[221303].raw_overrides["SpellVisualID_1"], visuals.KE_MIND_BLAST)
        self.assertEqual(self.spells[221305].raw_overrides["SpellVisualID_1"], visuals.KE_LIGHT)
        self.assertEqual((visuals.KE_MIND_BLAST, visuals.KE_LIGHT), (3057, 7402))
        look = self.spells[221305]
        self.assertEqual(int(look.effects[0].apply_aura), _AURA_DUMMY)
        self.assertEqual(look.duration_ms, -1)
        self.assertTrue(look.attributes & _ATTR0_DO_NOT_DISPLAY)
        icons = {221300: 44, 221303: 95, 221302: 123}
        for spell_id, icon in icons.items():
            self.assertEqual(self.spells[spell_id].spell_icon_id, icon, spell_id)

    def test_the_units(self):
        boss = BOSS.read_text(encoding="utf-8")
        visuals = _module(PACKAGE / "_visuals.py", "bfd_kelris_visuals_units")
        expected = {
            301943: ("Waking Light", "npc_bfd_kelris_light_rework"),
            301944: ("Nightmare", "npc_bfd_kelris_nightmare_rework"),
            301945: ("Waking Nightmare", "npc_bfd_waking_nightmare_rework"),
            301946: ("Waking Light", "npc_bfd_kelris_light_rework"),
        }
        for entry, (name, script) in expected.items():
            unit = self.creatures[entry]
            self.assertEqual(unit["name"], name, entry)
            self.assertEqual(unit["ScriptName"], script, entry)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", boss)
            self.assertEqual((unit["minlevel"], unit["maxlevel"]), (24, 24), entry)
            self.assertEqual(unit["lootid"], 0, entry)
            self.assertFalse(unit["flags_extra"] & 0x1, entry)            # never INSTANCE_BIND
            self.assertTrue(unit["flags_extra"] & 0x40, entry)            # no XP
        for entry in (301943, 301944, 301946):                           # helpers: never a target
            self.assertEqual(self.creatures[entry]["unit_flags"] & 0x02000002, 0x02000002, entry)
            self.assertEqual(self.creatures[entry]["DamageModifier"], 0.0, entry)
        waker = self.creatures[301945]
        self.assertEqual(waker["faction"], 128)
        self.assertEqual(waker["unit_flags"], 0)
        self.assertEqual(waker["flags_extra"] & 0x06000000, 0x06000000)   # rule 29
        # warrior 24 basehp0 651 (SELECT 2026-12-11): about the script's 800
        self.assertAlmostEqual(651 * waker["HealthModifier"], 800, delta=5)
        self.assertEqual(_cpp_tune("kWakingHealth"), "800, 7500")
        models = {int(m["CreatureID"]): int(m["CreatureDisplayID"]) for m in self.reg.creature_template_models}
        self.assertEqual(models[301943], visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertEqual(models[301946], visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertEqual(models[301944], visuals.DISPLAY_WAKING_NIGHTMARE)
        self.assertEqual(models[301945], visuals.DISPLAY_WAKING_NIGHTMARE)
        kelris = self.creatures.get(4832)
        if kelris is not None:
            self.assertEqual(kelris["ScriptName"], "boss_kelris_rework")

    def test_rev_texts(self):
        common, found = _texts()
        lines, light = found["TEXTS"], found["LIGHT_TEXTS"]
        self.assertEqual([(line["group"], line["type"]) for line in lines], [(3, 41)])
        self.assertEqual(lines[0]["text"], "%s draws $n into his meditation!")
        self.assertEqual([(line["group"], line["type"]) for line in light], [(0, 12)])
        self.assertIn("$n", light[0]["text"])
        rev = " ".join(REV.read_text(encoding="utf-8").split())
        for entry, rows, comment in ((4832, lines, found["TEXT_COMMENT"]),
                                     (301943, light, found["LIGHT_TEXT_COMMENT"])):
            expected = common.creature_text_sql(entry, rows, comment)
            self.assertIn(" ".join(expected.split()), rev)
            for line in rows:
                self.assertIsNone(re.search(r"[0-9]", line["text"]), line["text"])
        # His stock groups 0-2 are never touched by the rev.
        self.assertNotRegex(rev, r"`CreatureID` = 4832 AND `GroupID` IN")
        self.assertIn("`CreatureID` = 4832 AND `GroupID` = 3;", rev)
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("TEXT_AGGRO", 0), ("TEXT_SLEEP", 1), ("TEXT_DEATH", 2), ("TEXT_DREAM", 3),
                            ("LIGHT_TEXT_MARK", 0)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, BOSS, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")
                self.assertNotIn("\t", line, f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
