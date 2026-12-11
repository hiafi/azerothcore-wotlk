"""
Razorfen Kraul build WP-D2: Death Speaker Jargba's declarations (source/npcs/razorfen_kraul/death_speaker_jargba.py)
against his C++ (modules/mod-dungeon-bosses src/RazorfenKraul/JargbaLogic.h, RazorfenKraulRework.h kSpellsJargba) and
the rulings: the ids at their offsets, the numbers both sides, the kick table (Borrowed Mending kickable and Holy;
Dominate Mind, Shadow Bolt and the body kits must land and are never Holy), Out of Body not dispellable, the percent
auras, number-free aura text (rule 99), the looks (WP-V's constants; none of the WRONG ones), the Stolen Body's row and
the texts rev against creature_text_sql of TEXTS.

death_speaker_jargba.py is loaded alone (a temporary package of _common.py, _visuals.py and death_speaker_jargba.py),
so the other boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_jargba.py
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

PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
FILE = PACKAGE / "death_speaker_jargba.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
LOGIC = MODULE_DIR / "JargbaLogic.h"
REWORK = MODULE_DIR / "RazorfenKraulRework.h"
BOSS = MODULE_DIR / "boss_death_speaker_jargba_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_death_speaker_jargba_razorfen_kraul.sql"

_SCHOOL_PHYSICAL = 1
_SCHOOL_HOLY = 2
_SCHOOL_SHADOW = 32
_SCHOOL_ARCANE = 64
_EFFECT_SCHOOL_DAMAGE = 2
_EFFECT_HEAL = 10
_EFFECT_INSTAKILL = 1
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_AURA_MOD_HEALING_DONE_PERCENT = 136
_ATTR0_AURA_IS_DEBUFF = 0x04000000
_ATTR0_NO_IMMUNITIES = 0x20000000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
# VR's WRONG looks for the build (test_razorfen_kraul_vfx.py WRONG_SPELL_VISUALS): none is wired here.
_NEVER_VISUALS = {14859, 7139, 1483, 6801, 4363, 519, 862, 121, 201}


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "razorfen_kraul"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "death_speaker_jargba.py"):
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
    body = text[text.index("enum JargbaSpells"):]
    body = body[:body.index("};")]
    return {k: 220490 + int(v) for k, v in re.findall(r"(\w+)\s*=\s*kSpellSlice\.first \+ (\d+),", body)}


def _cpp_tune(name: str) -> str:
    found = re.findall(rf"\b{name}(?:\{{| = )([^;}}]+)[}};]", LOGIC.read_text(encoding="utf-8"))
    assert len(found) == 1, (name, found)
    return found[0].strip()


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers (the file itself only runs
    inside the package loader)."""
    common = _module(PACKAGE / "_common.py", "rfk_jargba_common_under_test")
    lines = comment = None
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            if node.targets[0].id == "TEXTS":
                lines = [getattr(common, call.func.id)(*[a.value for a in call.args]) for call in node.value.elts]
            elif node.targets[0].id == "TEXT_COMMENT":
                comment = node.value.value
    return common, lines, comment


class RazorfenKraulJargbaTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = FILE.read_text(encoding="utf-8")
        cls.creatures = {int(c["entry"]): c for c in cls.reg.creature_templates}

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_spells()
        self.assertEqual(len(cpp), 22)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsJargba\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("220490", "220549")])
        for spell_id in self.spells:
            self.assertTrue(220490 <= spell_id <= 220549, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)
        self.assertIn("kSpellsUsed = 22;", LOGIC.read_text(encoding="utf-8"))

    def test_numbers_match_the_header(self):
        pairs = {
            "kDominateCastMs": ("DOMINATE_CAST_MS", 2000), "kKitCastMs": ("KIT_CAST_MS", 2000),
            "kMendingCastMs": ("MENDING_CAST_MS", 2500), "kBoltCastMs": ("BOLT_CAST_MS", 3000),
            "kSpiritAuraMs": ("SPIRIT_AURA_MS", 4000), "kReelPct": ("REEL_PCT", 25), "kReelMs": ("REEL_MS", 5000),
            "kWholeAgainPct": ("WHOLE_AGAIN_PCT", 20), "kWholeAgainMs": ("WHOLE_AGAIN_MS", 10000),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_tune(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)
        self.assertEqual(_cpp_tune("kDominateRangeYd"), "100.f")
        for spell_id, cast in ((220490, 2000), (220494, 2000), (220497, 2500), (220499, 2000), (220501, 2000),
                               (220509, 3000)):
            self.assertEqual(self.spells[spell_id].cast_time_ms, cast, spell_id)

    def test_kick_table(self):
        mending = self.spells[220497]
        self.assertEqual(mending.raw_overrides["InterruptFlags"], 15)
        self.assertEqual(mending.raw_overrides["PreventionType"], 1)
        self.assertEqual(int(mending.school), _SCHOOL_HOLY)
        for spell_id in (220490, 220494, 220499, 220501, 220509):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertNotEqual(int(s.school), _SCHOOL_HOLY, spell_id)     # never the kick's school
            self.assertTrue(s.raw_overrides["AttributesEx2"] & 0x20000, spell_id)
        self.assertEqual(int(self.spells[220490].school), _SCHOOL_SHADOW)
        self.assertEqual(int(self.spells[220509].school), _SCHOOL_SHADOW)
        self.assertEqual(int(self.spells[220501].school), _SCHOOL_ARCANE)
        # the descriptor agrees: Mending the one kick, priority 0 for the rest
        boss = BOSS.read_text(encoding="utf-8")
        self.assertIn("d.interrupts.emplace_back(NPC_BODY, SPELL_MENDING", boss)
        self.assertIn("SPELL_DOMINATE_MIND), uint32(SPELL_SHADOW_BOLT)", boss)
        self.assertIn("SPELL_MIGHT), uint32(SPELL_FURY), uint32(SPELL_AIM)", boss)

    def test_auras(self):
        spirit = self.spells[220491]
        self.assertEqual(spirit.dispel, 0)                       # not dispellable (the kick table)
        self.assertTrue(spirit.attributes & _ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(spirit.attributes & _ATTR0_NO_IMMUNITIES)
        self.assertEqual(spirit.duration_ms, 4000)
        for spell_id, pct in ((220491, 100), (220505, 20)):
            effects = self.spells[spell_id].effects
            self.assertEqual([int(e.apply_aura) for e in effects],
                             [_AURA_MOD_DAMAGE_PERCENT_DONE, _AURA_MOD_HEALING_DONE_PERCENT], spell_id)
            self.assertEqual([e.base_points for e in effects], [pct, pct], spell_id)
            self.assertEqual(effects[0].misc_value, 127, spell_id)
        self.assertEqual(self.spells[220505].duration_ms, 10000)
        reel = self.spells[220504]
        self.assertEqual(int(reel.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(reel.effects[0].base_points, 25)
        self.assertEqual(reel.duration_ms, 5000)
        # rule 99: number-free aura text on every new aura
        for spell_id, s in self.spells.items():
            text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
            self.assertIsNone(re.search(r"[0-9$]", text), spell_id)

    def test_hits(self):
        # the script amounts: one SCHOOL_DAMAGE at base 0, exact (ignores the caster's modifiers)
        for spell_id, school in ((220496, _SCHOOL_PHYSICAL), (220503, _SCHOOL_SHADOW), (220506, _SCHOOL_SHADOW),
                                 (220510, _SCHOOL_SHADOW), (220511, _SCHOOL_PHYSICAL)):
            s = self.spells[spell_id]
            self.assertEqual(int(s.effects[0].type), _EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(s.effects[0].base_points, 0, spell_id)
            self.assertEqual(int(s.school), school, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
            self.assertGreater(s.range_yards, 0, spell_id)
        heal = self.spells[220498]
        self.assertEqual(int(heal.effects[0].type), _EFFECT_HEAL)
        self.assertTrue(heal.raw_overrides["AttributesEx3"] & _ATTR3_IGNORE_CASTER_MODIFIERS)
        # the resolve copies: the registry's own spell for the shapes
        for spell_id, school in ((220495, _SCHOOL_PHYSICAL), (220500, _SCHOOL_PHYSICAL), (220502, _SCHOOL_ARCANE)):
            self.assertEqual(int(self.spells[spell_id].school), school, spell_id)
        self.assertEqual(int(self.spells[220507].effects[0].type), _EFFECT_INSTAKILL)
        self.assertIn("scripted_by(fifth_body_220507, _LETHAL_STRIKE)", self.text)

    def test_looks(self):
        visuals = _module(PACKAGE / "_visuals.py", "rfk_jargba_visuals_under_test")
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        expected = {220490: visuals.JA_DOMINATE, 220491: visuals.JA_SPIRIT, 220492: visuals.JA_STEP_OUT,
                    220493: visuals.JA_BODY_MARK, 220494: visuals.JA_MIGHT, 220497: visuals.JA_MENDING,
                    220499: visuals.JA_FURY, 220501: visuals.JA_AIM, 220504: visuals.JA_REEL,
                    220505: visuals.JA_WHOLE, 220508: visuals.JA_FIFTH, 220509: 64}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)
        self.assertEqual((visuals.JA_SPIRIT, visuals.JA_MIGHT, visuals.JA_MENDING, visuals.JA_FURY, visuals.JA_AIM),
                         (886, 219, 57, 8377, 3299))

    def test_the_stolen_body(self):
        body = self.creatures[301882]
        self.assertEqual(body["name"], "Stolen Body")
        self.assertEqual(body["ScriptName"], "npc_rfk_stolen_body")
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_rfk_stolen_body,", BOSS.read_text(encoding="utf-8"))
        self.assertEqual(body["RegenHealth"], 0)
        self.assertEqual(body["DamageModifier"], 0.0)
        self.assertEqual(body["CreatureImmunitiesId"], 1977)
        self.assertEqual(body["faction"], 152)
        self.assertEqual(body["detection_range"], 0.0)
        self.assertFalse(body["flags_extra"] & 0x1)                 # never INSTANCE_BIND
        self.assertTrue(body["flags_extra"] & 0x40)                 # no XP
        self.assertEqual(body["flags_extra"] & 0x06000000, 0x06000000)  # rule 29: neither calls nor answers
        self.assertEqual(body["lootid"], 0)
        self.assertNotIn(301883, self.creatures)                    # spare
        jargba = self.creatures.get(4428)
        if jargba is not None:
            self.assertEqual(jargba["ScriptName"], "boss_death_speaker_jargba_rework")

    def test_rev_texts(self):
        common, lines, comment = _texts()
        self.assertEqual([line["group"] for line in lines], [0, 1, 2, 3, 4, 5])
        self.assertEqual([line["type"] for line in lines], [14, 14, 41, 14, 14, 14])
        expected = common.creature_text_sql(4428, lines, comment)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(" ".join(expected.split()), " ".join(rev.split()))
        for text in ("The dead have spoken your names.", "Your flesh is mine. Keep the rest.",
                     "%s takes $N''s body!", "No! Be still!", "I hear them... calling."):
            self.assertIn(text, rev)
        # the C++ text ids are the same groups
        logic = LOGIC.read_text(encoding="utf-8")
        for name, group in (("TEXT_AGGRO", 0), ("TEXT_DOMINATE", 1), ("TEXT_TAKES", 2), ("TEXT_BROKEN", 3),
                            ("TEXT_DEATH", 4), ("TEXT_FIFTH", 5)):
            self.assertRegex(logic, rf"\b{name}\s*= {group},")
        for line in rev.splitlines():
            self.assertLessEqual(len(line), 120, line)

    def test_no_line_is_over_120_columns(self):
        for path in (FILE, LOGIC, BOSS, REV, Path(__file__)):
            for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{n}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{n}")


if __name__ == "__main__":
    unittest.main()
