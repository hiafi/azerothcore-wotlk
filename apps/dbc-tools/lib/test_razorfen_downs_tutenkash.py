"""
Razorfen Downs build WP-D2, Tuten'kash: source/npcs/razorfen_downs/tutenkash.py against its C++
(modules/mod-dungeon-bosses src/RazorfenDowns/TutenkashLogic.h, boss_tutenkash_rework.cpp) and the D2 SQL rev.

Checks:
  - the thirteen spells sit in his slice (221700-221759) and the header names the same ids at the same offsets; the
    strand look (221700, the GM smoke step's spell) is a channel on V's SV_STRAND 94144;
  - the Tune numbers the DBC carries equal the header's (the tug, the Curse, the Spray, Spin, the poison);
  - Spin is a 3 s kickable bar; the Curse is a Curse-dispel haste slow with 3 (heroic 255) stacks; Virulent Poison is
    a Poison PERIODIC_DAMAGE of 1% per 3 s for 30 s bound to spell_dungeon_refflat_periodic; the roots and the slow
    are not dispellable; the Pounce look is V's SV_POUNCE (never SV 3942);
  - every aura text and tooltip is number-free (rule 99);
  - the strand anchor (301976) is a KIT_HELPER on the invisible stalker; the boss keeps S0's binding; the Fiend and
    the Reaver are bound to the add scripts the C++ registers, at the s3.6 normal health;
  - the registry tags equal G1's drill tags (MechanicDrill.h kRfdTagTk*) when the BM source is beside the core;
  - the rev's creature_text equals creature_text_sql's rendering of TEXTS, and it drops the stock proc auras.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_tutenkash.py
"""

from __future__ import annotations

import ast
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
LOGIC = MODULE_DIR / "TutenkashLogic.h"
BOSS = MODULE_DIR / "boss_tutenkash_rework.cpp"
REWORK = MODULE_DIR / "RazorfenDownsRework.h"
DRILL = REPO_ROOT / "modules" / "mod-boss-mechanics" / "src" / "MechanicDrill.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
FILE = PACKAGE / "tutenkash.py"
VISUALS = PACKAGE / "_visuals.py"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_tutenkash_razorfen_downs.sql"

FIRST = 221700
SLICE = range(221700, 221760)
TUTENKASH, TOMB_FIEND, TOMB_REAVER, ANCHOR = 7355, 7349, 7351, 301976
BASE_HP = {TOMB_FIEND: 1220, TOMB_REAVER: 1277}         # creature_classlevelstats basehp0, warrior 35 / 36
HEALTH = {TOMB_FIEND: 1500, TOMB_REAVER: 4000}          # s3.6 normal
SCRIPTS = {TOMB_FIEND: "npc_tomb_fiend_rework", TOMB_REAVER: "npc_tomb_reaver_rework"}
HELPER_FLAGS = 0x2 | 0x02000000                         # UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE
ATTR0_HIDDEN = 0x80 | 0x100                             # DO_NOT_DISPLAY | DO_NOT_LOG
ATTR1_IS_CHANNELED = 0x4
DISPEL_CURSE, DISPEL_POISON = 2, 4
G1_TAGS = {"TAG_STRAND": "kRfdTagTkStrand", "TAG_STRAND_H": "kRfdTagTkStrandH", "TAG_BAIT": "kRfdTagTkBait",
           "TAG_BAIT_JUDGE": "kRfdTagTkBaitJudge", "TAG_POUNCE": "kRfdTagTkPounce", "TAG_SPRAY": "kRfdTagTkSpray",
           "TAG_FAN": "kRfdTagTkFan", "TAG_SPIN": "kRfdTagTkSpin", "TAG_BODY": "kRfdTagTkBody",
           "TAG_MEET": "kRfdTagTkMeet", "TAG_FLOOD": "kRfdTagTkFlood"}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_downs"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "tutenkash.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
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


def _module(path: Path, name: str):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _logic() -> str:
    return LOGIC.read_text(encoding="utf-8")


def _cpp_enum(enum: str, base: str) -> dict[str, int]:
    text = _logic()
    body = text[text.index(f"enum {enum}"):]
    body = body[:body.index("};")]
    return {k: int(v) for k, v in re.findall(rf"(\w+)\s*=\s*{re.escape(base)} \+ (\d+),", body)}


def _tune(name: str) -> tuple[float, ...]:
    """A Tune number: (value,) or (normal, heroic)."""
    found = re.findall(rf"\b{name}(?:\{{ ([^}}]+) \}}| = ([^;]+));", _logic())
    assert len(found) == 1, (name, found)
    text = found[0][0] or found[0][1]
    return tuple(float(v.strip().rstrip("f")) for v in text.split(","))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)\b", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers (the file itself only runs
    inside the package loader)."""
    common = _module(PACKAGE / "_common.py", "rfd_tutenkash_common_under_test")
    lines = comment = None
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            if node.targets[0].id == "TEXTS":
                lines = [getattr(common, call.func.id)(*[a.value for a in call.args]) for call in node.value.elts]
            elif node.targets[0].id == "TEXT_COMMENT":
                comment = node.value.value
    return common, lines, comment


def _flat(sql: str) -> str:
    lines = [line for line in sql.splitlines() if not line.lstrip().startswith("--")]
    return re.sub(r"\s+", " ", " ".join(lines)).strip()


class TutenkashDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in reg.spells if int(s["id"]) in SLICE}
        cls.all_ids = {int(s["id"]) for s in reg.spells}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        cpp = {k: FIRST + v for k, v in _cpp_enum("TutenkashSpells", "kSpellSlice.first").items()}
        self.assertEqual(len(cpp), 13)
        self.assertEqual(set(self.spells), set(cpp.values()))
        self.assertEqual(self.all_ids, set(self.spells), "a spell outside the slice")
        used = re.search(r"kSpellsUsed = (\d+);", _logic())
        self.assertEqual(int(used.group(1)), len(cpp))
        text = FILE.read_text(encoding="utf-8")
        for name, spell_id in cpp.items():
            with self.subTest(name=name):
                self.assertRegex(text, re.compile(rf"^{name} = {spell_id}$", re.M))

    def test_the_strand_look(self):
        strand = self.spells[FIRST]
        self.assertEqual(FIRST, 221700)                     # GM-TASKS (c) 1b's <STRAND_SPELL>
        self.assertEqual(strand.raw_overrides["SpellVisualID_1"], _visual("SV_STRAND"))
        self.assertEqual(_visual("SV_STRAND"), 94144)
        self.assertTrue(strand.raw_overrides["AttributesEx"] & ATTR1_IS_CHANNELED)
        self.assertEqual(int(strand.effects[0].apply_aura), int(AuraType.DUMMY))
        self.assertEqual(strand.duration_ms, -1)
        self.assertEqual(strand.raw_overrides["InterruptFlags"], 0)
        self.assertEqual(strand.raw_overrides["ChannelInterruptFlags"], 0)

    def test_the_tug_and_the_curse(self):
        lock = self.spells[221701]
        self.assertEqual(lock.duration_ms, int(_tune("kTuggedMs")[0]))
        self.assertEqual(lock.attributes & ATTR0_HIDDEN, ATTR0_HIDDEN)
        slow, root = self.spells[221702], self.spells[221703]
        self.assertEqual(int(slow.effects[0].apply_aura), int(AuraType.MOD_DECREASE_SPEED))
        self.assertEqual(slow.effects[0].base_points + slow.effects[0].die_sides, -int(_tune("kTugSlowPct")[0]))
        self.assertEqual(int(root.effects[0].apply_aura), int(AuraType.MOD_ROOT))
        for s in (slow, root):
            self.assertEqual(s.duration_ms, int(_tune("kTugMs")[0]))
            self.assertEqual(s.dispel, 0)
            self.assertEqual(s.raw_overrides["SpellVisualID_1"], _visual("TK_WEB"))
        normal, heroic = _tune("kCurseCap")
        for spell_id, stacks in ((221706, normal), (221707, heroic)):
            curse = self.spells[spell_id]
            self.assertEqual(curse.dispel, DISPEL_CURSE)
            self.assertEqual(int(curse.effects[0].apply_aura), int(AuraType.HASTE_ALL))
            self.assertEqual(curse.effects[0].base_points + curse.effects[0].die_sides,
                             -int(_tune("kCursePctPerStack")[0]))
            self.assertEqual(curse.raw_overrides["CumulativeAura"], int(stacks))
            self.assertEqual(curse.duration_ms, int(_tune("kCurseMs")[0]))

    def test_pounce_spray_spin_poison(self):
        look = self.spells[221705]
        self.assertEqual(look.raw_overrides["SpellVisualID_1"], _visual("SV_POUNCE"))
        self.assertNotIn("3942", FILE.read_text(encoding="utf-8").replace("SV 3942", ""))
        mark = self.spells[221708]
        self.assertEqual(mark.duration_ms, int(_tune("kSprayWarnMs")[0]))
        spray_root = self.spells[221710]
        self.assertEqual(int(spray_root.effects[0].apply_aura), int(AuraType.MOD_ROOT))
        self.assertEqual(spray_root.duration_ms, int(_tune("kSprayRootMs")[0]))
        spin = self.spells[221711]
        self.assertEqual(spin.cast_time_ms, int(_tune("kSpinCastMs")[0]))
        self.assertGreaterEqual(spin.cast_time_ms, 1500)
        self.assertEqual(spin.raw_overrides["InterruptFlags"], 15)          # kickable
        self.assertEqual(spin.raw_overrides["PreventionType"], 1)
        self.assertEqual(int(spin.effects[0].type), int(EffectType.DUMMY))
        poison = self.spells[221712]
        self.assertEqual(poison.dispel, DISPEL_POISON)
        self.assertEqual(int(poison.effects[0].apply_aura), int(AuraType.PERIODIC_DAMAGE))
        self.assertEqual(poison.effects[0].base_points + poison.effects[0].die_sides,
                         int(_tune("kPoisonHundredthsPerTick")[0]))
        self.assertEqual(poison.effects[0].amplitude, int(_tune("kPoisonTickMs")[0]))
        self.assertEqual(poison.duration_ms, int(_tune("kPoisonMs")[0]))
        self.assertIn((221712, "spell_dungeon_refflat_periodic"), self.scripts)

    def test_aura_texts_are_number_free(self):
        for spell_id, s in self.spells.items():
            with self.subTest(spell=spell_id):
                text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
                self.assertIsNone(re.search(r"[0-9$]", text))

    def test_the_units(self):
        anchor = self.rows[ANCHOR]
        self.assertEqual(int(anchor["unit_flags"]) & HELPER_FLAGS, HELPER_FLAGS)
        self.assertEqual(anchor["ScriptName"], "")
        self.assertEqual(self.models[ANCHOR]["CreatureDisplayID"], _visual("DISPLAY_INVISIBLE_STALKER"))
        self.assertRegex(REWORK.read_text(encoding="utf-8"), rf"NPC_STRAND_ANCHOR\s*= {ANCHOR},")
        boss = self.edits[TUTENKASH]
        self.assertEqual(boss["ScriptName"], "boss_tutenkash_rework")
        self.assertEqual(boss["AIName"], "")
        cpp = BOSS.read_text(encoding="utf-8")
        registered = set(re.findall(r"^\s*RegisterDungeonReworkCreatureAI\((\w+),", cpp, re.M))
        self.assertEqual(registered, {"boss_tutenkash_rework", *SCRIPTS.values()})
        for entry, script in SCRIPTS.items():
            with self.subTest(entry=entry):
                row = self.edits[entry]
                self.assertEqual((row["ScriptName"], row["AIName"]), (script, ""))
                health = math.ceil(BASE_HP[entry] * float(row["HealthModifier"]))
                self.assertGreaterEqual(health, HEALTH[entry])
                self.assertLessEqual(health, HEALTH[entry] + 5)
        fiend, reaver = _tune("kFiendHealth"), _tune("kReaverHealth")
        self.assertEqual((int(fiend[0]), int(reaver[0])), (HEALTH[TOMB_FIEND], HEALTH[TOMB_REAVER]))

    def test_tags_match_g1(self):
        if not DRILL.exists():
            self.skipTest("mod-boss-mechanics source not beside the core")
        drill = DRILL.read_text(encoding="utf-8")
        cpp = _cpp_enum("TutenkashTags", "kTagBlock.first")
        for ours, theirs in G1_TAGS.items():
            with self.subTest(tag=ours):
                found = re.findall(rf"\b{theirs} = (\d+);", drill)
                self.assertEqual(len(found), 1, theirs)
                self.assertEqual(1080 + cpp[ours], int(found[0]))

    def test_the_rev(self):
        common, lines, comment = _texts()
        self.assertEqual(len(lines), 3)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(_flat(common.creature_text_sql(TUTENKASH, lines, comment)), _flat(rev))
        self.assertIn("UPDATE `creature_template_addon` SET `auras` = '8876' WHERE `entry` = 7355;", rev)
        self.assertIn("UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 7349;", rev)
        cpp = BOSS.read_text(encoding="utf-8")
        for group in ("EMOTE_RING = 0", "EMOTE_POUNCE = 1", "EMOTE_SPRAY = 2"):
            self.assertIn(group, cpp)
        self.assertIn("$n", lines[2]["text"])


if __name__ == "__main__":
    unittest.main()
