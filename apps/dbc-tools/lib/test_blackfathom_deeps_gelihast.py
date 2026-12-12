"""
Blackfathom Deeps build WP-D4: Gelihast's declarations (source/npcs/blackfathom_deeps/gelihast.py) against his C++
(modules/mod-dungeon-bosses src/BlackfathomDeeps/GelihastLogic.h, BlackfathomDeepsRework.h kSpellsGelihast,
boss_gelihast_rework.cpp) and the rulings: the ids at their offsets, the numbers both sides, the kick and cure table
(Mending Tide the only kick; Leech Poison a Poison; the root and the frenzy not dispellable), the bars that must land,
the stack aura, number-free aura text (rule 99), the looks (WP-V's constants), the six units and the texts rev against
creature_text_sql of TEXTS.

gelihast.py is loaded alone (a temporary package of _common.py, _visuals.py and gelihast.py), so the other boss files
never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_gelihast.py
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
FILE = PACKAGE / "gelihast.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
LOGIC = MODULE_DIR / "GelihastLogic.h"
REWORK = MODULE_DIR / "BlackfathomDeepsRework.h"
BOSS = MODULE_DIR / "boss_gelihast_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_gelihast_blackfathom_deeps.sql"

FIRST = 221180
_SCHOOL_NORMAL = 1
_SCHOOL_FROST = 16
_SCHOOL_NATURE = 8
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_DUMMY = 3
_EFFECT_HEAL = 10
_AURA_PERIODIC_DAMAGE = 3
_AURA_DUMMY = 4
_AURA_MOD_ROOT = 26
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "blackfathom_deeps"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "gelihast.py"):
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
    common = _module(PACKAGE / "_common.py", "bfd_gelihast_common_under_test")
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


class BlackfathomDeepsGelihastTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}

    def test_spell_ids_match_the_header(self):
        cpp = {k: FIRST + v for k, v in _cpp_enum("GelihastSpells", "kSpellSlice.first").items()}
        self.assertEqual(len(cpp), 17)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"kSpellsGelihast\{ (\d+), (\d+) \}", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("221180", "221239")])
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('SPELL_')} = {value}\n", name)
        logic = LOGIC.read_text(encoding="utf-8")
        self.assertIn("kSpellsUsed = 17;", logic)
        for name, entry in (("NPC_TRIBE_ORACLE", 301934), ("NPC_TRIBE_MUCKDWELLER", 301935),
                            ("NPC_GELIHAST_NET", 301936), ("NPC_PUFFER_CARRIER", 301937),
                            ("NPC_MURLOC_MARCHER", 301938), ("NPC_PUFFERFISH", 301939)):
            self.assertRegex(logic, rf"{name}\s*= {entry},")
            self.assertRegex(self.text, rf"\n\w+ = {entry}\n")

    def test_numbers_match_the_header(self):
        pairs = {
            "kNetThrowMs": ("NET_THROW_MS", 1500), "kNetRootMs": ("NET_ROOT_MS", 6000),
            "kFrenzyPct": ("FRENZY_PCT", 50), "kMendingCastMs": ("MENDING_CAST_MS", 3000),
            "kBoltCastMs": ("BOLT_CAST_MS", 2000), "kLeechHundredths": ("LEECH_HUNDREDTHS", 30),
            "kLeechMs": ("LEECH_MS", 45000), "kSpearWarnMs": ("SPEAR_WARN_MS", 2000),
            "kRendingPct": ("RENDING_PCT", 5), "kRendingCeiling": ("RENDING_CEILING", 255),
            "kPufferWalkMaxMs": ("PUFFER_WALK_MAX_MS", 45000),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(_cpp_tune("kOracleRangeYd"), "40.f")
        self.assertEqual(self.spells[221180].cast_time_ms, 1500)
        self.assertEqual(self.spells[221185].cast_time_ms, 3000)
        self.assertEqual(self.spells[221187].cast_time_ms, 2000)
        self.assertEqual(self.spells[221190].cast_time_ms, 2000)
        self.assertEqual(self.spells[221187].range_yards, 40.0)
        self.assertEqual(self.spells[221183].duration_ms, 6000)
        self.assertEqual(self.spells[221181].duration_ms, 1500)
        self.assertEqual(self.spells[221195].duration_ms, 45000)
        self.assertEqual(self.spells[221196].duration_ms, 2000)         # R-1-B m3: the spear's mark, the bar's 2 s
        for name, value in (("kOracle", ("1500", "9000")), ("kMuckdweller", ("250", "1500")),
                            ("kNet", ("300", "1250"))):
            self.assertEqual(tuple(_cpp_tune(name).replace(",", "").split()), value, name)

    def test_kick_and_cure_table(self):
        mending = self.spells[221185]
        self.assertEqual(mending.raw_overrides["InterruptFlags"], 15)
        self.assertEqual(mending.raw_overrides["PreventionType"], 1)
        self.assertEqual(int(mending.school), _SCHOOL_FROST)
        for spell_id in (221180, 221187, 221190):           # must land
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx2"] & 0x20000, spell_id)
        self.assertEqual(int(self.spells[221180].school), _SCHOOL_NORMAL)
        self.assertEqual(int(self.spells[221190].school), _SCHOOL_NORMAL)
        self.assertEqual(int(self.spells[221187].school), _SCHOOL_NATURE)
        self.assertEqual(self.spells[221188].dispel, 4)                  # Leech Poison: Poison
        for spell_id in (221181, 221183, 221184, 221192, 221195, 221196):
            self.assertEqual(self.spells[spell_id].dispel, 0, spell_id)
        self.assertEqual(self.spells[221183].mechanic, 0)                # the net frees the player, not a freedom
        boss = BOSS.read_text(encoding="utf-8")
        self.assertIn("d.interrupts.emplace_back(uint32(NPC_TRIBE_ORACLE), uint32(SPELL_MENDING_TIDE)", boss)
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_LEECH_POISON)", boss)
        self.assertEqual(boss.count("d.interrupts.emplace_back("), 1)

    def test_auras(self):
        root = self.spells[221183]
        self.assertEqual(int(root.effects[0].apply_aura), _AURA_MOD_ROOT)
        self.assertTrue(root.attributes & _ATTR0_NO_IMMUNITIES)
        frenzy = self.spells[221184]
        self.assertEqual(int(frenzy.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(frenzy.effects[0].base_points, 50)
        self.assertEqual(frenzy.effects[0].misc_value, 127)
        rending = self.spells[221192]
        self.assertEqual(int(rending.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(rending.effects[0].base_points, 5)
        self.assertEqual(rending.effects[0].misc_value, 1)               # Physical
        self.assertEqual(rending.raw_overrides["CumulativeAura"], 255)
        self.assertEqual(rending.duration_ms, -1)
        leech = self.spells[221188]
        self.assertEqual(int(leech.effects[0].apply_aura), _AURA_PERIODIC_DAMAGE)
        self.assertEqual(leech.effects[0].base_points + leech.effects[0].die_sides, 30)
        self.assertEqual(leech.effects[0].amplitude, 1000)
        self.assertEqual(leech.duration_ms, 45000)
        for spell_id in (221181, 221195, 221196):
            self.assertEqual(int(self.spells[spell_id].effects[0].apply_aura), _AURA_DUMMY, spell_id)
            self.assertTrue(self.spells[spell_id].attributes & _ATTR0_AURA_IS_DEBUFF, spell_id)
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_hits(self):
        # the resolve copies: the registry's own spell for the shapes and the per-target hits
        for spell_id, school in ((221189, _SCHOOL_NORMAL), (221191, _SCHOOL_NORMAL), (221193, _SCHOOL_NATURE)):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(s.school), school, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
        # the script-exact hits and heal: never Physical, the caster's modifiers ignored
        for spell_id in (221187, 221194):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertNotEqual(int(s.school), _SCHOOL_NORMAL, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
        self.assertEqual(int(self.spells[221186].effects[0].type), _EFFECT_HEAL)
        for spell_id in (221180, 221182, 221185, 221190):
            self.assertEqual(int(self.spells[spell_id].effects[0].type), _EFFECT_DUMMY, spell_id)

    def test_looks(self):
        visuals = _module(PACKAGE / "_visuals.py", "bfd_gelihast_visuals_under_test")
        expected = {221182: visuals.GE_NET_THROW, 221183: visuals.GE_NET, 221185: visuals.GE_MENDING,
                    221187: visuals.GE_BOLT, 221188: visuals.GE_LEECH, 221190: visuals.GE_THROW_SPEAR}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        icons = {221180: 69, 221183: 69, 221185: 3786, 221187: 62, 221188: 194, 221190: 1236, 221192: 564}
        for spell_id, icon in icons.items():
            self.assertEqual(self.spells[spell_id].spell_icon_id, icon, spell_id)

    def test_r1b_weakened_notes(self):
        # HANDOFF s10 R-1 Q5 A: the heroic March applies Weakened; R-1-B m2: Hurl Spear does not.
        self.assertEqual(_cpp_tune("kMarchWeakenedHeroic"), "true")
        self.assertEqual(_cpp_tune("kSpearWeakened"), "false")
        self.assertIn("heroic 60% '\n    'plus Weakened", self.text)
        self.assertIn("60% of the reference row, no Weakened", self.text)
        self.assertEqual(self.spells[221196].spell_icon_id, 1236)

    def test_the_units(self):
        boss = BOSS.read_text(encoding="utf-8")
        scripted = ((301934, "Tribe Oracle", "npc_bfd_tribe_oracle_rework", 23, 1),
                    (301935, "Tribe Muckdweller", "npc_bfd_tribe_muckdweller_rework", 23, 0),
                    (301936, "Gelihast's Net", "npc_bfd_gelihast_net_rework", 24, 0),
                    (301937, "Puffer Carrier", "npc_bfd_puffer_carrier_rework", 60, 0))
        for entry, name, script, level, rank in scripted:
            unit = self.creatures[entry]
            self.assertEqual(unit["name"], name)
            self.assertEqual(unit["ScriptName"], script)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", boss)
            self.assertEqual(unit["faction"], 18)
            self.assertEqual((unit["minlevel"], unit["maxlevel"]), (level, level))
            self.assertEqual(unit["rank"], rank)
            self.assertEqual(unit["lootid"], 0)
            self.assertFalse(unit["flags_extra"] & 0x1)                     # never INSTANCE_BIND
            self.assertTrue(unit["flags_extra"] & 0x40)                     # no XP
            self.assertEqual(unit["flags_extra"] & 0x06000000, 0x06000000)  # rule 29
            self.assertEqual(unit["AIName"], "")
        # creature_classlevelstats basehp0 (SELECT 2026-12-11): about the script's own numbers
        self.assertAlmostEqual(533 * self.creatures[301934]["HealthModifier"], 1500, delta=5)
        self.assertAlmostEqual(605 * self.creatures[301935]["HealthModifier"], 250, delta=5)
        self.assertAlmostEqual(651 * self.creatures[301936]["HealthModifier"], 300, delta=5)
        self.assertAlmostEqual(3052 * self.creatures[301937]["HealthModifier"], 4000, delta=5)
        self.assertEqual(int(_cpp_tune("kPufferCarrier")), 4000)
        for entry in (301936, 301937):
            self.assertEqual(self.creatures[entry]["DamageModifier"], 0.0, entry)
        self.assertEqual(self.creatures[301936]["RegenHealth"], 0)
        for entry, name in ((301938, "Marching Murloc"), (301939, "Pufferfish")):
            helper = self.creatures[entry]
            self.assertEqual(helper["name"], name)
            self.assertEqual(helper["ScriptName"], "")
            self.assertEqual(helper["unit_flags"] & 0x02000002, 0x02000002)  # not selectable, not attackable
        gelihast = self.creatures.get(6243)
        if gelihast is not None:
            self.assertEqual(gelihast["ScriptName"], "boss_gelihast_rework")

    def test_rev_texts(self):
        common, lines, comment = _texts()
        self.assertEqual([line["group"] for line in lines], [0, 1, 2])
        self.assertEqual([line["type"] for line in lines], [14, 41, 41])
        expected = common.creature_text_sql(6243, lines, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(" ".join(expected.split()), " ".join(rev.split()))
        for line in lines:
            self.assertIsNone(re.search(r"[0-9]", line["text"]), line["text"])
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("YELL_AGGRO", 0), ("EMOTE_CALL", 1), ("EMOTE_MARCH", 2)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, BOSS, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")
                self.assertNotIn("\t", line, f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
