"""
Blackfathom Deeps build WP-D8H, The Void (Aku'mai's hard mode): source/npcs/blackfathom_deeps/akumai_hard_mode.py
against its C++ (modules/mod-dungeon-bosses src/BlackfathomDeeps/TheVoidLogic.h, akumai_hard_mode.cpp,
go_twilight_reliquary.cpp), D8's akumai.py and its SQL rev (data/sql/updates/pending_db_world/
rev_the_void_blackfathom_deeps.sql).
Checks:
  - the spells sit in The Void's slice (221480-221498 of 221480-221539) and TheVoidLogic.h names the same ids at the
    same offsets and the same count; the creatures are 301952, 301953 and 301955 on every side;
  - the kick table: the Void Globule's Shadow Bolt is the one kickable cast (Shadow, InterruptFlags 15, silence
    prevention, the header's cast time and range); Void Blast and Void Cloud are must-land bars at D8's lengths;
    nothing is dispellable;
  - the registry hits are Shadow resolve copies; the bolt is a script hit that ignores caster modifiers;
  - Shadow Seep: aura 133 at -10 and aura 87 at +25 (Shadow), 9 stacks, until washed, cannot be canceled, ends with a
    map change; Dark Protection: aura 87 at -99 for every school, a buff; the tenth stack's death is an instakill;
  - the looks carry WP-V's VO_ ids; the wreath stays after combat; the lob is the destination missile at D8's speed;
  - the creatures: the scripts the .cpp registers, level 60, the health the header names (the engine's rounding),
    the displays; the stalker is a kit helper;
  - the rev's npc_text rows are RELIQUARY_TEXTS, number-free, at the header's ids, and count their values.
Run directly:
    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_blackfathom_deeps_the_void.py
"""

from __future__ import annotations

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
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "BlackfathomDeeps"
HEADER = MODULE_DIR / "TheVoidLogic.h"
AKUMAI_HEADER = MODULE_DIR / "AkumaiLogic.h"
SHARED_HEADER = MODULE_DIR / "BlackfathomDeepsRework.h"
SOURCE = MODULE_DIR / "akumai_hard_mode.cpp"
RELIQUARY_SOURCE = MODULE_DIR / "go_twilight_reliquary.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_the_void_blackfathom_deeps.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "blackfathom_deeps"
DT_FILE = PACKAGE / "akumai_hard_mode.py"
AKUMAI_DT = PACKAGE / "akumai.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221480, 221540)
(DARK_PROTECTION, SHADOW_SEEP, VOID_BLAST, VOID_BLAST_HIT, VOID_BLAST_LOOK, VOID_FANG, VOID_CLOUD, VOID_CLOUD_LOOK,
 VOID_SPIT_LOB, VOID_SPIT_HIT, VOID_PUDDLE_HIT, VOID_PUDDLE_LOOK, VOID_BURST_HIT, SHADOW_BOLT, WREATHED,
 RELIQUARY_POUR, VOIDSPAWN_RISE, VOIDSPAWN_SINK, SEEP_DEATH) = range(221480, 221499)
VOID_GLOBULE = 301952
VOIDSPAWN = 301953
VOID_STALKER = 301955

SCHOOL_SHADOW = 32
SCHOOL_MASK_ALL = 127
EFFECT_INSTAKILL = 1
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_INCREASE_HEALTH_PERCENT = 133
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR0_CANT_CANCEL = 0x80000000
ATTR1_AURA_STAYS_AFTER_COMBAT = 0x02000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
TARGET_DEST_DEST = 87
TARGET_FLAG_DEST_LOCATION = 0x40
WARRIOR_60_BASE = 3052              # creature_classlevelstats level 60 class 1 basehp0 (SELECT 2026-12-11)
NPC_TEXT_COLUMNS = ("ID", "text0_0", "text0_1", "BroadcastTextID0", "lang0", "Probability0")


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "blackfathom_deeps"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", DT_FILE.name):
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


def _dt_module():
    """akumai_hard_mode.py's constants (RELIQUARY_TEXTS) without the registry: its relative imports resolve through a
    throwaway package."""
    spec = importlib.util.spec_from_file_location("bfd_the_void_texts", DT_FILE)
    text = DT_FILE.read_text(encoding="utf-8")
    block = re.search(r"^RELIQUARY_TEXT_OPEN = .*?^}\n", text, re.M | re.S).group(0)
    namespace: dict = {}
    exec(compile(block, str(spec.origin), "exec"), namespace)      # noqa: S102 - a literal dict from our own file
    return namespace


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def _number(text: str, name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", text)
    assert match, name
    return float(match.group(1))


def _dt_number(text: str, name: str) -> float:
    match = re.search(rf"^{name} = (-?[\d.]+)", text, re.M)
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9]+)", _text(VISUALS), re.M))
    value = values[name]
    while not value.isdigit():          # an alias (VO_SEEP = SHIPPED_SHADOW_DOTS)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(text: str) -> list[str]:
    text = re.sub(r"^--.*$", "", text, flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


def _sql_strings(fragment: str) -> list[str]:
    """The quoted values of a row, adjacent literals joined (MySQL concatenates 'a' 'b')."""
    out: list[str] = []
    for m in re.finditer(r"('(?:[^']|'')*'(?:\s+'(?:[^']|'')*')*)|(-?\d+)", fragment):
        if m.group(1):
            out.append("".join(p.replace("''", "'") for p in re.findall(r"'((?:[^']|'')*)'", m.group(1))))
        else:
            out.append(m.group(2))
    return out


class TheVoidDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}
        cls.edits = [e for e in reg.creature_template_edits]
        cls.dt = _text(DT_FILE)
        cls.header = _text(HEADER)
        cls.akumai_header = _text(AKUMAI_HEADER)
        cls.source = _text(SOURCE)

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(DARK_PROTECTION, SEEP_DEATH + 1)))
        self.assertEqual(id_blocks.out_of_reservation(
            "blackfathom_deeps", {"spell": mine, "creature": [VOID_GLOBULE, VOIDSPAWN, VOID_STALKER]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", self.header))
        self.assertEqual({DARK_PROTECTION + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_number(self.header, "kSpellsUsed")), len(mine))
        for name, offset in names.items():
            self.assertRegex(self.dt, rf"\b{name} = {DARK_PROTECTION + int(offset)}\b", name)
        self.assertRegex(self.dt, rf"\bSPELLS_USED = {len(mine)}\b")
        self.assertIn("kSpellsVoid{ 221480, 221539 }", _text(SHARED_HEADER))
        self.assertIn("kCreaturesAkumai{ 301950, 301956 }", _text(SHARED_HEADER))
        offsets = dict(re.findall(r"(NPC_\w+)\s*=\s*BlackfathomDeepsRework::kCreaturesAkumai\.first \+ (\d+)",
                                  self.akumai_header + self.header))
        self.assertEqual(int(offsets["NPC_VOID_GLOBULE"]), VOID_GLOBULE - 301950)
        self.assertEqual(int(offsets["NPC_VOIDSPAWN"]), VOIDSPAWN - 301950)
        self.assertEqual(int(offsets["NPC_VOID_STALKER"]), VOID_STALKER - 301950)
        for name, entry in (("NPC_VOID_GLOBULE", VOID_GLOBULE), ("NPC_VOIDSPAWN", VOIDSPAWN),
                            ("NPC_VOID_STALKER", VOID_STALKER)):
            self.assertIn(f"{name} = {entry}", self.dt)

    def test_kick_table(self):
        akumai_dt = _text(AKUMAI_DT)
        for spell_id, cast, dt_name in ((VOID_BLAST, "kBlastMarkMs", "BLAST_CAST_MS"),
                                        (VOID_CLOUD, "kCloudCastMs", "CLOUD_CAST_MS")):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), SCHOOL_SHADOW, spell_id)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(s["cast_time_ms"]), int(_number(self.akumai_header, cast)), spell_id)
            self.assertEqual(_dt_number(self.dt, dt_name), _dt_number(akumai_dt, dt_name), dt_name)
        bolt = self.spells[SHADOW_BOLT]
        self.assertEqual(_school(bolt), SCHOOL_SHADOW)
        self.assertEqual(_raw(bolt, "InterruptFlags"), 15)
        self.assertEqual(_raw(bolt, "PreventionType"), 1)
        self.assertEqual(int(bolt["cast_time_ms"]), int(_number(self.header, "kBoltCastMs")))
        self.assertAlmostEqual(float(bolt["range_yards"]), _number(self.header, "kBoltRangeYd"))
        self.assertNotIn("CastingTimeIndex", bolt["raw_overrides"])
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [SHADOW_BOLT])
        self.assertEqual([i for i, s in self.spells.items() if int(s.get("dispel") or 0)], [])
        # the descriptor's kick entry is this spell on the Void Globule
        self.assertIn("InterruptEntry(NPC_VOID_GLOBULE, SPELL_SHADOW_BOLT, Tune::kBoltKickPriority", self.source)

    def test_hits(self):
        for spell_id in (VOID_BLAST_HIT, VOID_SPIT_HIT, VOID_PUDDLE_HIT, VOID_BURST_HIT):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), SCHOOL_SHADOW, spell_id)
        bolt = self.spells[SHADOW_BOLT]
        self.assertEqual(int(_effect(bolt)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(_effect(bolt).get("base_points") or 0), 0)
        self.assertEqual(int(_effect(bolt).get("die_sides") or 0), 0)
        self.assertTrue(_raw(bolt, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertNotIn((SHADOW_BOLT, RESOLVE), self.scripts)
        death = self.spells[SEEP_DEATH]
        self.assertEqual(int(_effect(death)["type"]), EFFECT_INSTAKILL)
        self.assertTrue(int(death.get("attributes") or 0) & ATTR0_NO_IMMUNITIES)

    def test_shadow_seep(self):
        s = self.spells[SHADOW_SEEP]
        self.assertEqual(_raw(s, "CumulativeAura"), int(_number(self.header, "kSeepAuraCap")))
        self.assertEqual(int(_number(self.header, "kSeepDeathStacks")), _raw(s, "CumulativeAura") + 1)
        self.assertEqual(int(s["duration_ms"]), -1)
        self.assertEqual(int(s.get("dispel") or 0), 0)
        attrs = int(s.get("attributes") or 0)
        self.assertTrue(attrs & ATTR0_CANT_CANCEL and attrs & ATTR0_NO_IMMUNITIES and attrs & ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(_raw(s, "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP)
        health, taken = _effect(s, 0), _effect(s, 1)
        self.assertEqual((int(health["type"]), int(health["apply_aura"])),
                         (EFFECT_APPLY_AURA, AURA_MOD_INCREASE_HEALTH_PERCENT))
        self.assertEqual(int(health["base_points"]), -int(_number(self.header, "kSeepHealthCutPct")))
        self.assertEqual(int(health["die_sides"]), 0)
        self.assertEqual((int(taken["type"]), int(taken["apply_aura"])),
                         (EFFECT_APPLY_AURA, AURA_MOD_DAMAGE_PERCENT_TAKEN))
        self.assertEqual(int(taken["base_points"]), int(_number(self.header, "kSeepShadowTakenPct")))
        self.assertEqual(int(taken["misc_value"]), SCHOOL_SHADOW)
        self.assertEqual(int(taken["die_sides"]), 0)
        # the aura at its cap leaves health: 9 x 10% < 100%
        self.assertLess(_raw(s, "CumulativeAura") * -int(health["base_points"]), 100)
        self.assertFalse(re.search(r"[0-9$]", s["raw_overrides"]["AuraDescription_Lang_enUS"]))

    def test_dark_protection(self):
        s = self.spells[DARK_PROTECTION]
        e = _effect(s)
        self.assertEqual((int(e["type"]), int(e["apply_aura"])), (EFFECT_APPLY_AURA, AURA_MOD_DAMAGE_PERCENT_TAKEN))
        self.assertEqual(int(e["base_points"]), int(_number(self.header, "kDarkProtectionPct")))
        self.assertEqual(int(e["die_sides"]), 0)
        self.assertEqual(int(e["misc_value"]), SCHOOL_MASK_ALL)
        self.assertEqual(int(s["duration_ms"]), -1)
        self.assertFalse(int(s.get("attributes") or 0) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(_raw(s, "SpellVisualID_1"), _visual("VO_PROTECTION"))
        self.assertFalse(re.search(r"[0-9$]", s["raw_overrides"]["AuraDescription_Lang_enUS"]))

    def test_looks(self):
        for spell_id, name in ((VOID_BLAST_LOOK, "VO_BLAST"), (SHADOW_SEEP, "VO_SEEP"), (VOID_FANG, "VO_SEEP"),
                               (VOID_CLOUD_LOOK, "SV_MURK"), (VOID_PUDDLE_LOOK, "VO_POOL_ALT"),
                               (WREATHED, "VO_PROTECTION_ALT_2"), (RELIQUARY_POUR, "SV_MURK"),
                               (VOIDSPAWN_RISE, "VO_BLAST"), (VOIDSPAWN_SINK, "VO_BLAST")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        self.assertEqual(_visual("VO_BLAST"), 7547)
        self.assertEqual(_visual("SV_MURK"), 94120)
        lob = self.spells[VOID_SPIT_LOB]
        self.assertEqual(int(_effect(lob)["implicit_target_a"]), TARGET_DEST_DEST)
        self.assertEqual(_raw(lob, "Targets"), TARGET_FLAG_DEST_LOCATION)
        self.assertAlmostEqual(float(lob["raw_overrides"]["Speed"]), _number(self.akumai_header, "kGlobSpeed"))
        wreath = self.spells[WREATHED]
        self.assertTrue(_raw(wreath, "AttributesEx") & ATTR1_AURA_STAYS_AFTER_COMBAT)
        self.assertEqual(int(wreath["duration_ms"]), -1)
        for spell_id in (VOID_CLOUD_LOOK, VOID_PUDDLE_LOOK, WREATHED, RELIQUARY_POUR):
            self.assertEqual(int(_effect(self.spells[spell_id])["type"]), EFFECT_APPLY_AURA, spell_id)
        # R-1-LOOT N1: SV_MURK 94120 is Old Serra'kis's murk (Into the Murk), not a Kelris one.
        cloud_notes = self.spells[VOID_CLOUD_LOOK].get("notes") or ""
        self.assertIn("Old Serra'kis's murk", cloud_notes)
        self.assertNotIn("Kelris murk", cloud_notes)

    def test_the_void_kit_matches_the_header(self):
        # VoidKit() names every kit field with the Void spells (the bars, hits, looks, the stack, Shadow).
        kit = re.search(r"constexpr Akumai::KitSpells VoidKit\(\)(.*?)\n    }", self.header, re.S).group(1)
        for field, name in (("blastBar", "SPELL_VOID_BLAST"), ("blastHit", "SPELL_VOID_BLAST_HIT"),
                            ("blastLook", "SPELL_VOID_BLAST_LOOK"), ("biteLook", "SPELL_VOID_FANG"),
                            ("cloudBar", "SPELL_VOID_CLOUD"), ("cloudLook", "SPELL_VOID_CLOUD_LOOK"),
                            ("spitLob", "SPELL_VOID_SPIT_LOB"), ("spitHit", "SPELL_VOID_SPIT_HIT"),
                            ("puddleHit", "SPELL_VOID_PUDDLE_HIT"), ("puddleLook", "SPELL_VOID_PUDDLE_LOOK")):
            self.assertRegex(kit, rf"\.{field} = {name};", field)
        self.assertRegex(kit, r"\.stack = Akumai::StackKind::Seep;")
        self.assertRegex(kit, r"\.school = 5;")
        self.assertRegex(kit, r"\.puddlesStay = true;")

    def test_the_file_ends_with_one_newline(self):
        self.assertTrue(self.dt.endswith("\n") and not self.dt.endswith("\n\n"))

    def test_creatures(self):
        self.assertEqual([e for e in self.edits if int(e["entry"]) in (VOID_GLOBULE, VOIDSPAWN, VOID_STALKER)], [])
        for entry, script, health_name, display in (
                (VOID_GLOBULE, "npc_void_globule_rework", "kVoidGlobuleHealth", "DISPLAY_VOID_GLOBULE"),
                (VOIDSPAWN, "npc_voidspawn_rework", "kVoidspawnHealth", "DISPLAY_VOIDSPAWN")):
            row = self.creatures[entry]
            self.assertEqual(row["ScriptName"], script)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.source)
            self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (60, 60))
            self.assertEqual(int(row["unit_class"]), 1)
            self.assertEqual(int(row["unit_flags"]) & UNIT_FLAGS_HELPER, 0)
            self.assertTrue(int(row["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(row.get("AIName") or "", "")
            want = int(_number(self.header, health_name))
            health = math.ceil(WARRIOR_60_BASE * float(row["HealthModifier"]))
            self.assertGreaterEqual(health, want, entry)
            self.assertLessEqual(health, want + 5, entry)
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), _visual(display))
        self.assertLess(float(self.creatures[VOID_GLOBULE]["speed_run"]), 1.0)
        self.assertAlmostEqual(float(self.models[VOID_GLOBULE]["DisplayScale"]), 0.25)
        stalker = self.creatures[VOID_STALKER]
        self.assertEqual(int(stalker["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(stalker["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(stalker.get("ScriptName") or "", "")
        self.assertEqual(int(self.models[VOID_STALKER]["CreatureDisplayID"]), _visual("DISPLAY_INVISIBLE_STALKER"))
        # the Void Globule is D8's def's globuleEntry (SeepDef), the Voidspawn the package's summon
        self.assertRegex(self.header, r"d\.globuleEntry = NPC_VOID_GLOBULE;")
        self.assertIn("fight.Summon(NPC_VOIDSPAWN,", self.source)


class TheVoidRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.texts = _dt_module()["RELIQUARY_TEXTS"]
        cls.header = _text(HEADER)
        cls.rev = _text(SQL_REV)

    def test_the_ids_are_the_headers(self):
        self.assertEqual(sorted(self.texts), [int(_number(self.header, "kReliquaryTextOpen")),
                                              int(_number(self.header, "kReliquaryTextArmed"))])
        reliquary = _text(RELIQUARY_SOURCE)
        self.assertIn("TheVoid::kReliquaryTextArmed : TheVoid::kReliquaryTextOpen", reliquary)

    def test_the_rev_is_the_texts(self):
        statements = _statements(self.rev)
        self.assertEqual(statements[0], "DELETE FROM `npc_text` WHERE `ID` IN (900125, 900126)")
        insert = [s for s in statements if s.startswith("INSERT")]
        self.assertEqual(len(insert), 1)
        self.assertEqual(len(statements), 2)
        columns = [c.strip().strip("`") for c in re.search(r"\((.*?)\) VALUES", insert[0]).group(1).split(",")]
        self.assertEqual(tuple(columns), NPC_TEXT_COLUMNS)
        body = insert[0].split(" VALUES ", 1)[1]
        rows = re.findall(r"\((9001\d\d, .*?)\)(?:,|$)", body)
        self.assertEqual(len(rows), 2)
        for row in rows:
            fields = _sql_strings(row)
            self.assertEqual(len(fields), len(NPC_TEXT_COLUMNS), row)
            text_id = int(fields[0])
            self.assertEqual(fields[1], self.texts[text_id])
            self.assertEqual(fields[2], self.texts[text_id])
            self.assertEqual(fields[3:], ["0", "0", "1"])

    def test_the_texts_are_number_free(self):
        for text in self.texts.values():
            self.assertFalse(re.search(r"[0-9$]", text), text)
            self.assertNotIn("cancel", text.lower())
        for name in ("kOptionArm", "kOptionUndo", "kConfirmArm", "kConfirmUndo", "kArmedLine", "kUndoneLine"):
            found = re.search(rf"{name}\[\] = (\"[^;]*);", self.header, re.S)
            self.assertTrue(found, name)
            self.assertFalse(re.search(r"[0-9$]", found.group(1)), name)

    def test_the_rev_lines(self):
        for line in self.rev.splitlines():
            self.assertLessEqual(len(line), 120)
            self.assertEqual(line, line.rstrip())
        self.assertTrue(self.rev.endswith("\n") and not self.rev.endswith("\n\n"))


if __name__ == "__main__":
    unittest.main()
