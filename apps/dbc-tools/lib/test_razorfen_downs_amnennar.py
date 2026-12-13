"""
Razorfen Downs build WP-D6: Amnennar the Coldbringer's declarations (source/npcs/razorfen_downs/
amnennar_the_coldbringer.py) against his C++ (modules/mod-dungeon-bosses src/RazorfenDowns/AmnennarLogic.h,
RazorfenDownsRework.h kSpellsAmnennar, boss_amnennar_the_coldbringer_rework.cpp) and the rulings: the ids at their
offsets, the numbers both sides, the kick and cure table (three kickable bars; Frozen, the slows and Grave Rot Magic;
Frost Armor a purgeable buff), the auras, number-free aura text (rule 99), the looks (WP-V's constants), the units
(the Frost Spectre 8585 bound passive and untargetable, the two stalkers), the rev (8585's SmartAI row, the texts
against creature_text_sql of TEXTS, every INSERT counted against the live columns).

amnennar_the_coldbringer.py is loaded alone (a temporary package of _common.py, _visuals.py and that file), so the
other boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_amnennar.py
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
FILE = PACKAGE / "amnennar_the_coldbringer.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
LOGIC = MODULE_DIR / "AmnennarLogic.h"
REWORK = MODULE_DIR / "RazorfenDownsRework.h"
BOSS = MODULE_DIR / "boss_amnennar_the_coldbringer_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_amnennar_razorfen_downs.sql"

FIRST = 221900
_SCHOOL_NORMAL = 1
_SCHOOL_FROST = 16
_SCHOOL_SHADOW = 32
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_DUMMY = 3
_EFFECT_APPLY_AURA = 6
_EFFECT_KNOCK_BACK = 98
_AURA_PERIODIC_DAMAGE = 3
_AURA_DUMMY = 4
_AURA_MOD_ROOT = 26
_AURA_MOD_DECREASE_SPEED = 33
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
_DISPEL_MAGIC = 1

# The live column counts of the tables the rev inserts into (SELECT 2026-12-12, information_schema).
LIVE_COLUMNS = {"creature_text": 13}


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "razorfen_downs"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "amnennar_the_coldbringer.py"):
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


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers (the file itself only runs
    inside the package loader)."""
    common = _module(PACKAGE / "_common.py", "rfd_amnennar_common_under_test")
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


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class RazorfenDownsAmnennarTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}
        cls.edits = {int(c["entry"]): c for c in cls.reg.creature_template_edits}

    def test_spell_ids_match_the_header(self):
        cpp = {k: FIRST + v for k, v in _cpp_enum("AmnennarSpells", "kSpellSlice.first").items()}
        self.assertEqual(len(cpp), 27)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"kSpellsAmnennar\{ (\d+), (\d+) \}", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("221900", "221979")])
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('SPELL_')} = {value}\n", name)
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertIn("kSpellsUsed = 27;", logic)
        rework = REWORK.read_text(encoding="utf-8")
        for name, entry, py in (("NPC_AMNENNAR_STORM", 301989, "STORM"), ("NPC_DND_STALKER", 301991, "DECAY"),
                                ("NPC_FROST_SPECTRE", 8585, "FROST_SPECTRE")):
            self.assertRegex(rework, rf"{name}\s*= {entry},")
            self.assertRegex(self.text, rf"\n{py} = {entry}\n")
        self.assertNotIn(301990, self.creatures)                # free, undeclared (user #47 B; the turn is an aura)

    def test_numbers_match_the_header(self):
        pairs = {
            "kFrostboltCastMs": ("FROSTBOLT_CAST_MS", 3000), "kFrostboltSlowMs": ("FROSTBOLT_SLOW_MS", 4000),
            "kShadowBoltCastMs": ("SHADOW_BOLT_CAST_MS", 2000), "kVolleyCastMs": ("VOLLEY_CAST_MS", 2500),
            "kFrostArmorChillMs": ("FROST_ARMOR_CHILL_MS", 5000), "kFrostArmorSlowPct": ("FROST_ARMOR_SLOW_PCT", 30),
            "kNovaGlowMs": ("NOVA_GLOW_MS", 2000), "kFrozenMs": ("FROZEN_MS", 3000),
            "kBlizzardWarnMs": ("BLIZZARD_WARN_MS", 2000), "kBlizzardChaseMs": ("BLIZZARD_CHASE_MS", 12000),
            "kStormSlowPct": ("STORM_SLOW_PCT", 30), "kStormSlowMs": ("STORM_SLOW_MS", 1500),
            "kShadowTurnMs": ("SHADOW_TURN_MS", 20000), "kGraveRotMs": ("GRAVE_ROT_MS", 10000),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(_cpp_tune("kLanceSpeed"), "38.f")
        self.assertEqual(_cpp_tune("kCastRangeYd"), "45.f")
        self.assertRegex(self.text, r"\nLANCE_SPEED = 38\.0\b")
        self.assertRegex(self.text, r"\nCAST_RANGE_YD = 45\.0\b")
        self.assertEqual(self.spells[221900].cast_time_ms, 3000)
        self.assertEqual(self.spells[221903].cast_time_ms, 2000)
        self.assertEqual(self.spells[221905].cast_time_ms, 2500)
        self.assertEqual(self.spells[221900].range_yards, 45.0)
        self.assertEqual(self.spells[221903].range_yards, 45.0)
        self.assertEqual(self.spells[221902].duration_ms, 4000)
        self.assertEqual(self.spells[221910].duration_ms, 5000)
        self.assertEqual(self.spells[221911].duration_ms, 2000)
        self.assertEqual(self.spells[221914].duration_ms, 3000)
        self.assertEqual(self.spells[221917].duration_ms, 14000)       # the 2 s warning plus the 12 s chase
        self.assertEqual(self.spells[221920].duration_ms, 1500)
        self.assertEqual(self.spells[221923].duration_ms, 20000)
        self.assertEqual(self.spells[221926].duration_ms, 10000)
        self.assertEqual(self.spells[221915].raw_overrides["Speed"], 38.0)

    def test_kick_and_cure_table(self):
        for spell_id, school in ((221900, _SCHOOL_FROST), (221903, _SCHOOL_SHADOW), (221905, _SCHOOL_SHADOW)):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 15, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 1, spell_id)
            self.assertEqual(int(s.school), school, spell_id)
            self.assertEqual(int(s.effects[0].type), _EFFECT_DUMMY, spell_id)
        for spell_id in (221902, 221909, 221910, 221914, 221926):
            self.assertEqual(self.spells[spell_id].dispel, _DISPEL_MAGIC, spell_id)
        for spell_id in (221911, 221917, 221918, 221920, 221921, 221923):
            self.assertEqual(self.spells[spell_id].dispel, 0, spell_id)
        self.assertFalse(self.spells[221909].attributes & _ATTR0_AURA_IS_DEBUFF)    # a buff: purgeable
        boss = BOSS.read_text(encoding="utf-8")
        self.assertIn("d.interrupts.emplace_back(uint32(NPC_AMNENNAR), uint32(_numbers.volley ? SPELL_VOLLEY : "
                      "SPELL_SHADOW_BOLT)", boss)
        self.assertIn("d.interrupts.emplace_back(uint32(NPC_AMNENNAR), uint32(SPELL_FROSTBOLT)", boss)
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_FROZEN), Tune::kDispelFrozen, true);", boss)
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_GRAVE_ROT), Tune::kDispelGraveRot);", boss)
        self.assertIn("d.purges.emplace_back(uint32(NPC_AMNENNAR), uint32(SPELL_FROST_ARMOR)", boss)
        self.assertEqual(_cpp_tune("kKickShadow"), "2")
        self.assertEqual(_cpp_tune("kKickFrostbolt"), "1")

    def test_auras(self):
        frozen = self.spells[221914]
        self.assertEqual(int(frozen.effects[0].apply_aura), _AURA_MOD_ROOT)
        self.assertEqual(frozen.mechanic, 7)
        for spell_id, pct in ((221902, 50), (221910, 30)):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].apply_aura), _AURA_MOD_DECREASE_SPEED, spell_id)
            # The effective amount is BasePoints + DieSides (the DSL's DieSides 1), as standing_in_it: exactly -pct.
            self.assertEqual(s.effects[0].base_points + s.effects[0].die_sides, -pct, spell_id)
            self.assertEqual(s.effects[0].die_sides, 1, spell_id)
        chill = self.spells[221920]
        self.assertEqual(int(chill.effects[0].apply_aura), _AURA_MOD_DECREASE_SPEED)
        self.assertEqual(chill.effects[0].base_points + chill.effects[0].die_sides, -30)
        rot = self.spells[221926]
        self.assertEqual(int(rot.effects[0].apply_aura), _AURA_PERIODIC_DAMAGE)
        self.assertEqual((rot.effects[0].base_points, rot.effects[0].die_sides), (0, 0))   # script-exact
        self.assertEqual(rot.effects[0].amplitude, 1000)
        self.assertEqual(int(rot.school), _SCHOOL_SHADOW)
        self.assertTrue(rot.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS)
        for spell_id in (221909, 221911, 221917, 221918, 221921, 221923):
            self.assertEqual(int(self.spells[spell_id].effects[0].apply_aura), _AURA_DUMMY, spell_id)
        for spell_id in (221909, 221918, 221921):
            self.assertEqual(self.spells[spell_id].duration_ms, -1, spell_id)
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_hits(self):
        resolve = {221901: _SCHOOL_FROST, 221904: _SCHOOL_SHADOW, 221906: _SCHOOL_SHADOW, 221908: _SCHOOL_FROST,
                   221912: _SCHOOL_FROST, 221916: _SCHOOL_FROST, 221919: _SCHOOL_FROST, 221922: _SCHOOL_SHADOW,
                   221924: _SCHOOL_SHADOW}
        for spell_id, school in resolve.items():
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(s.school), school, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
        wrath = self.spells[221907]
        self.assertEqual(int(wrath.effects[0].type), _EFFECT_KNOCK_BACK)
        self.assertEqual((wrath.effects[0].base_points, wrath.effects[0].die_sides, wrath.effects[0].misc_value),
                         (47, 5, 300))
        for spell_id in (221913, 221915, 221925):
            self.assertEqual(int(self.spells[spell_id].effects[0].type), _EFFECT_DUMMY, spell_id)
        # every registry spell the boss names is one of these (the resolve copies, the riders)
        boss = BOSS.read_text(encoding="utf-8")
        for name in ("SPELL_NOVA_HIT", "SPELL_SHADOW_NOVA_HIT", "SPELL_STORM_HIT", "SPELL_DECAY_HIT",
                     "SPELL_ICE_LANCE_HIT", "SPELL_WRATH_HIT", "SPELL_FROSTBOLT_HIT", "SPELL_SHADOW_BOLT_HIT",
                     "SPELL_VOLLEY_HIT", "SPELL_FROZEN", "SPELL_STORM_CHILL", "SPELL_FROSTBOLT_SLOW"):
            self.assertIn(name, boss, name)

    def test_looks(self):
        visuals = _module(PACKAGE / "_visuals.py", "rfd_amnennar_visuals_under_test")
        expected = {221900: 13, 221903: 64, 221905: visuals.AM_VOLLEY, 221907: visuals.AM_WRATH,
                    221909: visuals.AM_FROST_ARMOR, 221910: visuals.AM_FROST_SLOW, 221911: visuals.AM_FROST_SLOW,
                    221913: visuals.AM_FROST_NOVA, 221914: visuals.AM_FROST_NOVA_ALT, 221915: visuals.AM_ICE_LANCE,
                    221918: visuals.AM_BLIZZARD, 221921: visuals.AM_DECAY, 221925: visuals.AM_SHADOW_NOVA,
                    221926: visuals.RG_GRAVE_ROT}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        icons = {221900: 188, 221903: 213, 221907: 246, 221909: 181, 221912: 193, 221915: 186, 221917: 285,
                 221922: 118, 221926: 1552}
        for spell_id, icon in icons.items():
            self.assertEqual(self.spells[spell_id].spell_icon_id, icon, spell_id)
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertIn(f"kDisplayFrostSpectre = {visuals.DISPLAY_FROST_SPECTRE};", logic)
        self.assertIn(f"kDisplayShadowSpectre = {visuals.DISPLAY_SHADOW_SPECTRE};", logic)

    def test_the_units(self):
        boss = BOSS.read_text(encoding="utf-8")
        spectre = self.edits[8585]
        self.assertEqual((spectre["ScriptName"], spectre["AIName"]), ("npc_rfd_frost_spectre_rework", ""))
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_rfd_frost_spectre_rework,", boss)
        self.assertIn("\nstruct npc_rfd_frost_spectre_rework : public ScriptedAI", boss)
        self.assertEqual(int(spectre["unit_flags"]) & 0x02000302, 0x02000302)  # not selectable or attackable, immune
        self.assertEqual(int(spectre["flags_extra"]) & 0x06000040, 0x06000040)  # no XP, rule 29
        self.assertEqual(int(spectre["MovementType"]), 0)
        for column in ("faction", "minlevel", "maxlevel", "HealthModifier"):
            self.assertNotIn(column, spectre, column)
        amnennar = self.edits[7358]
        self.assertEqual(amnennar["ScriptName"], "boss_amnennar_the_coldbringer_rework")
        for entry, name in ((301989, "Blizzard"), (301991, "Death and Decay")):
            helper = self.creatures[entry]
            self.assertEqual(helper["name"], name)
            self.assertEqual(helper["ScriptName"], "")
            self.assertEqual(helper["unit_flags"] & 0x02000002, 0x02000002)  # not selectable, not attackable
            self.assertEqual((helper["minlevel"], helper["maxlevel"]), (37, 37))
            self.assertTrue(helper["flags_extra"] & 0x40)

    def test_rev(self):
        common, lines, comment = _texts()
        self.assertEqual([line["group"] for line in lines], [6, 7])
        self.assertEqual([line["type"] for line in lines], [41, 14])
        expected = common.creature_text_sql(7358, lines, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(" ".join(expected.split()), " ".join(rev.split()))
        for line in lines:
            self.assertIsNone(re.search(r"[0-9]", line["text"]), line["text"])
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("EMOTE_BLIZZARD", 6), ("YELL_FIRST_DECAY", 7), ("YELL_AGGRO", 0), ("SAY_KILL", 4),
                            ("EMOTE_WRAITHS", 5)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")
        statements = _statements(REV)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8585", statements)
        for s in statements:
            m = re.match(r"INSERT INTO `(\w+)` \((.*?)\) VALUES (.*)$", s)
            if not m:
                continue
            columns = [c for c in m.group(2).split(",")]
            self.assertEqual(len(columns), LIVE_COLUMNS[m.group(1)], m.group(1))
        self.assertNotIn("creature_template", rev.replace("creature_text", ""))  # template columns are dbc-tools'

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, BOSS, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")
                self.assertNotIn("\t", line, f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
