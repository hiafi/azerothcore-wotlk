"""
Blackfathom Deeps build WP-D5: Lorgus Jett's declarations (source/npcs/blackfathom_deeps/lorgus_jett.py) against his
C++ (modules/mod-dungeon-bosses src/BlackfathomDeeps/LorgusJettLogic.h, BlackfathomDeepsRework.h kSpellsLorgus,
boss_lorgus_jett_rework.cpp) and the rulings: the ids at their offsets, the numbers both sides, the kick table (the
bolt and the recast kickable and Nature; Static not dispellable; the shield Magic), the stack auras, Grounded's
percent, number-free aura text (rule 99), the looks (WP-V's constants; none of the WRONG Overload ones), the two
totems and the texts rev against creature_text_sql of TEXTS.

lorgus_jett.py is loaded alone (a temporary package of _common.py, _visuals.py and lorgus_jett.py), so the other boss
files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_lorgus_jett.py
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
FILE = PACKAGE / "lorgus_jett.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
LOGIC = MODULE_DIR / "LorgusJettLogic.h"
REWORK = MODULE_DIR / "BlackfathomDeepsRework.h"
BOSS = MODULE_DIR / "boss_lorgus_jett_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lorgus_jett_blackfathom_deeps.sql"

FIRST = 221240
_SCHOOL_NATURE = 8
_EFFECT_SCHOOL_DAMAGE = 2
_AURA_DUMMY = 4
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
# VR's WRONG Overload looks (_visuals.py #28 A): 29768's SV 7678 and 61869's SV 13035. Neither is wired here.
_NEVER_VISUALS = {7678, 13035}


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "blackfathom_deeps"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "lorgus_jett.py"):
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
    body = text[text.index("enum LorgusJettSpells"):]
    body = body[:body.index("};")]
    return {k: FIRST + int(v) for k, v in re.findall(r"(\w+)\s*=\s*kSpellSlice\.first \+ (\d+),", body)}


def _cpp_tune(name: str) -> str:
    found = re.findall(rf"\b{name}(?:\{{ | = )([^;}}]+)[}};]", LOGIC.read_text(encoding="utf-8"))
    assert len(found) == 1, (name, found)
    return found[0].strip()


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers (the file itself only runs
    inside the package loader). A name argument is read from _common (TEXT_TYPE_BOSS_EMOTE)."""
    common = _module(PACKAGE / "_common.py", "bfd_lorgus_common_under_test")
    lines = comment = None
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            if node.targets[0].id == "TEXTS":
                lines = [getattr(common, call.func.id)(
                    *[getattr(common, a.id) if isinstance(a, ast.Name) else a.value for a in call.args])
                    for call in node.value.elts]
            elif node.targets[0].id == "TEXT_COMMENT":
                comment = node.value.value
    return common, lines, comment


class BlackfathomDeepsLorgusJettTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_spells()
        self.assertEqual(len(cpp), 11)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"kSpellsLorgus\{ (\d+), (\d+) \}", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("221240", "221299")])
        for spell_id in self.spells:
            self.assertTrue(221240 <= spell_id <= 221299, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('SPELL_')} = {value}\n", name)
        self.assertIn("kSpellsUsed = 11;", LOGIC.read_text(encoding="utf-8"))
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertRegex(logic, r"NPC_STORMCALL_TOTEM\s*= 301940,")
        self.assertRegex(logic, r"NPC_GROUNDING_TOTEM\s*= 301941,")

    def test_numbers_match_the_header(self):
        pairs = {
            "kBoltCastMs": ("BOLT_CAST_MS", 3000), "kRecastCastMs": ("RECAST_CAST_MS", 3000),
            "kStaticMs": ("STATIC_MS", 10000), "kGroundedMs": ("GROUNDED_MS", 8000),
            "kGroundedPct": ("GROUNDED_PCT", 50),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(_cpp_tune("kBoltRangeYd"), "40.f")
        self.assertEqual(self.spells[221243].cast_time_ms, 3000)
        self.assertEqual(self.spells[221248].cast_time_ms, 3000)
        self.assertEqual(self.spells[221243].range_yards, 40.0)

    def test_heroic_flat_zap_and_hold_match_the_header(self):
        """T-3 (T-1 Q1 C): the heroic zap is a flat 15% (no growth with Static) and bots hold at 2 Static, heroic 6;
        the notes say what the header builds."""
        self.assertEqual(_cpp_tune("kZapPct"), "8.f, 15.f")
        self.assertEqual(_cpp_tune("kZapCountedStatic"), "3, 0")
        self.assertEqual(_cpp_tune("kHoldAtStatic"), "2, 6")
        flat = re.sub(r"'\s+'", "", self.text)       # the notes' implicit string joins
        self.assertIn("Heroic: the zap is a flat 15%", flat)
        self.assertIn("hold their attacks on him at 2 (heroic 6)", flat)
        self.assertIn("heroic a flat 15%", flat)
        self.assertNotIn("heroic no cap). Bots", flat)

    def test_kick_table(self):
        for spell_id in (221243, 221248):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 15, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 1, spell_id)
            self.assertEqual(int(s.school), _SCHOOL_NATURE, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx2"] & 0x20000, spell_id)
        self.assertEqual(self.spells[221240].dispel, 1)          # the shield is Magic: the purge
        self.assertEqual(self.spells[221241].dispel, 0)          # Static is not dispellable
        self.assertEqual(self.spells[221247].dispel, 0)          # Grounded is not
        boss = BOSS.read_text(encoding="utf-8")
        self.assertIn("uint32(SPELL_LIGHTNING_BOLT), Tune::kBoltKickPriority", boss)
        self.assertIn("uint32(SPELL_SHIELD_RECAST), Tune::kRecastKickPriority", boss)
        self.assertIn("d.purges.emplace_back(uint32(NPC_LORGUS), uint32(SPELL_LIGHTNING_SHIELD)", boss)

    def test_auras(self):
        shield = self.spells[221240]
        self.assertEqual(int(shield.effects[0].apply_aura), _AURA_DUMMY)
        self.assertEqual(shield.raw_overrides["CumulativeAura"], 255)
        self.assertEqual(shield.duration_ms, -1)
        self.assertTrue(shield.raw_overrides["AttributesEx4"] & 0x40)    # not stealable
        static = self.spells[221241]
        self.assertEqual(int(static.effects[0].apply_aura), _AURA_DUMMY)
        self.assertEqual(static.raw_overrides["CumulativeAura"], 255)
        self.assertEqual(static.duration_ms, 10000)
        self.assertTrue(static.attributes & _ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(static.attributes & _ATTR0_NO_IMMUNITIES)
        grounded = self.spells[221247]
        self.assertEqual(int(grounded.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(grounded.effects[0].base_points, 50)
        self.assertEqual(grounded.effects[0].misc_value, 127)
        self.assertEqual(grounded.duration_ms, 8000)
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_hits(self):
        # the resolve copies: the registry's own spell for the shapes and the per-target hits
        for spell_id in (221242, 221244, 221245, 221249):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(s.school), _SCHOOL_NATURE, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)

    def test_looks(self):
        visuals = _module(PACKAGE / "_visuals.py", "bfd_lorgus_visuals_under_test")
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        expected = {221240: visuals.LJ_SHIELD, 221241: visuals.LJ_STATIC, 221243: 173, 221246: visuals.LJ_OVERLOAD,
                    221247: visuals.LJ_GROUNDED, 221248: 37, 221249: 173, 221250: visuals.LJ_STRIKE}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        self.assertEqual((visuals.LJ_SHIELD, visuals.LJ_OVERLOAD), (90751, 94119))
        icons = {221240: 19, 221241: 122, 221243: 62, 221247: 1677, 221248: 19}
        for spell_id, icon in icons.items():
            self.assertEqual(self.spells[spell_id].spell_icon_id, icon, spell_id)

    def test_the_totems(self):
        boss = BOSS.read_text(encoding="utf-8")
        for entry, name, script in ((301940, "Stormcall Totem", "npc_bfd_stormcall_totem_rework"),
                                    (301941, "Grounding Totem", "npc_bfd_grounding_totem_rework")):
            totem = self.creatures[entry]
            self.assertEqual(totem["name"], name)
            self.assertEqual(totem["ScriptName"], script)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", boss)
            self.assertEqual(totem["type"], 11)
            self.assertEqual(totem["faction"], 128)
            self.assertEqual((totem["minlevel"], totem["maxlevel"]), (24, 24))
            self.assertEqual(totem["rank"], 0)
            self.assertEqual(totem["DamageModifier"], 0.0)
            self.assertEqual(totem["lootid"], 0)
            self.assertFalse(totem["flags_extra"] & 0x1)                    # never INSTANCE_BIND
            self.assertTrue(totem["flags_extra"] & 0x40)                    # no XP
            self.assertEqual(totem["flags_extra"] & 0x06000000, 0x06000000)  # rule 29
        # warrior 24 basehp0 651 (SELECT 2026-12-11): about the script's own numbers
        self.assertAlmostEqual(651 * self.creatures[301940]["HealthModifier"], 600, delta=5)
        self.assertAlmostEqual(651 * self.creatures[301941]["HealthModifier"], 8000, delta=5)
        self.assertEqual(int(_cpp_tune("kGroundingHealth")), 8000)
        self.assertNotIn(301942, self.creatures)                            # spare
        lorgus = self.creatures.get(12902)
        if lorgus is not None:
            self.assertEqual(lorgus["ScriptName"], "boss_lorgus_jett_rework")

    def test_rev_texts(self):
        common, lines, comment = _texts()
        self.assertEqual([line["group"] for line in lines], [0, 1, 2, 3])
        self.assertEqual([line["type"] for line in lines], [14, 41, 14, 14])
        self.assertTrue(lines[1]["text"].startswith("%s's "))
        expected = common.creature_text_sql(12902, lines, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(" ".join(expected.split()), " ".join(rev.split()))
        for line in lines:
            self.assertIsNone(re.search(r"[0-9]", line["text"]), line["text"])
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("TEXT_AGGRO", 0), ("TEXT_OVERLOAD", 1), ("TEXT_RECAST", 2), ("TEXT_DEATH", 3)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, BOSS, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")
                self.assertNotIn("\t", line, f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
