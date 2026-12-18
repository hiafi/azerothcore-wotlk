"""
Maraudon build D2, Razorlash: source/npcs/maraudon/razorlash.py against the C++ (modules/mod-dungeon-bosses
src/Maraudon/RazorlashLogic.h, boss_razorlash_rework.cpp) and the D2 rev (rev_razorlash_maraudon.sql):

  - the file binds 12258 once through boss_binding, and every id it names in the spell or creature range sits in its
    slice (222370-222439, 302038-302045); _common.py names its script (the S0 stub test, kept);
  - every spell sits in the slice under the header's name and offset; the Tune numbers the spells carry match the
    header (the Lash beam, Lacerated's hundredths, stacks and ticks, the Reap bar, Cleave);
  - the units: the Hedgeroot's script (registered in the C++), its health against s3.6, the helpers not selectable;
  - the tags match G1's (BM MechanicDrill.h kMaraTagRz*, when the BM source is beside the core);
  - the rev's creature_text equals creature_text_sql's rendering of TEXTS; it drops the stock SmartAI row, the
    template spells and the addon aura.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_razorlash.py
"""

from __future__ import annotations

import ast
import math
import os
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
from lib.test_mara_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "razorlash.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
LOGIC = MODULE_DIR / "RazorlashLogic.h"
BOSS = MODULE_DIR / "boss_razorlash_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_razorlash_maraudon.sql"
BM_SRC = Path(os.environ.get("BM_SRC", "/home/plex/wow_server/worktrees/boss-mechanics-maraudon/src"))
DRILLS = (BM_SRC / "MechanicDrill.h", REPO_ROOT / "modules" / "mod-boss-mechanics" / "src" / "MechanicDrill.h")

ENTRY = 12258
FIRST = 222370
SPELLS = (222370, 222439)
CREATURES = (302038, 302045)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
HEDGEROOT, BODY, STALKER = 302038, 302039, 302040
BASE_HP_WARRIOR_46 = 1919
HELPER_FLAGS = 0x2 | 0x02000000                         # UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE
ATTR1_IS_CHANNELED = 0x4
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
G1_TAGS = {"TAG_LASH": "kMaraTagRzLash", "TAG_HEDGE": "kMaraTagRzHedge", "TAG_REAP": "kMaraTagRzReap",
           "TAG_ROOT_STANDING": "kMaraTagRzRoot", "TAG_BRISTLE": "kMaraTagRzBristle"}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "razorlash.py"):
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


def _constants() -> dict[str, object]:
    """The file's plain module constants (NAME = literal), read without running it (it only runs in the loader)."""
    out: dict[str, object] = {}
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name):
            try:
                out[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                pass
    return out


def _texts():
    """TEXTS and TEXT_COMMENT of the declaration file, rebuilt through _common's helpers."""
    common = load_common()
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


class MaraRazorlashStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("RAZORLASH = 12258", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(RAZORLASH,", self.text)), 1)
        self.assertIn("boss_binding(RAZORLASH", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


class MaraRazorlashDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in reg.spells if SPELLS[0] <= int(s["id"]) <= SPELLS[1]}
        cls.all_ids = {int(s["id"]) for s in reg.spells}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}
        cls.k = _constants()

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        cpp = {k: FIRST + v for k, v in _cpp_enum("RazorlashSpells", "kSpellSlice.first").items()}
        self.assertEqual(len(cpp), 10)
        self.assertEqual(set(self.spells), set(cpp.values()))
        self.assertEqual(self.all_ids, set(self.spells), "a spell outside the slice")
        used = re.search(r"kSpellsUsed = (\d+);", _logic())
        self.assertEqual(int(used.group(1)), len(cpp))
        self.assertEqual(self.k["SPELLS_USED"], len(cpp))
        for name, spell_id in cpp.items():
            with self.subTest(name=name):
                self.assertEqual(self.k[name], spell_id)

    def test_the_lash(self):
        lash, beam = self.spells[222370], self.spells[222371]
        self.assertIn((222370, "spell_boss_mechanics_resolve"), self.scripts)
        self.assertTrue(beam.raw_overrides["AttributesEx"] & ATTR1_IS_CHANNELED)
        self.assertEqual(beam.raw_overrides["SpellVisualID_1"], 94006)
        self.assertNotIn(9256, (lash.raw_overrides.get("SpellVisualID_1"), beam.raw_overrides["SpellVisualID_1"]))
        self.assertEqual(beam.duration_ms, int(_tune("kLashWarnMs")[0]) + 500)
        self.assertEqual(self.k["LASH_WARN_MS"], int(_tune("kLashWarnMs")[0]))

    def test_lacerated(self):
        s = self.spells[222372]
        effect = s.effects[0]
        self.assertEqual(int(effect.apply_aura), int(AuraType.PERIODIC_DAMAGE))
        normal, heroic = (int(v) for v in _tune("kLaceratedHundredths"))
        self.assertEqual(effect.base_points + (1 if effect.die_sides >= 1 else 0), normal)
        self.assertEqual(s.raw_overrides["EffectMiscValueB_1"], heroic)
        self.assertEqual(effect.amplitude, int(_tune("kLaceratedTickMs")[0]))
        self.assertEqual(s.duration_ms, int(_tune("kLaceratedMs")[0]))
        self.assertEqual(s.raw_overrides["CumulativeAura"], int(_tune("kLaceratedStacks")[0]))
        self.assertEqual(s.dispel, 0)
        self.assertNotEqual(int(s.school), 0, "a per-stack tick is not Physical (rule 2)")
        self.assertTrue(s.raw_overrides["AttributesEx3"] & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertIn((222372, "spell_dungeon_refflat_periodic"), self.scripts)
        self.assertEqual(s.raw_overrides["AuraDescription_Lang_enUS"], "Bleeding from razor thorns.")

    def test_bristle_reap_roots_cleave(self):
        bristle = self.spells[222373]
        self.assertEqual(int(bristle.effects[0].type), int(EffectType.SCHOOL_DAMAGE))
        self.assertTrue(bristle.raw_overrides["AttributesEx3"] & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertEqual(self.spells[222374].raw_overrides["SpellVisualID_1"], 6159)
        bar = self.spells[222375]
        self.assertEqual(bar.cast_time_ms, int(_tune("kReapCastMs")[0]))
        self.assertGreaterEqual(bar.cast_time_ms, 1500)
        self.assertEqual(bar.raw_overrides["InterruptFlags"], 0)            # not kickable
        self.assertIn((222376, "spell_boss_mechanics_resolve"), self.scripts)
        self.assertEqual(self.spells[222377].raw_overrides["SpellVisualID_1"], 94172)
        self.assertEqual(self.spells[222378].raw_overrides["SpellVisualID_1"], 13603)
        self.assertEqual(self.spells[222378].duration_ms, -1)
        cleave = self.spells[222379]
        self.assertEqual(int(cleave.effects[0].type), int(EffectType.WEAPON_PERCENT_DAMAGE))
        self.assertEqual(cleave.effects[0].weapon_potency, _tune("kCleaveWeaponPct")[0])
        self.assertEqual(cleave.effects[0].chain_targets, 3)

    def test_aura_texts_are_number_free(self):
        for spell_id, s in self.spells.items():
            with self.subTest(spell=spell_id):
                text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
                self.assertIsNone(re.search(r"[0-9$]", text))

    def test_the_units(self):
        boss = self.edits[ENTRY]
        self.assertEqual((boss["ScriptName"], boss["AIName"]), ("boss_razorlash_rework", ""))
        self.assertNotIn("DamageModifier", boss)
        self.assertNotIn("faction", boss)
        root = self.rows[HEDGEROOT]
        self.assertEqual(root["ScriptName"], "npc_razorlash_hedgeroot")
        self.assertEqual(int(root["faction"]), 16)
        self.assertEqual(int(root["lootid"]), 0)
        self.assertEqual(int(root["unit_flags"]) & HELPER_FLAGS, 0)          # a target
        health = math.ceil(BASE_HP_WARRIOR_46 * float(root["HealthModifier"]))
        normal = int(_tune("kRootHealth")[0])
        self.assertGreaterEqual(health, normal)
        self.assertLessEqual(health, normal + 5)
        self.assertEqual(self.models[HEDGEROOT]["CreatureDisplayID"], 12348)
        for entry, display in ((BODY, 28634), (STALKER, 11686)):
            with self.subTest(entry=entry):
                row = self.rows[entry]
                self.assertEqual(int(row["unit_flags"]) & HELPER_FLAGS, HELPER_FLAGS)
                self.assertEqual(row["ScriptName"], "")
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)
        self.assertRegex(_logic(), rf"NPC_HEDGEROOT\s*= kCreatureSlice.first \+ 0,")
        cpp = BOSS.read_text(encoding="utf-8")
        registered = set(re.findall(r"^\s*RegisterDungeonReworkCreatureAI\((\w+),", cpp, re.M))
        self.assertEqual(registered, {"boss_razorlash_rework", "npc_razorlash_hedgeroot"})

    def test_tags_match_g1(self):
        drill = next((p for p in DRILLS if p.exists() and "kMaraTagRzLash" in p.read_text(encoding="utf-8")), None)
        if drill is None:
            self.skipTest("G1's Maraudon drill tags are not in a BM source beside the core")
        text = drill.read_text(encoding="utf-8")
        cpp = _cpp_enum("RazorlashTags", "kTagBlock.first")
        for ours, theirs in G1_TAGS.items():
            with self.subTest(tag=ours):
                found = re.findall(rf"\b{theirs} = (\d+);", text)
                self.assertEqual(len(found), 1, theirs)
                self.assertEqual(1220 + cpp[ours], int(found[0]))

    def test_the_rev(self):
        common, lines, comment = _texts()
        self.assertEqual(len(lines), 2)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(_flat(common.creature_text_sql(ENTRY, lines, comment)), _flat(rev))
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12258 AND `id` = 0;",
                      rev)
        self.assertIn("DELETE FROM `creature_template_spell` WHERE `CreatureID` = 12258 AND `Index` IN (0, 1, 2);", rev)
        self.assertIn("UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 12258;", rev)
        cpp = BOSS.read_text(encoding="utf-8")
        for group in ("EMOTE_REAP = 0", "EMOTE_GROWTH = 1"):
            self.assertIn(group, cpp)
        for line in lines:
            self.assertEqual(line["type"], 41)


if __name__ == "__main__":
    unittest.main()
