"""
Blackfathom Deeps build WP-D7: Old Serra'kis's declarations (source/npcs/blackfathom_deeps/old_serrakis.py) against his
C++ (modules/mod-dungeon-bosses src/BlackfathomDeeps/OldSerrakisLogic.h, BlackfathomDeepsRework.h kSpellsSerrakis,
boss_old_serrakis_rework.cpp) and the rulings: the ids at their offsets, the numbers both sides, the kick table
(nothing kickable, both bars must land, Bleeding not dispellable), the breath (water breathing, not a debuff),
Bleeding's refflat percent, number-free aura text (rule 99), the looks (WP-V's constants; none of the WRONG ones), the
two creatures and the texts rev against creature_text_sql of TEXTS.

old_serrakis.py is loaded alone (a temporary package of _common.py, _visuals.py and old_serrakis.py), so the other
boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_old_serrakis.py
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
FILE = PACKAGE / "old_serrakis.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
LOGIC = MODULE_DIR / "OldSerrakisLogic.h"
REWORK = MODULE_DIR / "BlackfathomDeepsRework.h"
BOSS = MODULE_DIR / "boss_old_serrakis_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_old_serrakis_blackfathom_deeps.sql"

FIRST = 221360
_SCHOOL_PHYSICAL = 1
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_DUMMY = 3
_AURA_DUMMY = 4
_AURA_PERIODIC_DAMAGE = 3
_AURA_WATER_BREATHING = 82
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
# VR's WRONG looks (_visuals.py, handoff s3.10): 3783 (Threshalisk Charge), 8750 (Rush), 633 (Water Breathing 7178),
# 11789, and the one-shot bleed 372. None is wired here.
_NEVER_VISUALS = {3783, 8750, 633, 7178, 11789, 372}


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "blackfathom_deeps"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "old_serrakis.py"):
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
    body = text[text.index("enum OldSerrakisSpells"):]
    body = body[:body.index("};")]
    return {k: FIRST + int(v) for k, v in re.findall(r"(\w+)\s*=\s*kSpellSlice\.first \+ (\d+),", body)}


def _cpp_tune(name: str) -> str:
    found = re.findall(rf"\b{name}(?:\{{ | = )([^;}}]+)[}};]", LOGIC.read_text(encoding="utf-8"))
    assert len(found) == 1, (name, found)
    return found[0].strip()


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers (the file itself only runs
    inside the package loader)."""
    common = _module(PACKAGE / "_common.py", "bfd_serrakis_common_under_test")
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


class BlackfathomDeepsOldSerrakisTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}
        cls.models = {int(m["CreatureID"]): m for m in cls.reg.creature_template_models}

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_spells()
        self.assertEqual(len(cpp), 13)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"kSpellsSerrakis\{ (\d+), (\d+) \}", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("221360", "221419")])
        for spell_id in self.spells:
            self.assertTrue(221360 <= spell_id <= 221419, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('SPELL_')} = {value}\n", name)
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertIn("kSpellsUsed = 13;", logic)
        self.assertRegex(logic, r"NPC_FRENZIED_THRESHFIN\s*= 301947,")
        self.assertRegex(logic, r"NPC_SERRAKIS_CURRENT\s*= 301948,")

    def test_numbers_match_the_header(self):
        pairs = {
            "kRushWarnMs": ("RUSH_WARN_MS", 3000), "kThrashWarnMs": ("THRASH_WARN_MS", 2000),
            "kThrashMs": ("THRASH_MS", 6000), "kMurkMs": ("MURK_MS", 4000), "kBleedMs": ("BLEED_MS", 15000),
            "kBleedHundredths": ("BLEED_HUNDREDTHS", 400), "kBreathMs": ("BREATH_MS", 5000),
            "kFinHealth": ("FIN_HEALTH", 5000),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(self.spells[221362].cast_time_ms, 3000)
        self.assertEqual(self.spells[221367].cast_time_ms, 2000)
        self.assertEqual(self.spells[221361].duration_ms, 4000)
        self.assertEqual(self.spells[221368].duration_ms, 6000)
        self.assertEqual(self.spells[221371].duration_ms, 3000)

    def test_kick_table(self):
        # Old Serra'kis: nothing kickable; Thresher's Rush (and Thrash) bars must land; Bleeding not dispellable.
        for spell_id, s in self.spells.items():
            self.assertEqual(s.raw_overrides.get("InterruptFlags", 0), 0, spell_id)
        for spell_id in (221362, 221367):
            self.assertEqual(self.spells[spell_id].raw_overrides["PreventionType"], 0, spell_id)
        for spell_id, s in self.spells.items():
            self.assertEqual(s.dispel, 0, spell_id)
        boss = BOSS.read_text(encoding="utf-8")
        self.assertNotIn("d.interrupts", boss)
        self.assertNotIn("d.purges", boss)
        self.assertEqual(boss.count(".kickable = false"), 2)

    def test_auras(self):
        breath = self.spells[221360]
        self.assertEqual(int(breath.effects[0].apply_aura), _AURA_WATER_BREATHING)
        self.assertEqual(breath.duration_ms, 5000)
        self.assertFalse(breath.attributes & _ATTR0_AURA_IS_DEBUFF)
        bleeding = self.spells[221370]
        effect = bleeding.effects[0]
        self.assertEqual(int(effect.apply_aura), _AURA_PERIODIC_DAMAGE)
        self.assertEqual(effect.base_points, 400)
        self.assertEqual(effect.amplitude, 1000)
        self.assertEqual(bleeding.raw_overrides["EffectMiscValueB_1"], 400)
        self.assertEqual(bleeding.mechanic, 15)
        self.assertEqual(bleeding.duration_ms, 15000)
        self.assertTrue(bleeding.attributes & _ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(bleeding.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertIn("scripted_by(bleeding_221370, _REFFLAT_PERIODIC)", self.text)
        self.assertIn("_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'", self.text)
        for spell_id in (221361, 221368):
            self.assertEqual(int(self.spells[spell_id].effects[0].apply_aura), _AURA_DUMMY, spell_id)
        self.assertEqual(int(self.spells[221369].effects[0].type), _EFFECT_DUMMY)
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_hits(self):
        # the resolve copies: the registry's own spell for the lane, the wake and Thrash
        for spell_id in (221363, 221365, 221366):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(s.school), _SCHOOL_PHYSICAL, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)

    def test_looks(self):
        visuals = _module(PACKAGE / "_visuals.py", "bfd_serrakis_visuals_under_test")
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        expected = {221360: visuals.SE_BREATH_AURA, 221361: visuals.SE_MURK, 221364: visuals.SE_CHARGE,
                    221370: visuals.SE_BLEED, 221372: visuals.BA_SPAT}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        self.assertEqual((visuals.SE_CHARGE, visuals.SE_BLEED, visuals.SE_BREATH_AURA, visuals.SE_MURK),
                         (867, 376, 8399, 94120))
        icons = {221360: 36, 221362: 457, 221367: 108, 221370: 245}
        for spell_id, icon in icons.items():
            self.assertEqual(self.spells[spell_id].spell_icon_id, icon, spell_id)

    def test_the_creatures(self):
        boss = BOSS.read_text(encoding="utf-8")
        fin = self.creatures[301947]
        self.assertEqual(fin["name"], "Frenzied Threshfin")
        self.assertEqual(fin["ScriptName"], "npc_bfd_frenzied_threshfin_rework")
        self.assertEqual(fin["type"], 1)                                     # a beast
        self.assertEqual(fin["faction"], 16)
        self.assertEqual((fin["minlevel"], fin["maxlevel"]), (24, 24))
        self.assertEqual(fin["lootid"], 0)
        self.assertFalse(fin["flags_extra"] & 0x1)                          # never INSTANCE_BIND
        self.assertTrue(fin["flags_extra"] & 0x40)                          # no XP
        self.assertEqual(fin["flags_extra"] & 0x06000000, 0x06000000)       # rule 29
        self.assertAlmostEqual(651 * fin["HealthModifier"], 5000, delta=5)  # warrior 24 basehp0 651
        current = self.creatures[301948]
        self.assertEqual(current["ScriptName"], "npc_bfd_serrakis_current_rework")
        self.assertEqual(current["unit_flags"] & 0x02000002, 0x02000002)    # not attackable, not selectable
        self.assertEqual(current["DamageModifier"], 0.0)
        for script in ("npc_bfd_frenzied_threshfin_rework", "npc_bfd_serrakis_current_rework"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", boss)
        visuals = _module(PACKAGE / "_visuals.py", "bfd_serrakis_visuals_models")
        self.assertEqual(int(self.models[301947]["CreatureDisplayID"]), visuals.DISPLAY_THRESHFIN)
        self.assertEqual(int(self.models[301948]["CreatureDisplayID"]), visuals.DISPLAY_INVISIBLE_STALKER)
        self.assertNotIn(301949, self.creatures)                            # spare
        self.assertEqual(self.text.count("creature_template_columns(OLD_SERRAKIS"), 1)
        serrakis = self.creatures.get(4830)
        if serrakis is not None:
            self.assertEqual(serrakis["ScriptName"], "boss_old_serrakis_rework")

    def test_rev_texts(self):
        common, lines, comment = _texts()
        self.assertEqual([line["group"] for line in lines], [0, 1])
        self.assertEqual([line["type"] for line in lines], [41, 41])
        expected = common.creature_text_sql(4830, lines, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(" ".join(expected.split()), " ".join(rev.split()))
        for line in lines:
            self.assertIsNone(re.search(r"[0-9]", line["text"]), line["text"])
            self.assertTrue(line["text"].startswith("%s "), line["text"])
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("TEXT_MURK", 0), ("TEXT_BLOOD", 1)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")
        # 13 columns, the live creature_text's (RB-94)
        header = re.search(r"INSERT INTO `creature_text` \((.*?)\) VALUES", rev, re.S).group(1)
        self.assertEqual(len(header.split(",")), 13)
        for row in re.findall(r"^\((4830, .*)\)[,;]$", rev, re.M):
            self.assertEqual(len(re.findall(r"'(?:[^']|'')*'|[^,\s][^,]*", row)), 13, row)

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, BOSS, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")
                self.assertNotIn("\t", line, f"{path.name}:{n}")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
