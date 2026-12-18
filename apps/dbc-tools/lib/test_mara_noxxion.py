"""
Maraudon build WP-D1, Noxxion: source/npcs/maraudon/noxxion.py against its C++ (modules/mod-dungeon-bosses
src/Maraudon/NoxxionLogic.h, boss_noxxion_rework.cpp) and its SQL rev (rev_noxxion_maraudon.sql).

Checks:
  - the file binds 13282 once through boss_binding and 13456 once through add_binding (npc_noxxion_spawn, SmartAI
    off, 1,800 health at 45, no immunity, both assist flags); every id it names in the reservation sits in its slice;
  - the eight spells sit in his slice (222300-222307 of 222300-222369) and NoxxionLogic.h names the same ids at the
    same offsets and the same count; the Slime Puddle is 302030 on both sides;
  - the kick table (none): no bar, nothing kickable; the one dispel is Toxic Volley's Poison;
  - Shed and Rupture are resolve copies (Nature); the puddle and the Volley are script hits that ignore caster
    modifiers; the Volley's Poison ticks at the header's amplitude for the header's life; Engorged carries the
    header's value and stacks to 255; the looks carry their ids and never the 47.8 yd SV 14860; the lob flies at the
    header's speed to a location;
  - the stalker is a not-selectable, not-attackable, no-XP helper wearing the invisible display;
  - the SQL rev deletes his last stock SmartAI rows and the Spawn's, writes creature_text_sql(13282, TEXTS,
    TEXT_COMMENT) (whitespace aside), and nothing else; the groups are the header's; no text says "cancel" (LS N21).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_noxxion.py
"""

from __future__ import annotations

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
from lib.test_mara_npcs import PACKAGE, load_common  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "NoxxionLogic.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_noxxion_maraudon.sql"
FILE = PACKAGE / "noxxion.py"

ENTRY = 13282
SPAWN = 13456
SPELLS = (222300, 222369)
CREATURES = (302030, 302037)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(SHED_LOB, SHED_LAND_LOOK, SHED_HIT, RUPTURE_HIT, ENGORGED, PUDDLE_HIT, PUDDLE_LOOK, VOLLEY) = range(222300, 222308)
STALKER = 302030
DISPLAY_INVISIBLE_STALKER = 11686

SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_PERIODIC_DAMAGE = 3
AURA_MOD_DAMAGE_PERCENT_DONE = 79
DISPEL_POISON = 4
TARGET_DEST_DEST = 87
TARGET_FLAG_DEST_LOCATION = 0x40
RESOLVE = "spell_boss_mechanics_resolve"
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
ASSIST_FLAGS = 0x02000000 | 0x04000000
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
WRONG_PUDDLE_SV = 14860
BASE_HEALTH_WARRIOR_45 = 1848


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "noxxion.py"):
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
    """noxxion.py's TEXTS and TEXT_COMMENT, read from its source (importing the file needs the registry's columns)."""
    common = load_common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("]\n", start) + 2
    namespace = {"boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _header_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}};", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class MaraNoxxionTextTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("NOXXION = 13282", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(NOXXION,", self.text)), 1)
        self.assertIn("boss_binding(NOXXION", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)
        self.assertEqual(len(re.findall(r"creature_template_columns\(NOXXIONS_SPAWN,", self.text)), 1)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


class MaraNoxxionDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(SHED_LOB, VOLLEY + 1)))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine, "creature": [STALKER]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({SHED_LOB + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {SHED_LOB + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        helpers = dict(re.findall(r"(NPC_\w+)\s*=\s*kCreatureSlice\.first \+ (\d+)", _header()))
        self.assertEqual({CREATURES[0] + int(n) for n in helpers.values()}, {STALKER})
        for name, offset in helpers.items():
            self.assertRegex(dt, rf"\b{name} = {CREATURES[0] + int(offset)}\b", name)

    def test_kick_and_dispel_table(self):
        # s3.5: no bar and no kick; the one dispel is the Volley's Poison.
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)], [])
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])
        self.assertEqual({i: int(s.get("dispel") or 0) for i, s in self.spells.items() if int(s.get("dispel") or 0)},
                         {VOLLEY: DISPEL_POISON})

    def test_hits(self):
        for spell_id in (SHED_HIT, RUPTURE_HIT):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(int(self.spells[spell_id]["school"]), SCHOOL_NATURE)
        self.assertEqual({i for i, name in self.scripts if name == RESOLVE}, {SHED_HIT, RUPTURE_HIT})
        for spell_id in (PUDDLE_HIT, VOLLEY):
            s = self.spells[spell_id]
            self.assertEqual(int(s["school"]), SCHOOL_NATURE)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)

    def test_volley_poison(self):
        s = self.spells[VOLLEY]
        poison = _effect(s, 1)
        self.assertEqual((int(poison["type"]), int(poison["apply_aura"])), (EFFECT_APPLY_AURA, AURA_PERIODIC_DAMAGE))
        self.assertEqual(int(poison.get("base_points") or 0), 0)
        self.assertEqual(int(poison["amplitude"]), int(_header_number("kVolleyPoisonTickMs")))
        self.assertEqual(int(s["duration_ms"]), int(_header_number("kVolleyPoisonMs")))
        self.assertEqual(int(_header_number("kVolleyPoisonMs")) // int(poison["amplitude"]), 5)

    def test_engorged(self):
        s = self.spells[ENGORGED]
        e = _effect(s)
        self.assertEqual((int(e["type"]), int(e["apply_aura"])), (EFFECT_APPLY_AURA, AURA_MOD_DAMAGE_PERCENT_DONE))
        self.assertEqual(int(e["base_points"]), int(_header_number("kEngorgedPct")))
        self.assertEqual(int(e["misc_value"]), 127)
        self.assertEqual(int(s["duration_ms"]), -1)
        self.assertEqual(_raw(s, "CumulativeAura"), int(_header_number("kEngorgedCeiling")))
        self.assertEqual(_header_nh("kEngorgedCap"), (5.0, 0.0))
        for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
            self.assertNotRegex(str((s.get("raw_overrides") or {}).get(column, "")), r"[0-9$]")

    def test_looks(self):
        lob = self.spells[SHED_LOB]
        self.assertEqual(int(_effect(lob)["implicit_target_a"]), TARGET_DEST_DEST)
        self.assertEqual(_raw(lob, "Targets"), TARGET_FLAG_DEST_LOCATION)
        self.assertEqual(float((lob.get("raw_overrides") or {})["Speed"]), _header_number("kLobSpeed"))
        self.assertEqual(_raw(lob, "SpellVisualID_1"), int(_header_number("kShed")))
        self.assertEqual(_raw(self.spells[SHED_LAND_LOOK], "SpellVisualID_1"), int(_header_number("kShedLand")))
        self.assertEqual(_raw(self.spells[PUDDLE_LOOK], "SpellVisualID_1"), int(_header_number("kPuddle")))
        self.assertEqual(int(self.spells[PUDDLE_LOOK]["duration_ms"]), -1)
        self.assertEqual(_raw(self.spells[VOLLEY], "SpellVisualID_1"), int(_header_number("kVolley")))
        for s in self.spells.values():
            self.assertNotEqual(_raw(s, "SpellVisualID_1"), WRONG_PUDDLE_SV)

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
        self.assertEqual(boss.get("ScriptName"), "boss_noxxion_rework")
        self.assertEqual(boss.get("AIName"), "")
        for column in ("faction", "DamageModifier", "minlevel", "rank"):
            self.assertNotIn(column, boss)
        self.assertEqual(len(self.edits[SPAWN]), 1)
        spawn = self.edits[SPAWN][0]
        self.assertEqual(spawn.get("ScriptName"), "npc_noxxion_spawn")
        self.assertIn('kSpawnScriptName[] = "npc_noxxion_spawn"', _header())
        self.assertEqual(spawn.get("AIName"), "")
        self.assertEqual(int(spawn["CreatureImmunitiesId"]), 0)
        self.assertEqual(int(spawn["flags_extra"]) & ASSIST_FLAGS, ASSIST_FLAGS)
        built = BASE_HEALTH_WARRIOR_45 * float(spawn["HealthModifier"])
        self.assertAlmostEqual(built, _header_nh("kSpawnHealth")[0], delta=5)
        for column in ("faction", "minlevel", "maxlevel"):
            self.assertNotIn(column, spawn)
        helper = self.creatures[STALKER]
        self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(helper.get("lootid") or 0), 0)
        self.assertEqual(int(self.models[STALKER]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)


class MaraNoxxionSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        common, texts, comment = _texts()
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(ENTRY, texts, comment).split(";")
                    if s.strip()]
        found = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(found, rendered)
        groups = [int(g) for name, g in re.findall(r"(TEXT_\w+)\s*=\s*(\d+),", _header())]
        self.assertEqual(sorted(groups), sorted(line["group"] for line in texts))
        self.assertTrue(all(line["type"] == 41 for line in texts))

    def test_smart_scripts(self):
        found = [s for s in self.statements if "smart_scripts" in s]
        self.assertEqual(found, [
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13282 AND `id` IN (0, 1)",
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13456 AND `id` = 0",
        ])

    def test_touches_nothing_else(self):
        self.assertEqual(len(self.statements), 4)
        body = " ".join(self.statements).lower()
        for word in ("faction", "creature_addon", "waypoint", "creature_template", "update ", "`creature`"):
            self.assertNotIn(word, body, word)


if __name__ == "__main__":
    unittest.main()
