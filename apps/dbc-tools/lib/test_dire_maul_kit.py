"""
Dire Maul build WP-S0, the data skeleton: source/npcs/dire_maul/ against the Dire Maul skeleton's C++
(modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h, DireMaulKit.cpp) and the S0 rev.

Checks:
  - _common.py's spell slices equal the header's kSpells* slices, tile the `dire_maul` reservation and sit inside it;
    the creature and gameobject ranges agree;
  - S0's ids agree on both sides (the favor buffs, the pod spells, the glow stalker, the game objects, the gossip
    menus and the npc_text range);
  - instance.py declares the seven S0 spells in the shared slice and the glow stalker 301620; the favor buff values
    (S0 Q1, R12: Kromcrush's Orders Versatility +3%);
  - the S0 rev places the game object templates with the script names DireMaulKit.cpp registers, the gossip menus and
    texts, and drops the Prince's hostility poll.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_kit.py
"""

from __future__ import annotations

import importlib.util
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "DireMaulRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
PENDING_SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"

# _common.py's slice names -> the header's IdSlice names.
SPELL_NAMES = {
    "shared": "kSpellsShared", "kit": "kSpellsKit", "zevrim": "kSpellsZevrim", "hydrospawn": "kSpellsHydrospawn",
    "lethtendris": "kSpellsLethtendris", "alzzin": "kSpellsAlzzin", "nightmare_grove": "kSpellsNightmareGrove",
    "tendris": "kSpellsTendris", "illyanna": "kSpellsIllyanna", "kalendris": "kSpellsKalendris",
    "prince": "kSpellsPrince", "immolthar": "kSpellsImmolthar", "chain_him": "kSpellsChainHim",
    "moldar": "kSpellsMoldar", "kreeg": "kSpellsKreeg", "fengus": "kSpellsFengus", "slipkik": "kSpellsSlipkik",
    "kromcrush": "kSpellsKromcrush", "gordok": "kSpellsGordok", "da_court": "kSpellsDaCourt",
    "spare": "kSpellsSpare",
}


def _common():
    spec = importlib.util.spec_from_file_location("dire_maul_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _header_slice(name: str) -> tuple[int, int]:
    found = re.findall(rf"IdSlice constexpr {name}\{{ (\d+), (\d+) \}};", HEADER.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0][0]), int(found[0][1])


def _header_int(name: str) -> int:
    found = re.findall(rf"\b{name}\s*=\s*(\d+)[,;]", HEADER.read_text())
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


def _s0_rev() -> str:
    for path in sorted(PENDING_SQL.glob("rev_*.sql")):
        text = path.read_text(encoding="utf-8")
        if "Dire Maul build WP-S0, the skeleton" in text:
            return text
    raise AssertionError("no S0 rev in data/sql/updates/pending_db_world")


class DireMaulSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = _common()
        cls.reg = _load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.creatures = {int(r["entry"]) for r in cls.reg.creature_templates}

    def test_slices_match_the_header_and_tile_the_reservation(self):
        res = id_blocks.RESERVATIONS["dire_maul"]
        slices = {key: tuple(v) for key, v in self.common.SPELL_SLICES.items()}
        self.assertEqual(set(slices), set(SPELL_NAMES))
        for key, name in SPELL_NAMES.items():
            with self.subTest(slice=key):
                self.assertEqual(slices[key], _header_slice(name))
        ordered = sorted(slices.values())
        self.assertEqual(ordered[0][0], res["spell"]["start"])
        self.assertEqual(ordered[-1][1], res["spell"]["end"])
        for (_a0, a1), (b0, _b1) in zip(ordered, ordered[1:]):
            self.assertEqual(b0, a1 + 1)
        self.assertEqual(self.common.CREATURE_RESERVATION, _header_slice("kCreaturesReservation"))
        self.assertEqual(self.common.CREATURE_SHARED, _header_slice("kCreaturesShared"))
        self.assertEqual(self.common.GAMEOBJECT_RESERVATION, _header_slice("kGameObjectsReservation"))
        self.assertEqual(self.common.CREATURE_RESERVATION, (res["creature"]["start"], res["creature"]["end"]))
        self.assertEqual(self.common.GAMEOBJECT_RESERVATION, (res["gameobject"]["start"], res["gameobject"]["end"]))

    def test_s0_ids_agree(self):
        c = self.common
        for name in ("SPELL_MOLDARS_MOXIE", "SPELL_KREEGS_ROUND", "SPELL_FENGUS_FEROCITY", "SPELL_SLIPKIKS_SAVVY",
                     "SPELL_KROMCRUSHS_ORDERS", "SPELL_FEL_RIPE_GLOW", "SPELL_FEL_RIPE_BURST"):
            with self.subTest(name=name):
                self.assertEqual(getattr(c, name), _header_int(name))
        self.assertEqual(c.NPC_FEL_RIPE_GLOW, _header_int("NPC_FEL_RIPE_GLOW"))
        self.assertEqual(c.GO_FEL_RIPE_POD, _header_int("GO_FEL_RIPE_POD"))
        self.assertEqual(c.GO_FEL_RIPE_POD_USED, _header_int("GO_FEL_RIPE_POD_USED"))
        self.assertEqual(c.GO_ARCANE_LIMITER, _header_int("GO_ARCANE_LIMITER"))
        self.assertEqual(c.POD_GOSSIP_MENU, _header_int("kPodGossipMenu"))
        self.assertEqual(c.LIMITER_GOSSIP_MENU, _header_int("kLimiterGossipMenu"))
        self.assertEqual(c.KROMCRUSH_GOSSIP_MENU, _header_int("kKromcrushGossipMenu"))
        self.assertEqual((c.NPC_TEXT_FIRST, c.NPC_TEXT_LAST),
                         (_header_int("kTextPodRipe"), _header_int("kTextKromcrushSet")))

    def test_instance_declares_its_spells_and_stalker(self):
        first, last = self.common.SPELL_SLICES["shared"]
        for spell_id in range(217161, 217168):
            with self.subTest(spell=spell_id):
                self.assertIn(spell_id, self.spells)
                self.assertTrue(first <= spell_id <= last)
        for spell_id in range(217161, 217166):
            row = self.spells[spell_id]
            self.assertEqual(int(row["duration_ms"]), -1)
            self.assertEqual(int(row["raw_overrides"]["AttributesEx3"]) & 0x00100000, 0x00100000,
                             "the favor buffs persist through death")
        self.assertIn(self.common.NPC_FEL_RIPE_GLOW, self.creatures)

    def test_favor_buff_values(self):
        """S0 Q1 with R12 (user 2026-12-07): Stamina +10%, Haste +5%, attack power +5%, spell crit +3%, Versatility
        +3% (Kromcrush's Orders, was +5%). The shown value (BasePoints + 1) and the tooltip agree."""
        want = {217161: (10, "10%"), 217162: (5, "5%"), 217163: (5, "5%"), 217164: (3, "3%"), 217165: (3, "3%")}
        for spell_id, (value, text) in want.items():
            with self.subTest(spell=spell_id):
                row = self.spells[spell_id]
                self.assertEqual(int(row["effect1"]["base_points"]) + 1, value)
                for key in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                    self.assertTrue(row["raw_overrides"][key].endswith(f"increased by {text}."), key)
        self.assertEqual(int(self.spells[217165]["effect1"]["misc_value"]), 1 << 21, "Versatility (CR 21)")

    def test_the_s0_rev(self):
        rev = _s0_rev()
        kit = (MODULE_DIR / "DireMaulKit.cpp").read_text()
        for entry, script in ((self.common.GO_FEL_RIPE_POD, "go_dm_fel_ripe_pod"),
                              (self.common.GO_ARCANE_LIMITER, "go_dm_arcane_limiter")):
            with self.subTest(script=script):
                self.assertIn(f"RegisterDungeonReworkGameObjectAI({script},", kit)
                self.assertRegex(rev, rf"\({entry}, [^()]*'{script}'")
        for entry in (*self.common.GO_YIELD_CHESTS, *self.common.GO_HARD_MODE_CHESTS,
                      self.common.GO_FEL_RIPE_POD_USED):
            self.assertRegex(rev, rf"\({entry}, ")
        for menu in (self.common.POD_GOSSIP_MENU, self.common.LIMITER_GOSSIP_MENU, self.common.KROMCRUSH_GOSSIP_MENU):
            self.assertIn(f"({menu}, 0, ", rev)
        for text in range(self.common.NPC_TEXT_FIRST, self.common.NPC_TEXT_LAST + 1):
            self.assertIn(f"({text}, ", rev)
        self.assertIn("`entryorguid` = 11486", rev)


if __name__ == "__main__":
    unittest.main()
