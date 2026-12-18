"""
Stormwind Stockade build WP-D4: Kam Deepfury's data (source/npcs/stormwind_stockade/kam_deepfury.py) against his C++
(modules/mod-dungeon-bosses src/Stockade/KamLogic.h, boss_kam_deepfury_rework.cpp, HostageTrickKegSpark.cpp) and his
SQL rev (data/sql/updates/pending_db_world/rev_kam_deepfury_stormwind_stockade.sql).

Checks:
  - every KamSpells enum id of the header is declared by kam_deepfury.py, and only those, all inside 216750-216809;
  - the damage spells are resolve copies of the right school (Fire; the Slam Physical), Singed is a 30 s undispellable
    NO_IMMUNITIES debuff, Light the Trail a 1.5 s uninterruptible bar, Shield Up a 6 s DUMMY, the stun 2 s;
  - the Powder Spark 301523 and Powder Keg 301524 are passive helpers on the header's ids (keg CDI 90875 at 0.55);
  - the rev's texts: Kam's groups 0-4 are the header's KamTexts (emotes type 41), the guards' lines sit in Kam's band
    30-39 of 301520 and the rev touches no other group of 301520;
  - the Python constants match the header's Tune numbers;
  - the fuse rope (PT1) wears the minted rope State SV 90958;
  - with BM_SRC set, the drilled tags equal BM MechanicDrill.h's kStkTag* numbers.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_kam.py
"""

from __future__ import annotations

import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
LOGIC = MODULE_DIR / "KamLogic.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_kam_deepfury_stormwind_stockade.sql"

SLICE = (216750, 216809)
FIRE, NORMAL = 4, 1   # SchoolMask values (as lib/test_uldaman_galgann.py)
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"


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


def _enum(text: str, name: str) -> dict[str, int]:
    start = text.index(f"enum {name}")
    block = text[start:text.index("};", start)]
    out = {}
    for key, expr in re.findall(r"^\s*(\w+)\s*=\s*([^,/]+),", block, re.M):
        expr = expr.strip()
        m = re.fullmatch(r"kSpellSlice\.first \+ (\d+)", expr)
        out[key] = SLICE[0] + int(m.group(1)) if m else int(expr)
    return out


def _tune(text: str, name: str) -> str:
    found = re.findall(rf"\b{name}\b(?:\{{| = )([^;}}]+)", text)
    if not found:
        raise AssertionError(name)
    return found[0]


class KamDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        registry.record_provenance()
        try:
            cls.reg = _load()
            cls.files = {int(s["id"]): Path(registry.declared_in(s) or "").name for s in cls.reg.spells}
        finally:
            registry.stop_provenance()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells if cls.files.get(int(s["id"])) == "kam_deepfury.py"}
        cls.creatures = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in cls.reg.spell_script_names}
        cls.models = {int(e["CreatureID"]): e for e in cls.reg.creature_template_models}
        cls.logic = LOGIC.read_text()
        cls.header_spells = _enum(cls.logic, "KamSpells")
        cls.texts = _enum(cls.logic, "KamTexts")
        cls.guard_texts = _enum(cls.logic, "KamGuardTexts")
        cls.tags = _enum(cls.logic, "KamTags")
        cls.rev = REV.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id].get("raw_overrides") or {}

    def test_spells_match_the_header(self):
        self.assertEqual(set(self.spells), set(self.header_spells.values()))
        self.assertEqual(len(self.spells), int(re.search(r"kSpellCount = (\d+);", self.logic).group(1)))
        for spell_id in self.spells:
            self.assertTrue(SLICE[0] <= spell_id <= SLICE[1], spell_id)

    def test_resolve_copies(self):
        h = self.header_spells
        fire = ("SPELL_SPARK_STAMP", "SPELL_MATCH_FLASH", "SPELL_KEG_BLAST", "SPELL_KEG_SHAKE", "SPELL_BURNING_FLOOR",
                "SPELL_BOMB_HIT", "SPELL_BOMB_FIRE")
        for name in fire + ("SPELL_SHIELD_SLAM",):
            with self.subTest(name=name):
                s = self.spells[h[name]]
                self.assertIn((h[name], RESOLVE_SCRIPT), self.scripts)
                self.assertEqual(int(s["school"]), NORMAL if name == "SPELL_SHIELD_SLAM" else FIRE)

    def test_auras(self):
        h = self.header_spells
        singed = self.spells[h["SPELL_SINGED"]]
        self.assertEqual(int(singed["duration_ms"]), 30000)
        self.assertEqual(int(singed.get("dispel") or 0), 0)
        self.assertTrue(int(singed["attributes"]) & 0x20000000)     # NO_IMMUNITIES (rule 27)
        self.assertEqual(int(self.spells[h["SPELL_SHIELD_UP"]]["duration_ms"]), 6000)
        self.assertEqual(int(self.spells[h["SPELL_SHIELD_SLAM_STUN"]]["duration_ms"]), 2000)
        bar = self.spells[h["SPELL_LIGHT_THE_TRAIL"]]
        self.assertEqual(int(bar["cast_time_ms"]), 1500)
        self.assertEqual(int(self._raw(h["SPELL_LIGHT_THE_TRAIL"]).get("InterruptFlags", -1)), 0)

    def test_fuse_rope(self):
        # PT1 (user 2026-12-18): the rope segment is a lasting DUMMY aura on a Chain Anchor whose State is the minted
        # rope chain (SV 90958), laid out as the shared Chained 216543.
        spell_id = self.header_spells["SPELL_FUSE_ROPE"]
        self.assertEqual(spell_id, 216769)
        rope = self.spells[spell_id]
        raw = self._raw(spell_id)
        self.assertEqual(int(raw["SpellVisualID_1"]), 90958)
        self.assertEqual(int(rope["duration_ms"]), -1)
        self.assertEqual(int(raw["AuraInterruptFlags"]), 0x00080000)
        self.assertIn("NPC_CHAIN_ANCHOR            = 301536", (MODULE_DIR / "StockadeRework.h").read_text())

    def test_helpers(self):
        for entry, name in ((301523, "Powder Spark"), (301524, "Powder Keg")):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row["name"], name)
                self.assertTrue(int(row["unit_flags"]) & 0x02000000)    # not selectable
                self.assertEqual(float(row["DamageModifier"]), 0.0)
        self.assertEqual(int(self.models[301524]["CreatureDisplayID"]), 90875)
        self.assertAlmostEqual(float(self.models[301524]["DisplayScale"]), 0.55)
        header = (MODULE_DIR / "StockadeRework.h").read_text()
        self.assertIn("NPC_POWDER_SPARK            = 301523", header)
        self.assertIn("NPC_POWDER_KEG              = 301524", header)

    def test_rev_texts(self):
        rows = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", self.rev)
        kam = {int(g): int(t) for e, g, _, t in rows if e == "1666"}
        self.assertEqual(set(kam), set(self.texts.values()))
        for name, group in self.texts.items():
            self.assertEqual(kam[group], 41 if name.startswith("EMOTE") else 14, name)
        guard = {int(g) for e, g, _, _ in rows if e == "301520"}
        self.assertEqual(guard, set(self.guard_texts.values()))
        self.assertTrue(all(30 <= g <= 39 for g in guard))
        self.assertIn("`CreatureID` = 301520 AND `GroupID` BETWEEN 30 AND 39", self.rev)
        self.assertNotRegex(self.rev, r"DELETE FROM `creature_text` WHERE `CreatureID` = 301520;")
        self.assertNotIn("smart_scripts", self.rev.split("--")[-1])

    def test_constants_match_the_header(self):
        # The declaration file is read as text (importing it outside the loader needs the creature columns).
        py = (PACKAGE / "kam_deepfury.py").read_text()

        def const(name: str) -> str:
            return re.search(rf"^{name} = ([\d.]+)", py, re.M).group(1)

        for cpp, name in (("kLightCastMs", "LIGHT_CAST_MS"), ("kSingedMs", "SINGED_MS"), ("kShieldMs", "SHIELD_MS"),
                          ("kSlamStunMs", "SLAM_STUN_MS")):
            self.assertEqual(_tune(self.logic, cpp).strip(), const(name), name)
        self.assertEqual(float(_tune(self.logic, "kKegScale").strip().rstrip("f")), float(const("KEG_SCALE")))

    def test_drill_tags(self):
        bm = os.environ.get("BM_SRC") or os.environ.get("BOSS_MECHANICS_SRC")
        drill = Path(bm) / "MechanicDrill.h" if bm else None
        if not drill or not drill.exists():
            self.skipTest("BM_SRC not set")
        text = drill.read_text()
        for tag, drill_name in re.findall(r"\{ (TAG_\w+), \"(kStkTag\w+)\" \}", self.logic):
            with self.subTest(tag=tag):
                found = re.findall(rf"{drill_name} = (\d+);", text)
                self.assertEqual(len(found), 1)
                self.assertEqual(int(found[0]), self.tags[tag])


if __name__ == "__main__":
    unittest.main()
