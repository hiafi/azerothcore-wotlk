"""
Sunken Temple build D1, Dreamscythe: source/npcs/sunken_temple/dreamscythe.py against its C++ (mod-dungeon-bosses
src/SunkenTemple/DreamscytheLogic.h, boss_dreamscythe_rework.cpp) and its SQL rev (rev_dreamscythe_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds 5721 once through boss_binding (S0's binding alone), every id it names in the
    reservation's spell, creature or GameObject range sits in its slice (223600-223679, 302125-302129, GOs none),
    _common.py names its entry;
  - the sixteen spells sit in the slice and DreamscytheLogic.h names the same ids at the same offsets and count; the
    Dream Stalker is 302125 on both sides;
  - the kick table (none): the two bars at the header's lengths, not interruptible; nothing dispellable; the Gale a
    channel at the header's length; the lane, the lingering lane, the bath and the pools resolve copies (Nature); the
    Turn Back and gust hits exact script amounts (Nature) ignoring caster modifiers; the heal an exact script amount on
    himself; No Way Back's stack limit the header's ceiling, its text number-free;
  - the looks carry V's ids and never the WRONG ones (66883, 56861, 71939, SV 4961);
  - the stalker: invisible, not selectable, not attackable, no XP, no loot, no script;
  - the texts the spec's in the header's groups (the stock 0 and 1 kept); the SQL rev the smart_scripts and condition
    deletes and creature_text_sql's output, nothing else; no text says "cancel" (LS N21).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_dreamscythe.py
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
from lib.dsl import registry  # noqa: E402
from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "dreamscythe.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "DreamscytheLogic.h"
CPP = MODULE_DIR / "boss_dreamscythe_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_dreamscythe_sunken_temple.sql"

ENTRIES = {"DREAMSCYTHE": 5721}
ENTRY = 5721
SPELLS = (223600, 223679)
CREATURES = (302125, 302129)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(BREATH_BAR, BREATH_HIT, LANE_HIT, BATH_HIT, TURN_BACK_BAR, TURN_BACK_HIT, GALE, GUST_HIT, DRIVEN_OUT_LOOK,
 DRIVEN_OUT_HEAL, BATH_LOOK, MIST_LOOK, POOL_LOOK, POOL_HIT, PULL_BREATH, NO_WAY_BACK) = range(223600, 223616)
STALKER = 302125
DISPLAY_INVISIBLE_STALKER = 11686

SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
EFFECT_HEAL = 10
AURA_DUMMY = 4
ATTR1_IS_CHANNELED = 0x00000004
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"
# VISUALS-REPORT Dreamscythe: never wired (66883 Slime Pool, 56861 Gale, 71939 Nightmare Cloud: spell ids; 4961 the
# stock Wing Buffet SV).
WRONG_IDS = (66883, 56861, 71939, 4961)

# The spec's lines (S:560-570): the stock aggro and Turn Back yells kept (0 and 1), the five new ones D1's rev writes.
STOCK_GROUPS = (0, 1)
SPEC_TEXTS = {
    2: ("%s draws back his wings. Stand together!", 41),
    3: ("%s beats his wings. Run into the wind!", 41),
    4: ("Out. Back to the waking world with you.", 14),
    5: ("No further. The dreamer sleeps on.", 14),
    6: ("You... will wake him...", 14),
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "dreamscythe.py"):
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


def _texts():
    """The DT file's TEXTS and TEXT_COMMENT, read from its source (the file needs the registry to import)."""
    common = load_common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("]\n", start) + 2
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d1", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class SunkDreamscytheStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES))
        for const, entry in ENTRIES.items():
            with self.subTest(entry=entry):
                self.assertIn(f"{const} = {entry}", self.text)
                self.assertEqual(len(re.findall(rf"creature_template_columns\({const},", self.text)), 1)
                self.assertIn(f"boss_binding({const}", self.text)
                self.assertIn(entry, self.common.SCRIPT_NAMES)
                self.assertIn(entry, self.common.HEALTH_MODIFIER)
                self.assertIn(entry, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if value in S0_UNITS:
                continue
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)
            if RESERVATION_GAMEOBJECTS[0] <= value <= RESERVATION_GAMEOBJECTS[1]:
                self.assertIsNotNone(GAMEOBJECTS, value)
                self.assertTrue(GAMEOBJECTS[0] <= value <= GAMEOBJECTS[1], value)

    def test_never_the_gears_names(self):
        # The gear's prefixes and shapes are the gear's (BRIEF-D1): never named here.
        self.assertNotIn("sunk_item", self.text)
        self.assertIsNone(re.search(r"\bst_\w+", self.text))


class SunkDreamscytheDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(BREATH_BAR, NO_WAY_BACK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine, "creature": [STALKER]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({BREATH_BAR + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {BREATH_BAR + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        helpers = dict(re.findall(r"(NPC_\w+)\s*=\s*kCreatureSlice\.first \+ (\d+)", _header()))
        self.assertEqual({CREATURES[0] + int(n) for n in helpers.values()}, {STALKER})
        for name, offset in helpers.items():
            self.assertRegex(dt, rf"\b{name} = {CREATURES[0] + int(offset)}\b", name)

    def test_kick_and_dispel_table(self):
        # s3.5: no kick (the bars are not interruptible), no dispel.
        bars = {i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)}
        self.assertEqual(bars, {BREATH_BAR, TURN_BACK_BAR})
        self.assertEqual(int(self.spells[BREATH_BAR]["cast_time_ms"]), int(_header_number("kBreathCastMs")))
        self.assertEqual(int(self.spells[TURN_BACK_BAR]["cast_time_ms"]), int(_header_number("kTurnBackCastMs")))
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "ChannelInterruptFlags")], [])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("dispel") or 0)], [])

    def test_gale_channel(self):
        s = self.spells[GALE]
        self.assertTrue(_raw(s, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(int(s["duration_ms"]), int(_header_number("kGaleChannelMs")))
        self.assertEqual((int(_effect(s)["type"]), int(_effect(s)["apply_aura"])), (EFFECT_APPLY_AURA, AURA_DUMMY))
        self.assertEqual(int(_effect(s)["implicit_target_a"]), TARGET_UNIT_CASTER)

    def test_hits(self):
        resolves = {BREATH_HIT, LANE_HIT, BATH_HIT, POOL_HIT}
        for spell_id in resolves:
            self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)
            self.assertEqual(int(self.spells[spell_id]["school"]), SCHOOL_NATURE)
        self.assertEqual({i for i, name in self.scripts if name == RESOLVE_SCRIPT}, resolves)
        for spell_id in (TURN_BACK_HIT, GUST_HIT):
            s = self.spells[spell_id]
            self.assertEqual(int(s["school"]), SCHOOL_NATURE)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s)["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        heal = self.spells[DRIVEN_OUT_HEAL]
        self.assertEqual(int(_effect(heal)["type"]), EFFECT_HEAL)
        self.assertEqual(int(_effect(heal)["implicit_target_a"]), TARGET_UNIT_CASTER)
        self.assertEqual(int(_effect(heal).get("base_points") or 0), 0)

    def test_no_way_back(self):
        s = self.spells[NO_WAY_BACK]
        self.assertEqual(int(s["duration_ms"]), -1)
        self.assertEqual(_raw(s, "CumulativeAura"), int(_header_number("kNoWayBackCeilingSteps")))
        for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
            self.assertNotRegex(str((s.get("raw_overrides") or {}).get(column, "")), r"[0-9$]")

    def test_looks(self):
        expect = {
            BREATH_BAR: "DS_BREATH", PULL_BREATH: "DS_BREATH", TURN_BACK_BAR: "DS_WING_BUFFET", GUST_HIT: "DS_GUST",
            DRIVEN_OUT_LOOK: "DS_BLINK", BATH_LOOK: "DS_ACID_BATH_STATE", MIST_LOOK: "DS_MIST_6",
            POOL_LOOK: "DS_ACID_POOL",
        }
        for spell_id, name in expect.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name))
        for spell_id in (BATH_LOOK, MIST_LOOK, POOL_LOOK):
            self.assertEqual(int(self.spells[spell_id]["duration_ms"]), -1)
        for s in self.spells.values():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), WRONG_IDS)
        text = FILE.read_text(encoding="utf-8")
        for wrong in WRONG_IDS:
            self.assertNotRegex(text, rf"=\s*{wrong}\b", wrong)

    def test_no_cancel_text(self):
        # LS N21: player-facing text never says "cancel".
        for s in self.spells.values():
            raw = s.get("raw_overrides") or {}
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                self.assertNotIn("cancel", str(raw.get(column, "")).lower())
        _, texts, _ = _texts()
        for line in texts:
            self.assertNotIn("cancel", line["text"].lower())

    def test_bindings(self):
        self.assertEqual(len(self.edits[ENTRY]), 1)
        boss = self.edits[ENTRY][0]
        self.assertEqual(boss.get("ScriptName"), "boss_dreamscythe_rework")
        self.assertEqual(boss.get("AIName"), "")
        for column in ("faction", "DamageModifier", "minlevel", "rank"):
            self.assertNotIn(column, boss)
        helper = self.creatures[STALKER]
        self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(helper.get("lootid") or 0), 0)
        self.assertFalse(helper.get("ScriptName"))
        self.assertFalse(int(helper.get("difficulty_entry_1") or 0))
        self.assertEqual(int(self.models[STALKER]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)


class SunkDreamscytheSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_spec_and_the_rendered_block(self):
        common, texts, comment = _texts()
        self.assertEqual({line["group"]: (line["text"], line["type"]) for line in texts}, SPEC_TEXTS)
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(ENTRY, texts, comment).split(";")
                    if s.strip()]
        found = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(found, rendered)
        groups = [int(g) for _, g in re.findall(r"(TEXT_\w+)\s*=\s*(\d+),", _header())]
        self.assertEqual(sorted(groups), sorted(list(STOCK_GROUPS) + [line["group"] for line in texts]))
        self.assertNotRegex(" ".join(found), r"`GroupID` IN \([^)]*\b[01]\b")

    def test_smart_scripts_and_condition(self):
        found = [s for s in self.statements if "smart_scripts" in s or "conditions" in s]
        self.assertEqual(found, [
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5721 AND `id` IN (0, 1, 2, 3, 4, "
            "5)",
            "DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 3 AND `SourceEntry` = "
            "5721 AND `SourceId` = 0 AND `ConditionTypeOrReference` = 13",
        ])

    def test_touches_nothing_else(self):
        self.assertEqual(len(self.statements), 4)
        body = " ".join(self.statements).lower()
        for word in ("faction", "creature_addon", "waypoint", "creature_template", "update ", "`creature`"):
            self.assertNotIn(word, body, word)


class SunkDreamscytheCppTest(unittest.TestCase):
    def test_cpp_names_the_header_texts(self):
        cpp = CPP.read_text(encoding="utf-8")
        for name in ("TEXT_AGGRO", "TEXT_TURN_BACK_YELL", "TEXT_TURN_BACK_EMOTE", "TEXT_GALE", "TEXT_DRIVEN_OUT",
                     "TEXT_LINE_LOST", "TEXT_DEATH"):
            self.assertIn(f"Talk({name}", cpp, name)
        self.assertNotIn("sunk_item", cpp)


if __name__ == "__main__":
    unittest.main()
