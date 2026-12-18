"""
Maraudon build D7, Landslide: source/npcs/maraudon/landslide.py against the C++ (modules/mod-dungeon-bosses
src/Maraudon/LandslideLogic.h, boss_landslide_rework.cpp) and the D7 rev (rev_landslide_maraudon.sql):

  - the file binds 12203 once through boss_binding, and every id it names in the spell or creature range sits in its
    slice (222690-222759, 302076-302083); _common.py names its script (the S0 stub test, kept);
  - every spell sits in the slice under the header's name and offset; the Tune numbers the spells carry match the
    header (the bars, the knockdown, the ride, Compacted, Knock Away's throw);
  - the units: the Shardling's and the boulder's scripts (registered in the C++), the Shardling's health against
    s3.6 and its look (CDI 12310), the helpers not selectable;
  - the VISUALS-REPORT picks against V's _visuals.py LS block when it is on disk;
  - the tags match G1's (BM MechanicDrill.h kMaraTagLs*, when the BM source is beside the core);
  - the rev's creature_text equals creature_text_sql's rendering of TEXTS; it drops the four stock SmartAI rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_landslide.py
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

FILE = PACKAGE / "landslide.py"
VISUALS = PACKAGE / "_visuals.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
LOGIC = MODULE_DIR / "LandslideLogic.h"
BOSS = MODULE_DIR / "boss_landslide_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_landslide_maraudon.sql"
BM_SRC = Path(os.environ.get("BM_SRC", "/home/plex/wow_server/worktrees/boss-mechanics-maraudon/src"))
DRILLS = (BM_SRC / "MechanicDrill.h", REPO_ROOT / "modules" / "mod-boss-mechanics" / "src" / "MechanicDrill.h")

ENTRY = 12203
FIRST = 222690
SPELLS = (222690, 222759)
CREATURES = (302076, 302083)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
SHARDLING, BOULDER, DUST = 302076, 302077, 302078
BASE_HP_WARRIOR_45 = 1848
HELPER_FLAGS = 0x2 | 0x02000000                         # UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE
G1_TAGS = {"TAG_LANE": "kMaraTagLsLane", "TAG_CROSS": "kMaraTagLsCross", "TAG_SHARD": "kMaraTagLsShard",
           "TAG_TRAMPLE": "kMaraTagLsTrample", "TAG_TRAMPLE_IN": "kMaraTagLsTrampleIn",
           "TAG_TREMOR": "kMaraTagLsTremor"}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "landslide.py"):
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


def _constants(path: Path = FILE) -> dict[str, object]:
    """A file's plain module constants (NAME = literal), read without running it (it only runs in the loader)."""
    out: dict[str, object] = {}
    for node in ast.parse(path.read_text(encoding="utf-8")).body:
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


class MaraLandslideStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("LANDSLIDE = 12203", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(LANDSLIDE,", self.text)), 1)
        self.assertIn("boss_binding(LANDSLIDE", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)


class MaraLandslideDeclarationTest(unittest.TestCase):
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
        cpp = {k: FIRST + v for k, v in _cpp_enum("LandslideSpells", "kSpellSlice.first").items()}
        self.assertEqual(len(cpp), 15)
        self.assertEqual(set(self.spells), set(cpp.values()))
        self.assertEqual(self.all_ids, set(self.spells), "a spell outside the slice")
        used = re.search(r"kSpellsUsed = (\d+);", _logic())
        self.assertEqual(int(used.group(1)), len(cpp))
        self.assertEqual(self.k["SPELLS_USED"], len(cpp))
        for name, spell_id in cpp.items():
            with self.subTest(name=name):
                self.assertEqual(self.k[name], spell_id)
        creatures = {k: CREATURES[0] + v for k, v in _cpp_enum("LandslideCreatures", "kCreatureSlice.first").items()}
        for name, entry in creatures.items():
            with self.subTest(name=name):
                self.assertEqual(self.k[name], entry)

    def test_avalanche(self):
        bar = self.spells[222690]
        self.assertEqual(bar.cast_time_ms, int(_tune("kAvalancheCastMs")[0]))
        self.assertEqual(self.k["AVALANCHE_CAST_MS"], bar.cast_time_ms)
        self.assertGreaterEqual(bar.cast_time_ms, 1500)
        self.assertEqual(bar.raw_overrides["InterruptFlags"], 0)
        self.assertEqual(bar.raw_overrides["SpellVisualID_1"], 94177)
        self.assertIn((222691, "spell_boss_mechanics_resolve"), self.scripts)
        self.assertIn((222697, "spell_boss_mechanics_resolve"), self.scripts)
        knock = self.spells[222692]
        self.assertEqual(int(knock.effects[0].apply_aura), int(AuraType.MOD_STUN))
        self.assertEqual(knock.duration_ms, int(_tune("kKnockdownMs")[0]))
        self.assertEqual(knock.mechanic, 12)
        self.assertEqual(self.spells[222693].raw_overrides["AttributesEx3"] & 0x20000000, 0x20000000)
        self.assertEqual(self.spells[222701].raw_overrides["SpellVisualID_1"], 94179)
        self.assertEqual(self.spells[222701].duration_ms, -1)
        self.assertEqual(self.spells[222702].raw_overrides["SpellVisualID_1"], 94178)
        self.assertNotEqual(self.spells[222702].raw_overrides["SpellVisualID_1"], 8455)      # VISUALS-REPORT: WRONG
        self.assertEqual(self.spells[222703].raw_overrides["SpellVisualID_1"], 10475)
        self.assertEqual(self.spells[222703].range_yards, 100.0)
        self.assertEqual(self.spells[222704].raw_overrides["SpellVisualID_1"], 12200)

    def test_debris(self):
        ride = self.spells[222694]
        self.assertEqual(int(ride.effects[0].apply_aura), int(AuraType.MOD_STUN))
        self.assertEqual(ride.duration_ms, int(_tune("kRollBackMs")[0]))
        self.assertEqual(ride.raw_overrides["SpellVisualID_1"], 12187)
        compacted = self.spells[222695]
        self.assertEqual(int(compacted.effects[0].apply_aura), int(AuraType.MOD_SCALE))
        self.assertEqual(compacted.effects[0].base_points, int(_tune("kCompactedScalePct")[0]))
        self.assertEqual(compacted.raw_overrides["CumulativeAura"], int(_tune("kCompactedCeiling")[0]))
        strike = self.spells[222700]
        self.assertEqual(int(strike.effects[0].type), int(EffectType.SCHOOL_DAMAGE))
        self.assertEqual(strike.raw_overrides["SpellVisualID_1"], 39)
        self.assertEqual(strike.range_yards, 5.0)

    def test_trample_and_knock_away(self):
        bar = self.spells[222696]
        self.assertEqual(bar.cast_time_ms, int(_tune("kTrampleCastMs")[0]))
        self.assertEqual(bar.raw_overrides["InterruptFlags"], 0)
        look = self.spells[222698].raw_overrides["SpellVisualID_1"]
        self.assertEqual(look, 867)
        self.assertNotEqual(look, 672)                                  # VISUALS-REPORT: only a shout ring
        knock = self.spells[222699]
        types = [int(e.type) for e in knock.effects]
        self.assertEqual(types, [int(EffectType.SCHOOL_DAMAGE), int(EffectType.KNOCK_BACK)])
        throw = knock.effects[1]
        self.assertEqual(throw.misc_value, int(_tune("kKnockMiscValue")[0]))
        self.assertEqual(throw.base_points + throw.die_sides, int(_tune("kKnockBasePoints")[0]))
        self.assertEqual(knock.raw_overrides["SpellVisualID_1"], 2069)
        self.assertNotIn((222699, "spell_gen_knock_away"), self.scripts)  # no threat effect (s3.5)
        across, up = throw.misc_value / 10, (throw.base_points + throw.die_sides) / 10
        self.assertAlmostEqual(across * 2 * up / 19.29, 25, delta=1)

    def test_aura_texts_are_number_free(self):
        for spell_id, s in self.spells.items():
            with self.subTest(spell=spell_id):
                text = s.raw_overrides.get("AuraDescription_Lang_enUS", "")
                self.assertIsNone(re.search(r"[0-9$]", text))

    def test_every_spell_has_a_range(self):
        for spell_id, s in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertIsNotNone(s.range_yards)        # the null-range gotcha: a triggered cast fails silently

    def test_the_units(self):
        boss = self.edits[ENTRY]
        self.assertEqual((boss["ScriptName"], boss["AIName"]), ("boss_landslide_rework", ""))
        self.assertNotIn("DamageModifier", boss)
        self.assertNotIn("faction", boss)
        shard = self.rows[SHARDLING]
        self.assertEqual(shard["ScriptName"], "npc_theradrim_shardling")
        self.assertEqual(int(shard["faction"]), 91)
        self.assertEqual(int(shard["lootid"]), 0)
        self.assertEqual(int(shard["unit_flags"]) & HELPER_FLAGS, 0)          # a target
        health = math.ceil(BASE_HP_WARRIOR_45 * float(shard["HealthModifier"]))
        normal = int(_tune("kShardHealth")[0])
        self.assertGreaterEqual(health, normal)
        self.assertLessEqual(health, normal + 5)
        self.assertEqual(self.models[SHARDLING]["CreatureDisplayID"], 12310)
        self.assertNotEqual(self.models[SHARDLING]["CreatureDisplayID"], 12293)   # his own look, not the Shardling's
        for entry, script in ((BOULDER, "npc_avalanche_boulder"), (DUST, "")):
            with self.subTest(entry=entry):
                row = self.rows[entry]
                self.assertEqual(int(row["unit_flags"]) & HELPER_FLAGS, HELPER_FLAGS)
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(self.models[entry]["CreatureDisplayID"], 11686)
        cpp = BOSS.read_text(encoding="utf-8")
        registered = set(re.findall(r"^\s*RegisterDungeonReworkCreatureAI\((\w+),", cpp, re.M))
        self.assertEqual(registered, {"boss_landslide_rework", "npc_theradrim_shardling", "npc_avalanche_boulder"})

    def test_visuals_match_v(self):
        if not VISUALS.exists() or "LS_SHARD_CDI" not in VISUALS.read_text(encoding="utf-8"):
            self.skipTest("V's _visuals.py LS block is not on disk")
        # The VISUALS-REPORT picks this file was built on (it now imports them from ._visuals).
        ours = {"LS_SHARD_CDI": 12310, "LS_STALKER_CDI": 11686, "LS_BOULDER": 94179, "LS_ROCK": 10475,
                "LS_AVALANCHE": 94177, "LS_LANE": 94178, "LS_BREAK": 12200, "LS_TRAMPLE": 867, "LS_KNOCK": 2069,
                "LS_ROLL_BACK": 12187, "LS_STRIKE": 39}
        text = VISUALS.read_text(encoding="utf-8")
        theirs = {"SV_AVALANCHE": 94177, "SV_LANE_DUST": 94178, "SV_BOULDER_BODY": 94179,
                  "DISPLAY_INVISIBLE_STALKER": 11686}
        for name, value in re.findall(r"^(SV_\w+|DISPLAY_INVISIBLE_STALKER) = (\d+)", text, re.M):
            theirs[name] = int(value)
        for name, value in re.findall(r"^(LS_\w+) = (\w+)", text, re.M):
            theirs[name] = int(value) if value.isdigit() else theirs.get(value)
        imported = re.search(r"^from \._visuals import \(([^)]*)\)", FILE.read_text(encoding="utf-8"), re.M)
        self.assertIsNotNone(imported)
        for name in ours:
            with self.subTest(name=name):
                self.assertEqual(ours[name], theirs[name])
                self.assertIn(name, imported.group(1).replace(",", " ").split())

    def test_tags_match_g1(self):
        drill = next((p for p in DRILLS if p.exists() and "kMaraTagLsLane" in p.read_text(encoding="utf-8")), None)
        if drill is None:
            self.skipTest("G1's Maraudon drill tags are not in a BM source beside the core")
        text = drill.read_text(encoding="utf-8")
        cpp = _cpp_enum("LandslideTags", "kTagBlock.first")
        for ours, theirs in G1_TAGS.items():
            with self.subTest(tag=ours):
                found = re.findall(rf"\b{theirs} = (\d+);", text)
                self.assertEqual(len(found), 1, theirs)
                self.assertEqual(1320 + cpp[ours], int(found[0]))

    def test_the_rev(self):
        common, lines, comment = _texts()
        self.assertEqual(len(lines), 4)
        rev = REV.read_text(encoding="utf-8")
        self.assertIn(_flat(common.creature_text_sql(ENTRY, lines, comment)), _flat(rev))
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12203 AND `id` IN "
                      "(0, 1, 2, 3);", rev)
        cpp = BOSS.read_text(encoding="utf-8")
        for group in ("EMOTE_AVALANCHE = 0", "EMOTE_DEBRIS = 1", "EMOTE_TRAMPLE = 2", "EMOTE_EVERY_WALL = 3"):
            self.assertIn(group, cpp)
        for line in lines:
            self.assertEqual(line["type"], 41)
            self.assertTrue(line["text"].startswith("%s "))


if __name__ == "__main__":
    unittest.main()
