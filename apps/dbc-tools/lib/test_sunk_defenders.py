"""
Sunken Temple build D8, the six statue Defenders: the S0 stub of source/npcs/sunken_temple/defenders.py (WP-S0
pre-wired; its WP extends it with its own spells, creatures and texts). Text checks only (fast; lib/test_sunk_npcs.py
loads the package and checks the rows): the file binds 5713, 5716, 5712, 5714, 5715, 5717 once each through
boss_binding, every id it names in the reservation's spell, creature or GameObject range sits in its slice (spells
224310-224369, creatures 302210-302219, GOs none), and _common.py names every entry it binds. D8's own checks: the
file's ids and Tune numbers equal DefendersLogic.h's, the add script is bound on the four combat adds and registered by
the C++, and the D8 rev drops exactly the Defenders' stock SmartAI rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_defenders.py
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
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "defenders.py"
REPO = TOOL_ROOT.parents[1]
HEADER = REPO / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple" / "DefendersLogic.h"
ENGINE = REPO / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple" / "defenders_sunken_temple.cpp"
REV = REPO / "data" / "sql" / "updates" / "pending_db_world" / "rev_defenders_sunken_temple.sql"
# The stock SmartAI rows of each Defender (SELECT 2026-12-19): entry -> the last row id.
STOCK_SAI_LAST = {5712: 2, 5713: 1, 5714: 2, 5715: 7, 5716: 2, 5717: 4}
ENTRIES = {"GASHER": 5713, "ZULLOR": 5716, "ZOLO": 5712, "LORO": 5714, "HUKKU": 5715, "MIJAN": 5717}
SPELLS = (224310, 224369)
CREATURES = (302210, 302219)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)


class SunkDefendersStubTest(unittest.TestCase):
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


def _module_constants(text: str, prefix: str) -> dict[str, int]:
    return {m.group(1): int(m.group(2)) for m in re.finditer(rf"^({prefix}\w+) = (\d+)", text, re.M)}


def _header_offsets(header: str, prefix: str, base: str) -> dict[str, int]:
    return {m.group(1): int(m.group(2))
            for m in re.finditer(rf"\b({prefix}\w+)\s+= {base} \+ (\d+)", header)}


class SunkDefendersTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.engine = ENGINE.read_text(encoding="utf-8")
        cls.rev = REV.read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        mine = _module_constants(self.text, "SPELL_")
        theirs = {k: SPELLS[0] + v for k, v in _header_offsets(self.header, "SPELL_", r"kSpellSlice\.first").items()}
        self.assertEqual(mine, theirs)
        self.assertEqual(len(mine), int(re.search(r"^SPELLS_USED = (\d+)", self.text, re.M).group(1)))
        self.assertIn(f"kSpellsUsed = {len(mine)};", self.header)
        for name, value in mine.items():
            with self.subTest(spell=name):
                self.assertRegex(self.text, rf"_{value} = ", "every id is declared")

    def test_creature_ids_match_the_header(self):
        mine = _module_constants(self.text, "NPC_")
        theirs = {k: CREATURES[0] + v
                  for k, v in _header_offsets(self.header, "NPC_", r"kCreatureSlice\.first").items()}
        self.assertEqual(mine, theirs)
        self.assertIn(f"kCreaturesUsed = {len(mine)};", self.header)
        for name, value in mine.items():
            with self.subTest(creature=name):
                self.assertRegex(self.text, rf"creature_template\({name}, ")
                self.assertRegex(self.text, rf"creature_model\({name}, display_id=")

    def test_the_add_script(self):
        script = re.search(r'kAddScriptName\[\] = "(\w+)"', self.header).group(1)
        self.assertIn(f"ADD_SCRIPT = '{script}'", self.text)
        self.assertIn(f"RegisterDungeonReworkCreatureAI({script}, SunkenTempleRework::kInstanceScriptName)",
                      self.engine)
        for name in ("NPC_VOIDWALKER", "NPC_SUCCUBUS", "NPC_IMP", "NPC_SKELETON"):
            with self.subTest(add=name):
                self.assertRegex(self.text, rf"creature_template\({name}, [^\n]*_add\({name}, ")
        for name in ("NPC_HEALING_WARD", "NPC_SKELETON_TOTEM"):
            with self.subTest(kill_target=name):
                self.assertRegex(self.text, rf"_object\({name}\)")

    def test_tune_matches_the_header(self):
        pairs = {
            "BOLT_CAST_MS": "kBoltCastMs", "WAVE_CAST_MS": "kWaveCastMs", "RENEW_TICK_MS": "kRenewTickMs",
            "RENEW_MS": "kRenewMs", "SEDUCTION_CAST_MS": "kSeductionCastMs", "SEDUCTION_MS": "kSeductionMs",
            "FIREBOLT_CAST_MS": "kFireboltCastMs", "SLAM_STUN_MS": "kSlamStunMs",
        }
        for mine, theirs in pairs.items():
            with self.subTest(constant=mine):
                value = int(re.search(rf"^{mine} = (\d+)", self.text, re.M).group(1))
                self.assertIn(f"{theirs} = {value};", self.header)
        hundredths = {
            "STRIKE_HUNDREDTHS": "kStrikePct", "SLAM_HUNDREDTHS": "kSlamPct", "BOLT_HUNDREDTHS": "kBoltPct",
            "LASH_HUNDREDTHS": "kLashPct", "FIREBOLT_HUNDREDTHS": "kFireboltPct",
        }
        for mine, theirs in hundredths.items():
            with self.subTest(constant=mine):
                n, h = (int(v) for v in re.search(rf"^{mine} = \((\d+), (\d+)\)", self.text, re.M).groups())
                self.assertIn(f"{theirs}{{ {n // 100}.f, {h // 100}.f }}", self.header)
                self.assertGreaterEqual(h, n)

    def test_the_rev_drops_the_stock_rows(self):
        statements = [s.strip() for s in re.sub(r"--[^\n]*", "", self.rev).split(";") if s.strip()]
        self.assertEqual(len(statements), len(STOCK_SAI_LAST))
        for entry, last in STOCK_SAI_LAST.items():
            with self.subTest(entry=entry):
                self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = {entry} AND "
                              f"`id` BETWEEN 0 AND {last}", statements)
        self.assertNotIn("creature_template`", self.rev, "the bindings are dbc-tools rows")
        self.assertNotRegex(self.rev, r"(INSERT INTO|DELETE FROM) `creature` ", "rule 95: no spawn rows here")



# F-1e's looks for the eight spells that had none (F1E-VISUALS-READY), and the missiles' flight speed (stock Shadow
# Bolt 686 is 20, Firebolt 3110 is 16).
LOOKS = {
    224312: "AT_FRAILTY_BAR", 224318: "AT_SHIELD_WALL", 224322: "AT_SHADOW_BOLT_BAR", 224323: "AT_SHADOW_BOLT",
    224324: "AT_HEALING_WAVE_BAR", 224325: "AT_HEALING_WAVE", 224326: "AT_RENEW", 224328: "AT_LASH",
    224329: "AT_SEDUCTION", 224330: "AT_FIREBOLT",
}
SPEEDS = {224323: 20.0, 224330: 16.0}


def _visual(name: str) -> int:
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d8", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _load_spells() -> dict:
    """The package with only this WP's file beside the shared modules."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "defenders.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        t = id_blocks
        reg = registry.load_class_package(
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
    return {int(e["id"]): e for e in reg.spells if SPELLS[0] <= int(e["id"]) <= SPELLS[1]}


class SunkDefendersLooksTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.spells = _load_spells()

    def test_every_spell_has_its_look(self):
        for spell_id, name in LOOKS.items():
            with self.subTest(spell=spell_id, look=name):
                raw = self.spells[spell_id].get("raw_overrides") or {}
                self.assertEqual(int(raw.get("SpellVisualID_1", 0) or 0), _visual(name))

    def test_missiles_fly(self):
        for spell_id, speed in SPEEDS.items():
            with self.subTest(spell=spell_id):
                raw = self.spells[spell_id].get("raw_overrides") or {}
                self.assertEqual(float(raw.get("Speed", 0) or 0), speed)

    def test_no_stale_no_look_notes(self):
        text = FILE.read_text(encoding="utf-8")
        self.assertNotIn("No look (no V pick)", text)
        self.assertNotIn("No cast look (no V pick)", text)


if __name__ == "__main__":
    unittest.main()
