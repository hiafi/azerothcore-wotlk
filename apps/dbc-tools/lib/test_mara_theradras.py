"""
Maraudon build WP-D9, Princess Theradras: source/npcs/maraudon/princess_theradras.py against its C++
(modules/mod-dungeon-bosses src/Maraudon/TheradrasLogic.h, MaraudonRework.h) and its SQL rev
(data/sql/updates/pending_db_world/rev_princess_theradras_maraudon.sql). WP-S0's stub checks are kept (the binding
once, the ids in her slices).

Checks:
  - the file binds 12201 once through boss_binding with D9's immunity row (IMMUNITY_THERADRAS, the header's 1980);
  - the 26 spells sit in her slice (222830-222909) at the header's ids and count; every id the file names in the spell
    or creature reservation sits in her slices;
  - the header's Tune and Numbers agree with the file's (the mark, the stun, the bars, the storm, the fear, the crust,
    the glow, Stoneskin and Grief);
  - the hits: the resolve copies by school; the shake and the outer storm exact script hits (base point 0, DieSides 0,
    caster modifiers ignored); the stun and the fear by mechanic, not NO_IMMUNITIES; the four bars not interruptible;
  - her auras: Stoneskin a damage-taken percent, Grief damage done and attack speed stacking, the root, the crust half
    speed and half haste; the chain a channel; the looks on V's ids (never the donors);
  - the bonds 302092-302094 and the devil 302095: names, scripts, her faction, not attackable, no loot or XP, no
    instance bind, the models;
  - the SQL rev writes the immunity row 1980 (-326 less ROOT), deletes the stock smart_scripts rows 0-3 (row 4 stays),
    writes creature_text_sql(12201, TEXTS, TEXT_COMMENT) (whitespace aside), Zaetar's Remains 301600 and its spawn at
    kRemains (spawnMask 3, guid and id); the texts match the header's groups.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_theradras.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "TheradrasLogic.h"
SHARED_HEADER = MODULE_DIR / "MaraudonRework.h"
CPP = MODULE_DIR / "boss_princess_theradras_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_princess_theradras_maraudon.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "maraudon"
FILE = PACKAGE / "princess_theradras.py"

ENTRY = 12201
BONDS = (302092, 302093, 302094)
DEVIL = 302095
SLICE = range(222830, 222910)
CREATURE_SLICE = range(302092, 302100)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
ORDER = ("BOULDER_MARK", "BOULDER_LOOK", "BOULDER_HIT", "BOULDER_STUN", "SHAKE", "STONESKIN", "DUST_FIELD",
         "DUST_ROOT", "DUST_STORM_HIT", "DUST_PULSE", "GAZE_2000", "GAZE_1500", "GAZE_1000", "GAZE_HIT", "GAZE_LOOK",
         "GAZE_FEAR", "GRIEF", "GRIEF_HEROIC", "BOND_CHAIN", "BOND_BREAK", "STONE_CRUST", "CRUST_HIT", "DEVIL_HIT",
         "DEVIL_LOOK", "STUMP_GLOW", "STUMP_HIT")
IDS = {name: 222830 + i for i, name in enumerate(ORDER)}
IMMUNITY = 1980
STOCK_MECHANICS = 1293319870            # creature_immunities -326 (SELECT 2026-12-17)
MECHANIC_ROOT_BIT = 1 << 7

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
SCHOOL_SHADOW = 32
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
AURA_MOD_FEAR = 7
AURA_MOD_STUN = 12
AURA_MOD_ROOT = 26
AURA_MOD_DECREASE_SPEED = 33
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_MELEE_HASTE = 138
AURA_HASTE_ALL = 193
MECHANIC_FEAR = 5
MECHANIC_STUN = 12
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR1_IS_CHANNELED = 0x00000004
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_NO_XP = 0x00000040
UNIT_FLAG_NON_ATTACKABLE = 0x2
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
TEXT_TYPE_YELL = 14
TEXT_TYPE_BOSS_EMOTE = 41
WRONG_LOOKS = {1506, 247, 6259, 11917, 11142, 366, 8455}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "princess_theradras.py"):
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


def _module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _common():
    """_common.py alone (no relative imports), for creature_text_sql and the tables."""
    return _module("mara_d9_common", PACKAGE / "_common.py")


def _texts():
    """princess_theradras.py's TEXTS and TEXT_COMMENT, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("# --- helpers")
    namespace = {"boss_emote": common.boss_emote, "yell": common.yell}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    """A constant of the header: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of princess_theradras.py."""
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class TheradrasDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = _common()
        cls.visuals = _module("mara_d9_visuals", PACKAGE / "_visuals.py")

    def test_binds_the_boss_once_with_her_immunity(self):
        self.assertIn("THERADRAS = 12201", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(THERADRAS,", self.text)), 1)
        self.assertRegex(self.text, r"boss_binding\(THERADRAS,\s*immunity=IMMUNITY_THERADRAS\)")
        self.assertEqual(self.common.IMMUNITY_THERADRAS, IMMUNITY)
        self.assertRegex(SHARED_HEADER.read_text(encoding="utf-8"), r"kImmunityTheradras\s*=\s*1980;")
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)
        immunity = [int(r["CreatureImmunitiesId"]) for r in self.edits.get(ENTRY, []) if "CreatureImmunitiesId" in r]
        self.assertEqual(immunity, [IMMUNITY])

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertIn(value, SLICE)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertIn(value, CREATURE_SLICE)

    def test_spells_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(222830, 222830 + len(ORDER))))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine}), [])
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_file_number("SPELLS_USED")), len(mine))
        for offset, name in enumerate(ORDER):
            self.assertIsNotNone(re.search(rf"\bSPELL_{name}\s*=\s*kSpellSlice\.first \+ {offset},", _header()),
                                 name)
            self.assertEqual(int(_file_number(f"SPELL_{name}")), IDS[name], name)
        for offset, entry in enumerate((*BONDS, DEVIL)):
            self.assertEqual(CREATURE_SLICE[offset], entry)
        for name, offset in (("NPC_BOND_STONE", 0), ("NPC_BOND_DUST", 1), ("NPC_BOND_SIGHT", 2),
                             ("NPC_DUST_DEVIL", 3)):
            self.assertIsNotNone(re.search(rf"{name}\s*=\s*kCreatureSlice\.first \+ {offset};", _header()), name)

    def test_tune_numbers_agree(self):
        for header, local in (("kBoulderMarkAuraMs", "BOULDER_MARK_AURA_MS"), ("kBoulderStunMs", "BOULDER_STUN_MS"),
                              ("kDustCastMs", "DUST_CAST_MS"), ("kDustStormMs", "DUST_STORM_MS"),
                              ("kGazeFearMs", "GAZE_FEAR_MS"), ("kCrustMs", "CRUST_MS"),
                              ("kCrustAuraMs", "CRUST_AURA_MS"),
                              ("kStumpGlowMs", "STUMP_GLOW_MS")):
            self.assertEqual(_header_number(header), _file_number(local), header)
        self.assertIn("float griefPct = 20.f;", _header())
        self.assertIn("n.griefPct = 25.f;", _header())
        self.assertIn("std::array<float, 3> stoneskinPct{ { 30.f, 30.f, 30.f } };", _header())
        self.assertEqual(_file_number("GRIEF_PCT"), 20)
        self.assertEqual(_file_number("GRIEF_PCT_HEROIC"), 25)
        self.assertEqual(_file_number("STONESKIN_PCT"), 30)
        for name, ms in (("BOULDER_MARK", 5500), ("BOULDER_STUN", 2000), ("DUST_ROOT", 8000), ("GAZE_FEAR", 2000),
                         ("STONE_CRUST", 17000), ("STUMP_GLOW", 2000)):
            self.assertEqual(int(self.spells[IDS[name]]["duration_ms"]), ms, name)
        # RF-1 MA1 (RB-42): the crust aura outlasts the burst clock and its grace, or the player update expires it
        # before the boss AI and the registry run, and the burst never lands.
        self.assertGreater(int(self.spells[IDS["STONE_CRUST"]]["duration_ms"]),
                           _header_number("kCrustMs") + _header_number("kCrustBurstGraceMs"))

    def test_the_hits(self):
        for name, school in (("BOULDER_HIT", SCHOOL_NORMAL), ("DUST_STORM_HIT", SCHOOL_NATURE),
                             ("GAZE_HIT", SCHOOL_SHADOW), ("CRUST_HIT", SCHOOL_NORMAL), ("DEVIL_HIT", SCHOOL_NATURE),
                             ("STUMP_HIT", SCHOOL_SHADOW)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(s["school"]), school, name)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE, name)
        for name, school in (("SHAKE", SCHOOL_NORMAL), ("DUST_PULSE", SCHOOL_NATURE)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(s["school"]), school, name)
            e = _effect(s)
            self.assertEqual(int(e["type"]), EFFECT_SCHOOL_DAMAGE, name)
            self.assertEqual(int(e.get("base_points", 0) or 0), 0, name)
            self.assertEqual(int(e.get("die_sides", 0) or 0), 0, name)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, name)

    def test_the_riders(self):
        for name, aura, mechanic in (("BOULDER_STUN", AURA_MOD_STUN, MECHANIC_STUN),
                                     ("GAZE_FEAR", AURA_MOD_FEAR, MECHANIC_FEAR)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(_effect(s)["apply_aura"]), aura, name)
            self.assertEqual(int(s["mechanic"]), mechanic, name)
            self.assertTrue(int(s["attributes"]) & ATTR0_AURA_IS_DEBUFF, name)
            self.assertFalse(int(s["attributes"]) & ATTR0_NO_IMMUNITIES, name)   # a break is a reward
            self.assertEqual(int(s.get("dispel", 0) or 0), 0, name)

    def test_the_bars(self):
        for name, cast in (("DUST_FIELD", 2000), ("GAZE_2000", 2000), ("GAZE_1500", 1500), ("GAZE_1000", 1000)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(s["cast_time_ms"]), cast, name)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, name)       # the kick table: none for her
            self.assertEqual(_raw(s, "PreventionType"), 0, name)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_DUMMY, name)
        for name in ("GAZE_2000", "GAZE_1500", "GAZE_1000"):
            self.assertEqual(_raw(self.spells[IDS[name]], "SpellVisualID_1"), self.visuals.TH_GAZE)

    def test_her_auras(self):
        stoneskin = self.spells[IDS["STONESKIN"]]
        self.assertEqual(int(_effect(stoneskin)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(_effect(stoneskin)["base_points"]), -30)
        self.assertEqual(int(stoneskin["duration_ms"]), -1)
        self.assertTrue(int(stoneskin["attributes"]) & ATTR0_NO_IMMUNITIES)
        for name, pct in (("GRIEF", 20), ("GRIEF_HEROIC", 25)):
            s = self.spells[IDS[name]]
            self.assertEqual(int(_effect(s, 0)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE, name)
            self.assertEqual(int(_effect(s, 0)["base_points"]), pct, name)
            self.assertEqual(int(_effect(s, 1)["apply_aura"]), AURA_MOD_MELEE_HASTE, name)
            self.assertEqual(int(_effect(s, 1)["base_points"]), pct, name)
            self.assertEqual(_raw(s, "CumulativeAura"), 255, name)
            self.assertEqual(int(s["duration_ms"]), -1, name)
        self.assertEqual(int(_effect(self.spells[IDS["DUST_ROOT"]])["apply_aura"]), AURA_MOD_ROOT)
        crust = self.spells[IDS["STONE_CRUST"]]
        self.assertEqual(int(_effect(crust, 0)["apply_aura"]), AURA_MOD_DECREASE_SPEED)
        self.assertEqual(int(_effect(crust, 0)["base_points"]), -50)
        self.assertEqual(int(_effect(crust, 1)["apply_aura"]), AURA_HASTE_ALL)
        self.assertEqual(int(_effect(crust, 1)["base_points"]), -50)
        self.assertEqual(int(crust.get("dispel", 0) or 0), 0)
        chain = self.spells[IDS["BOND_CHAIN"]]
        self.assertTrue(_raw(chain, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(_raw(chain, "ChannelInterruptFlags"), 0)

    def test_the_looks(self):
        v = self.visuals
        for name, look in (("BOULDER_MARK", v.TH_MARK), ("BOULDER_LOOK", v.TH_BOULDER), ("STONESKIN", v.TH_STONESKIN),
                           ("DUST_ROOT", v.TH_FIELD), ("GAZE_LOOK", v.TH_GAZE), ("GRIEF", v.TH_GRIEF),
                           ("GRIEF_HEROIC", v.TH_GRIEF), ("BOND_CHAIN", v.TH_CHAINS),
                           ("BOND_BREAK", v.TH_BREAK_BONDS), ("STONE_CRUST", v.TH_CRUST),
                           ("DEVIL_LOOK", v.TH_DEVIL), ("STUMP_GLOW", v.TH_GAZE)):
            self.assertEqual(_raw(self.spells[IDS[name]], "SpellVisualID_1"), look, name)
        for spell_id, s in self.spells.items():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), WRONG_LOOKS, spell_id)
        # The header's picks are V's.
        for header, name in (("kVisualBoulder", "TH_BOULDER"), ("kVisualMark", "TH_MARK"), ("kVisualField", "TH_FIELD"),
                             ("kVisualGaze", "TH_GAZE"), ("kVisualDevil", "TH_DEVIL"), ("kVisualCrust", "TH_CRUST"),
                             ("kVisualStoneskin", "TH_STONESKIN"), ("kVisualChains", "TH_CHAINS"),
                             ("kVisualGrief", "TH_GRIEF"), ("kVisualBreak", "TH_BREAK_BONDS"),
                             ("kVisualPillarDisplay", "TH_PILLAR_CDI"), ("kVisualStumpDisplay", "TH_STUMP_CDI"),
                             ("kVisualBodyDisplay", "TH_BODY_CDI"), ("kVisualRemainsDisplay", "TH_REMAINS_GODI"),
                             ("kVisualDevilDisplay", "DISPLAY_INVISIBLE_STALKER")):
            self.assertEqual(int(_header_number(header)), getattr(v, name), header)
        # Number-free aura lines (rule 99).
        for spell_id, s in self.spells.items():
            for column, value in (s.get("raw_overrides") or {}).items():
                if column.startswith("AuraDescription") and isinstance(value, str):
                    self.assertFalse(re.search(r"\d", value), (spell_id, column))

    def test_the_bonds_and_the_devil(self):
        for entry, name in zip(BONDS, ("Bond of Stone", "Bond of Dust", "Bond of Sight")):
            c = self.creatures[entry]
            self.assertEqual(c["name"], name)
            self.assertEqual(c["ScriptName"], "npc_mara_theradras_bond_rework")
            self.assertEqual(int(c["faction"]), 91)
            flags = int(c["unit_flags"])
            self.assertTrue(flags & UNIT_FLAG_NON_ATTACKABLE)
            self.assertFalse(flags & UNIT_FLAG_NOT_SELECTABLE)        # the players read the names
            self.assertEqual(int(c["lootid"]), 0)
            self.assertFalse(int(c["flags_extra"]) & FLAGS_EXTRA_INSTANCE_BIND)
            self.assertTrue(int(c["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        devil = self.creatures[DEVIL]
        self.assertEqual(devil["name"], "Dust Devil")
        self.assertEqual(devil["ScriptName"], "npc_mara_theradras_dust_devil_rework")
        self.assertTrue(int(devil["unit_flags"]) & UNIT_FLAG_NOT_SELECTABLE)
        self.assertTrue(int(devil["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertIn("creature_model(entry, display_id=TH_PILLAR_CDI)", self.text)
        self.assertIn("creature_model(DUST_DEVIL, display_id=DISPLAY_INVISIBLE_STALKER)", self.text)
        cpp = CPP.read_text(encoding="utf-8")
        for script in ("npc_mara_theradras_bond_rework", "npc_mara_theradras_dust_devil_rework"):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", cpp)
            self.assertIn(f'= "{script}";', _header())

    def test_the_sql_rev(self):
        common, texts, comment = _texts()
        statements = _statements(SQL_REV)
        joined = " ".join(statements)
        self.assertEqual(STOCK_MECHANICS & MECHANIC_ROOT_BIT, MECHANIC_ROOT_BIT)
        self.assertIn("DELETE FROM `creature_immunities` WHERE `ID` = 1980", joined)
        self.assertRegex(joined, rf"INSERT INTO `creature_immunities` .*VALUES \(1980, 8, 0, "
                                 rf"{STOCK_MECHANICS - MECHANIC_ROOT_BIT},")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12201 AND `id` IN "
                      "(0, 1, 2, 3)", joined)
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(ENTRY, texts, comment).split(";")
                    if s.strip()]
        self.assertTrue(rendered)
        for statement in rendered:
            self.assertIn(statement, statements)
        self.assertRegex(joined, r"INSERT INTO `gameobject_template` .*VALUES \(301600, 5, 3171, 'Zaetar''s Remains',")
        x, y, z = (float(v) for v in re.search(r"Point3 constexpr kRemains\{ (-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f",
                                                SHARED_HEADER.read_text(encoding="utf-8")).groups())
        self.assertIn("DELETE FROM `gameobject` WHERE `id` = 301600 AND `guid` = 3016000", joined)
        self.assertRegex(joined, rf"\(3016000, 301600, 349, 0, 0, 3, 1, {x:g}, {y:g}, {z:g},")
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO) `(\w+)`", s).group(1) for s in statements}
        self.assertEqual(touched, {"creature_immunities", "smart_scripts", "creature_text", "gameobject_template",
                                   "gameobject_template_addon", "gameobject"})

    def test_the_texts(self):
        _, texts, _ = _texts()
        groups = {int(v) for v in re.findall(r"\b(?:EMOTE|YELL)_\w+\s*=\s*(\d+),", _header())}
        self.assertEqual({int(t["group"]) for t in texts}, groups)
        self.assertTrue(all(int(t["group"]) < 10 for t in texts))     # 10-19 are D9H's
        for t in texts:
            if str(t["text"]).startswith("%s"):
                self.assertEqual(int(t["type"]), TEXT_TYPE_BOSS_EMOTE)
            else:
                self.assertEqual(int(t["type"]), TEXT_TYPE_YELL)


if __name__ == "__main__":
    unittest.main()
