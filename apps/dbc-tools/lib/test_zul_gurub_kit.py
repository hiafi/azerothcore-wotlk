"""
Zul'Gurub build WP-S0, the data skeleton: source/npcs/zul_gurub/ against the Zul'Gurub skeleton's C++
(modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h and the boss files) and the S0 rev.

Checks:
  - the wave switch agrees on both sides (BIND_WAVE_2 in _common.py, kWave2Bound in ZulGurubRework.h);
  - each wave 1 priest is bound by a creature_template_columns() edit to a script name a src/ZulGurub/*.cpp registers
    (RegisterDungeonReworkCreatureAI), SmartAI off, and nothing else of the skeleton's (no flags_extra: INSTANCE_BIND
    stays, s7 #1 B; no HealthModifier: the raid frame sets health); a wave 2 boss is not edited while its wave is
    unbound and its script registers only behind kWave2Bound;
  - the Blood Offering 216330 is declared in the framework slice, school damage on the caster, bound to
    spell_zg_blood_offering (registered by ZulGurubKit.cpp);
  - _common.py's slices and creature ranges equal the header's, tile the `zul_gurub` reservation and sit inside it;
  - the Edge credit spell, the Godslayer title id and the altar gossip and text ids agree with the header, DT-RH's
    world/dungeons/zul_gurub.py, DT-T's world/zul_gurub/titles.py and the S0 rev.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_kit.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
HEADER = MODULE_DIR / "ZulGurubRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
PENDING_SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"

# entry: (script name, wave)
BOSSES = {
    14517: ("boss_jeklik_rework", 1),
    14507: ("boss_venoxis_rework", 1),
    14510: ("boss_marli_rework", 1),
    14509: ("boss_thekal_rework", 1),
    14515: ("boss_arlokk_rework", 1),
    11382: ("boss_mandokir_rework", 2),
    15114: ("boss_gahzranka_rework", 2),
    15082: ("boss_edge_of_madness_rework", 2),
    15083: ("boss_edge_of_madness_rework", 2),
    15084: ("boss_edge_of_madness_rework", 2),
    15085: ("boss_edge_of_madness_rework", 2),
    11380: ("boss_jindo_rework", 2),
    14834: ("boss_hakkar_rework", 2),
}

# _common.py's slice / range names -> the header's IdRange names.
SPELL_NAMES = {
    "jeklik": "kSpellsJeklik", "jeklik_hard_mode": "kSpellsJeklikHardMode", "venoxis": "kSpellsVenoxis",
    "venoxis_hard_mode": "kSpellsVenoxisHardMode", "marli": "kSpellsMarli", "marli_hard_mode": "kSpellsMarliHardMode",
    "thekal": "kSpellsThekal", "thekal_hard_mode": "kSpellsThekalHardMode", "arlokk": "kSpellsArlokk",
    "arlokk_hard_mode": "kSpellsArlokkHardMode", "mandokir": "kSpellsMandokir", "gahzranka": "kSpellsGahzranka",
    "edge": "kSpellsEdge", "jindo": "kSpellsJindo", "hakkar": "kSpellsHakkar",
    "hakkar_hard_mode": "kSpellsHakkarHardMode", "instance": "kSpellsFramework",
}
CREATURE_NAMES = {
    "jeklik": "kCreaturesJeklik", "venoxis": "kCreaturesVenoxis", "marli": "kCreaturesMarli",
    "thekal": "kCreaturesThekal", "arlokk": "kCreaturesArlokk", "mandokir": "kCreaturesMandokir",
    "gahzranka": "kCreaturesGahzranka", "edge": "kCreaturesEdge", "jindo": "kCreaturesJindo",
    "hakkar": "kCreaturesHakkar", "instance": "kCreaturesFramework",
}


def _common():
    sys.path.insert(0, str(TOOL_ROOT / "source" / "npcs"))
    import importlib

    return importlib.import_module("zul_gurub._common")


def _dt_switch() -> bool:
    text = (PACKAGE / "_common.py").read_text(encoding="utf-8")
    found = re.findall(r"^BIND_WAVE_2\s*=\s*(True|False)\s*$", text, re.M)
    assert len(found) == 1, found
    return found[0] == "True"


def _cpp_switch() -> bool:
    found = re.findall(r"inline constexpr bool kWave2Bound = (true|false);", HEADER.read_text())
    assert len(found) == 1, found
    return found[0] == "true"


def _header_range(name: str) -> tuple[int, int]:
    found = re.findall(rf"IdRange {name}\{{ (\d+), (\d+) \}}", HEADER.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0][0]), int(found[0][1])


def _header_int(name: str) -> int:
    found = re.findall(rf"std::uint32_t constexpr {name} = (\d+);", HEADER.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0])


def _load():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _registered(pattern: str) -> set[str]:
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        names.update(re.findall(pattern, path.read_text()))
    return names


def _gated_scripts() -> dict[str, str]:
    gated = {}
    for path in MODULE_DIR.glob("*.cpp"):
        for switch, name in re.findall(r"if \(([\w:]+)\)\s*RegisterDungeonReworkCreatureAI\((\w+),",
                                       path.read_text()):
            gated[name] = switch
    return gated


def _s0_rev() -> str:
    for path in sorted(PENDING_SQL.glob("rev_*.sql")):
        text = path.read_text(encoding="utf-8")
        if "Zul'Gurub build WP-S0, the skeleton" in text:
            return text
    raise AssertionError("no S0 rev in data/sql/updates/pending_db_world")


class ZulGurubSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.script_rows = {(int(r["spell_id"]), r["ScriptName"]) for r in cls.reg.spell_script_names}
        cls.scripts = _registered(r"RegisterDungeonReworkCreatureAI\((\w+),")
        cls.gated = _gated_scripts()
        cls.common = _common()

    def test_the_wave_switch_agrees(self):
        self.assertEqual(_dt_switch(), _cpp_switch())
        self.assertTrue(_dt_switch(), "both waves bound since W2-SETUP (2026-12-04)")

    def test_every_boss_is_bound_by_wave(self):
        for entry, (script, wave) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertIn(script, self.scripts, "no C++ registers this name")
                row = self.edits.get(entry)
                if wave == 2 and not _dt_switch():
                    self.assertIsNone(row, "a wave 2 boss stays stock until its wave")
                    continue
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertNotIn("flags_extra", row, "INSTANCE_BIND stays stock (s7 #1 B)")
                self.assertNotIn("HealthModifier", row, "the raid frame sets health")

    def test_scripts_register_only_behind_their_switch(self):
        for entry, (script, wave) in BOSSES.items():
            with self.subTest(entry=entry):
                if wave == 2:
                    self.assertEqual(self.gated.get(script), "kWave2Bound")
                else:
                    self.assertNotIn(script, self.gated, "wave 1 registers always")

    def test_the_blood_offering(self):
        spell_id = self.common.SPELL_BLOOD_OFFERING
        self.assertEqual(spell_id, _header_int("SPELL_BLOOD_OFFERING"))
        self.assertEqual(spell_id, 216330)
        self.assertIn(spell_id, self.spells)
        row = self.spells[spell_id]
        effect = row["effect1"]
        self.assertEqual(int(effect["type"]), 2, "SCHOOL_DAMAGE")
        self.assertEqual(int(effect["implicit_target_a"]), 1, "the caster")
        self.assertEqual(int(effect["base_points"]), 500)
        self.assertEqual(int(row["raw_overrides"]["SpellVisualID_1"]), 2376)
        self.assertIn((spell_id, "spell_zg_blood_offering"), self.script_rows)
        self.assertIn("spell_zg_blood_offering", _registered(r"RegisterSpellScript\((\w+)\)"))
        first, last = _header_range("kSpellsFramework")
        self.assertTrue(first <= spell_id <= last)

    def test_the_intoxicating_venom(self):
        spell_id = self.common.SPELL_INTOXICATING_VENOM
        self.assertEqual(spell_id, _header_int("SPELL_INTOXICATING_VENOM"))
        self.assertEqual(spell_id, 216331)
        row = self.spells[spell_id]
        self.assertEqual(int(row["duration_ms"]), 60000, "drunk for 1 minute (user 2026-12-06)")
        effects = [row[f"effect{i}"] for i in (1, 2, 3) if row.get(f"effect{i}")]
        self.assertEqual([int(e["type"]) for e in effects], [6], "one APPLY_AURA, no Inebriate (100)")
        self.assertIn((spell_id, "spell_zg_intoxicating_venom"), self.script_rows)
        self.assertIn("spell_zg_intoxicating_venom", _registered(r"RegisterSpellScript\((\w+)\)"))
        first, last = _header_range("kSpellsFramework")
        self.assertTrue(first <= spell_id <= last)
        rev = (REPO_ROOT / "data/sql/updates/pending_db_world/rev_intoxicating_venom_zul_gurub.sql").read_text()
        self.assertIn(f"(14532, 0, 0, 0, 0, 0, 100, 1, 5000, 7000, 11000, 13000, 0, 0, 11, {spell_id}, 1,", rev)

    def test_slices_and_ranges_match_the_header_and_tile_the_reservation(self):
        res = id_blocks.RESERVATIONS["zul_gurub"]
        spells = {key: tuple(v) for key, v in self.common.SPELL_SLICES.items()}
        for key, name in SPELL_NAMES.items():
            with self.subTest(slice=key):
                self.assertEqual(spells[key], _header_range(name))
        ordered = sorted(spells.values()) + [_header_range("kSpellsSpare")]
        self.assertEqual(ordered[0][0], res["spell"]["start"])
        self.assertEqual(ordered[-1][1], res["spell"]["end"])
        for (_a0, a1), (b0, _b1) in zip(ordered, ordered[1:]):
            self.assertEqual(b0, a1 + 1)
        creatures = {key: tuple(v) for key, v in self.common.CREATURE_RANGES.items()}
        for key, name in CREATURE_NAMES.items():
            with self.subTest(range=key):
                self.assertEqual(creatures[key], _header_range(name))
        ordered = sorted(creatures.values())
        self.assertEqual((ordered[0][0], ordered[-1][1]), (301400, 301519))
        for first, last in ordered:
            self.assertTrue(res["creature"]["start"] <= first <= last <= res["creature"]["end"])
        for (_a0, a1), (b0, _b1) in zip(ordered, ordered[1:]):
            self.assertEqual(b0, a1 + 1)
        for loa, (entry, guid) in self.common.ALTAR_GAMEOBJECTS.items():
            with self.subTest(altar=loa):
                self.assertTrue(res["gameobject"]["start"] <= entry <= res["gameobject"]["end"])
                self.assertEqual(guid, entry * 10)

    def test_shared_ids_agree(self):
        world = (TOOL_ROOT / "source" / "world" / "dungeons" / "zul_gurub.py").read_text(encoding="utf-8")
        edge = int(re.search(r"^EDGE_CREDIT_SPELL = (\d+)$", world, re.M).group(1))
        self.assertEqual(self.common.SPELL_EDGE_CREDIT, edge)
        self.assertEqual(edge, _header_int("SPELL_EDGE_CREDIT"))
        self.assertEqual(edge, _header_range("kSpellsEdge")[0])
        titles = (TOOL_ROOT / "source" / "world" / "zul_gurub" / "titles.py").read_text(encoding="utf-8")
        title = int(re.search(r"^GODSLAYER_TITLE_ID = (\d+)", titles, re.M).group(1))
        self.assertEqual(self.common.GODSLAYER_TITLE_ID, title)
        self.assertEqual(title, _header_int("kGodslayerTitleId"))
        self.assertEqual(self.common.ALTAR_GOSSIP_MENU, _header_int("kAltarGossipMenu"))
        self.assertEqual(self.common.ALTAR_TEXT_FIRST, _header_int("kAltarTextFirst"))
        self.assertEqual(self.common.ALTAR_TEXT_NO_ANSWER, _header_int("kAltarTextNoAnswer"))
        self.assertEqual(self.common.ALTAR_TEXT_ARMED, _header_int("kAltarTextArmed"))
        self.assertEqual(self.common.ALTAR_TEXT_SILENT, _header_int("kAltarTextSilent"))

    def test_the_s0_rev(self):
        rev = _s0_rev()
        menu = self.common.ALTAR_GOSSIP_MENU
        self.assertIn(f"({menu}, 0, 0, 'Offer your blood.'", rev)
        self.assertIn(f"({menu}, 1, 0, 'Clean the altar.'", rev)
        self.assertIn(f"({menu}, {self.common.ALTAR_TEXT_FIRST})", rev)
        for text_id in range(self.common.ALTAR_TEXT_FIRST, self.common.ALTAR_TEXT_SILENT + 1):
            self.assertIn(f"({text_id}, '", rev)
        for loa, (entry, guid) in self.common.ALTAR_GAMEOBJECTS.items():
            with self.subTest(altar=loa):
                self.assertRegex(rev, rf"\({entry}, 2, \d+, 'Altar of ")
                self.assertIn(f"({guid}, {entry}, 309, 0, 0, 5, 1, ", rev)
                self.assertIn(f"'go_zg_altar'", rev)
        self.assertNotRegex(rev, r"`flags_extra`\s*=", "the rev never touches INSTANCE_BIND")
        self.assertIn("DELETE FROM `game_event_gameobject` WHERE `guid` = 28704", rev)
        self.assertIn("SET `spawnMask` = 5 WHERE `guid` = 28704", rev)


if __name__ == "__main__":
    unittest.main()
