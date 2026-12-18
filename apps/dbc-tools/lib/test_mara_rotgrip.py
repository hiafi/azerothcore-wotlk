"""
Maraudon build WP-D6, Rotgrip: source/npcs/maraudon/rotgrip.py against its C++ (modules/mod-dungeon-bosses
src/Maraudon/RotgripLogic.h, boss_rotgrip_rework.cpp) and its SQL rev (rev_rotgrip_maraudon.sql).

Checks:
  - the file binds 13596 once through boss_binding (S0's stub checks kept); every id it names in the reservation sits
    in its slice;
  - the thirteen spells sit in his slice (222620-222632 of 222620-222689) and RotgripLogic.h names the same ids at the
    same offsets and the same count; the slick's look is 302070 and the Young Rotjaw 302071 on both sides;
  - the kick table (none): Snap's bar is the one cast time and it is not kickable; nothing is dispellable;
  - Snap is a resolve copy; the bleed tick, Thrash and Fatal Bite are Nature script hits that ignore caster modifiers;
    the heal is a script heal on himself; Bleeding and Blood Frenzy stack to 255 with no duration; Frenzied carries the
    header's percents; the mark lasts the header's warning; the looks carry their ids;
  - the slick's look is a not-selectable, not-attackable, no-XP helper on the blood pool; the Young Rotjaw is level 60,
    5,000 health, its script bound, no XP, both assist flags, no loot;
  - the SQL rev deletes his two stock SmartAI rows, writes creature_text_sql(13596, TEXTS, TEXT_COMMENT) (whitespace
    aside), and nothing else; the groups are the header's; no text says "cancel" (LS N21).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_rotgrip.py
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
HEADER = MODULE_DIR / "RotgripLogic.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_rotgrip_maraudon.sql"
FILE = PACKAGE / "rotgrip.py"

ENTRY = 13596
SPELLS = (222620, 222689)
CREATURES = (302070, 302075)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(BLEEDING, BLEED_TICK, PUNCTURE, SNAP_BAR, SNAP_HIT, THRASH, THRASH_LOOK, FRENZIED, BLOOD_FRENZY, MARK, FATAL_BITE,
 FATAL_HEAL, ROTJAW_BITE) = range(222620, 222633)
SLICK_LOOK = 302070
ROTJAW = 302071

SCHOOL_PHYSICAL_MASK = 1
SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
EFFECT_HEAL = 10
AURA_DUMMY = 4
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_MELEE_HASTE = 138
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
ASSIST_FLAGS = 0x02000000 | 0x04000000
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
BASE_HEALTH_WARRIOR_60 = 3052


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "rotgrip.py"):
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
    """rotgrip.py's TEXTS and TEXT_COMMENT, read from its source (importing the file needs the registry's columns)."""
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


class MaraRotgripTextTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("ROTGRIP = 13596", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(ROTGRIP,", self.text)), 1)
        self.assertIn("boss_binding(ROTGRIP", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


class MaraRotgripDeclarationTest(unittest.TestCase):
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
        self.assertEqual(mine, list(range(BLEEDING, ROTJAW_BITE + 1)))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine, "creature": [SLICK_LOOK, ROTJAW]}),
                         [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({BLEEDING + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {BLEEDING + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        helpers = dict(re.findall(r"(NPC_\w+)\s*=\s*kCreatureSlice\.first \+ (\d+)", _header()))
        self.assertEqual({CREATURES[0] + int(n) for n in helpers.values()}, {SLICK_LOOK, ROTJAW})
        for name, offset in helpers.items():
            self.assertRegex(dt, rf"\b{name} = {CREATURES[0] + int(offset)}\b", name)

    def test_kick_and_dispel_table(self):
        # s3.5: no kick and no dispel; Snap's bar is the only cast time and it cannot be kicked.
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)], [SNAP_BAR])
        self.assertEqual(int(self.spells[SNAP_BAR]["cast_time_ms"]), int(_header_number("kSnapCastMs")))
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("dispel") or 0)], [])
        for spell_id in (BLEEDING, MARK):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & ATTR0_NO_IMMUNITIES, spell_id)

    def test_hits(self):
        self.assertEqual({i for i, name in self.scripts if name == RESOLVE}, {SNAP_HIT})
        self.assertEqual(int(self.spells[SNAP_HIT]["school"]), SCHOOL_PHYSICAL_MASK)
        for spell_id in (BLEED_TICK, THRASH, FATAL_BITE):
            s = self.spells[spell_id]
            self.assertEqual(int(s["school"]), SCHOOL_NATURE, spell_id)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        heal = self.spells[FATAL_HEAL]
        self.assertEqual(int(_effect(heal)["type"]), EFFECT_HEAL)
        self.assertEqual(int(_effect(heal).get("base_points") or 0), 0)

    def test_stacks_and_auras(self):
        for spell_id in (BLEEDING, BLOOD_FRENZY):
            s = self.spells[spell_id]
            self.assertEqual(int(s["duration_ms"]), -1)
            self.assertEqual(_raw(s, "CumulativeAura"), int(_header_number("kBleedCeiling")))
        self.assertEqual(int(_header_number("kBloodFrenzyCeiling")), int(_header_number("kBleedCeiling")))
        self.assertEqual(_header_nh("kBleedCap"), (10.0, 0.0))
        self.assertEqual(int(_effect(self.spells[BLEEDING])["apply_aura"]), AURA_DUMMY)
        frenzied = self.spells[FRENZIED]
        self.assertEqual(int(frenzied["duration_ms"]), -1)
        self.assertEqual((int(_effect(frenzied)["apply_aura"]), int(_effect(frenzied)["base_points"])),
                         (AURA_MOD_DAMAGE_PERCENT_DONE, int(_header_number("kFrenziedDamagePct"))))
        self.assertEqual((int(_effect(frenzied, 1)["apply_aura"]), int(_effect(frenzied, 1)["base_points"])),
                         (AURA_MOD_MELEE_HASTE, int(_header_number("kFrenziedHastePct"))))
        bf = _effect(self.spells[BLOOD_FRENZY])
        self.assertEqual((int(bf["apply_aura"]), int(bf["base_points"])),
                         (AURA_MOD_DAMAGE_PERCENT_DONE, int(_header_number("kBloodFrenzyPct"))))
        self.assertEqual(int(self.spells[MARK]["duration_ms"]), int(_header_number("kFatalBiteWarnMs")))
        for s in self.spells.values():
            for column in ("AuraDescription_Lang_enUS",):
                self.assertNotRegex(str((s.get("raw_overrides") or {}).get(column, "")), r"[0-9$]")

    def test_looks(self):
        expected = {
            BLEEDING: "kBleed", PUNCTURE: "kBite", ROTJAW_BITE: "kBite", FATAL_BITE: "kFatalBite",
            THRASH_LOOK: "kThrash", FRENZIED: "kFrenzy",
        }
        for spell_id, name in expected.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), int(_header_number(name)), spell_id)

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
        self.assertEqual(boss.get("ScriptName"), "boss_rotgrip_rework")
        self.assertEqual(boss.get("AIName"), "")
        for column in ("faction", "DamageModifier", "minlevel", "rank"):
            self.assertNotIn(column, boss)
        look = self.creatures[SLICK_LOOK]
        self.assertEqual(int(look["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(look["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(look.get("lootid") or 0), 0)
        self.assertEqual(int(self.models[SLICK_LOOK]["CreatureDisplayID"]), int(_header_number("kPoolDisplay")))
        jaw = self.creatures[ROTJAW]
        self.assertEqual(jaw["ScriptName"], "npc_young_rotjaw")
        self.assertIn('kRotjawScriptName[] = "npc_young_rotjaw"', _header())
        self.assertEqual((int(jaw["minlevel"]), int(jaw["maxlevel"])), (60, 60))
        self.assertAlmostEqual(BASE_HEALTH_WARRIOR_60 * float(jaw["HealthModifier"]),
                               _header_number("kRotjawHealth"), delta=5)
        self.assertTrue(int(jaw["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(jaw["flags_extra"]) & ASSIST_FLAGS, ASSIST_FLAGS)
        self.assertEqual(int(jaw.get("lootid") or 0), 0)
        self.assertEqual(int(jaw.get("unit_flags") or 0) & UNIT_FLAGS_HELPER, 0)
        self.assertEqual(int(self.models[ROTJAW]["CreatureDisplayID"]), int(_header_number("kWhelpDisplay")))


class MaraRotgripSqlRevTest(unittest.TestCase):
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
        self.assertTrue(all(line["text"].startswith("%s") for line in texts))

    def test_smart_scripts(self):
        found = [s for s in self.statements if "smart_scripts" in s]
        self.assertEqual(found, [
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 13596 AND `id` IN (0, 1)",
        ])

    def test_touches_nothing_else(self):
        self.assertEqual(len(self.statements), 3)
        body = " ".join(self.statements).lower()
        for word in ("faction", "creature_addon", "waypoint", "creature_template", "update ", "`creature`"):
            self.assertNotIn(word, body, word)


if __name__ == "__main__":
    unittest.main()
